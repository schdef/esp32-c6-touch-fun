/*
 * Hungry Mimic Treasure Chest (Issue #6)
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (Landscape 320x172)
 *
 * Hide the display inside the slightly open toothy mouth of a LEGO chest:
 *   - Pitch-black shadowy interior framed by jagged white brick-like teeth
 *   - Goofy mismatched yellow cartoon eyes (left squinted, right big & wide)
 *   - IMU nudges/tilts make eyes dart sneakily sideways
 *   - Lifting/shaking snaps both eyes wide open in panic/rage + chattering teeth!
 *   - Tap an eye to blink/squint; tap lower center to toss a shiny gold coin to chomp
 *   - Hold screen to pretend to sleep ("Zzz"); press BOOT to cycle eye color themes
 */

#define BOARD_LANDSCAPE 1
#include "board_hw.h"

struct MimicTheme {
  const char *name;
  uint16_t iris;
  uint16_t irisGlow;
  uint16_t brow;
};

static const MimicTheme THEMES[] = {
  { "Goldgelb", rgb565(245, 200, 35), rgb565(255, 240, 145), rgb565(135, 95, 25) },
  { "Goblin",   rgb565(95, 235, 65),  rgb565(190, 255, 130), rgb565(35, 105, 30) },
  { "Schatten", rgb565(190, 85, 255), rgb565(240, 180, 255), rgb565(90, 35, 125) },
};
static const uint8_t NUM_THEMES = sizeof(THEMES) / sizeof(THEMES[0]);

struct Bubble { float x, y, vy, life; uint8_t r; };
static const int N_BUBBLES = 10;
static Bubble bubbles[N_BUBBLES];

BoardHW hw;
InputState input;

static uint8_t  themeIdx = 0;
static float    gazeX = 0.0f, gazeY = 0.0f;
static uint32_t nextPeekMs = 1800;
static float    peekTargetX = 0.0f, peekTargetY = 0.0f;
static uint32_t panicUntilMs = 0;
static uint32_t blinkLUntilMs = 0, blinkRUntilMs = 0;
static uint32_t nextBlinkMs = 2800;

// Gold coin toss animation
static bool     coinActive = false;
static float    coinX = 160.0f, coinY = 170.0f, coinVy = 0.0f;
static uint32_t chompUntilMs = 0;

static void spawnBubble(float x, float y) {
  for (int i = 0; i < N_BUBBLES; i++) {
    if (bubbles[i].life <= 0.0f) {
      bubbles[i] = { x + random(-14, 15), y, -random(28, 56), 1.0f, (uint8_t)random(3, 7) };
      return;
    }
  }
}

static void drawTeeth(Arduino_GFX *g, int16_t chompAmt) {
  // Dark wood/gold chest lip bands
  g->fillRect(0, 0, LCD_W, 10 + chompAmt, rgb565(46, 26, 14));
  g->fillRect(0, LCD_H - 12 - chompAmt, LCD_W, 12 + chompAmt, rgb565(46, 26, 14));

  // Jagged white mimic teeth top & bottom
  for (int x = 6; x < LCD_W; x += 28) {
    int16_t th = 16 + ((x / 28) % 2) * 5;
    g->fillTriangle(x, 8 + chompAmt, x + 22, 8 + chompAmt, x + 11, 8 + chompAmt + th, rgb565(245, 240, 224));
    g->drawTriangle(x, 8 + chompAmt, x + 22, 8 + chompAmt, x + 11, 8 + chompAmt + th, rgb565(175, 165, 145));

    int16_t bh = 16 + (((x / 28) + 1) % 2) * 6;
    int16_t bx = x + 12;
    g->fillTriangle(bx, LCD_H - 10 - chompAmt, bx + 22, LCD_H - 10 - chompAmt, bx + 11, LCD_H - 10 - chompAmt - bh, rgb565(245, 240, 224));
    g->drawTriangle(bx, LCD_H - 10 - chompAmt, bx + 22, LCD_H - 10 - chompAmt, bx + 11, LCD_H - 10 - chompAmt - bh, rgb565(175, 165, 145));
  }
}

static void drawMonsterEye(Arduino_GFX *g, int16_t cx, int16_t cy, int16_t r, bool squinted, bool closed, bool panic, const MimicTheme &th) {
  if (closed) {
    hw.drawThickLine(cx - r, cy, cx + r, cy, 3, th.brow);
    return;
  }

  int16_t rh = squinted ? (int16_t)(r * 0.62f) : r;
  g->fillEllipse(cx, cy, r + 4, rh + 4, scaleColor(th.iris, 0.3f));
  g->fillEllipse(cx, cy, r, rh, th.iris);
  g->fillEllipse(cx, cy + 3, r - 8, max((int16_t)4, (int16_t)(rh - 8)), th.irisGlow);

  int16_t px = cx + (int16_t)gazeX;
  int16_t py = cy + (int16_t)gazeY;
  if (panic) {
    px += random(-3, 4);
    py += random(-3, 4);
  }
  int16_t pupR = panic ? (int16_t)7 : max((int16_t)8, (int16_t)(r / 3));
  g->fillCircle(px, py, pupR, C_BLACK);
  g->fillCircle(px - pupR / 2, py - pupR / 2, 4, C_WHITE);
  g->fillCircle(px + pupR / 2 - 1, py + pupR / 3, 2, th.irisGlow);

  // Goofy expressive eyebrow line
  if (panic) {
    hw.drawThickLine(cx - r, cy - rh - 10, cx + r, cy - rh - 10, 3, th.brow);
  } else if (squinted) {
    hw.drawThickLine(cx - r - 2, cy - rh - 4, cx + r + 2, cy - rh + 6, 3, th.brow);
  } else {
    hw.drawThickLine(cx - r + 2, cy - rh - 8, cx + r - 2, cy - rh - 4, 3, th.brow);
  }
}

void setup() {
  Serial.begin(115200);
  randomSeed(esp_random());
  hw.begin(235);
  nextBlinkMs = millis() + 2600;
}

void loop() {
  hw.pollInput(input);
  uint32_t now = input.now;
  float nowSec = now * 0.001f;
  Arduino_GFX *g = hw.gfx;

  if (input.bootPressed || input.swipeRight) themeIdx = (themeIdx + 1) % NUM_THEMES;
  else if (input.swipeLeft) themeIdx = (themeIdx + NUM_THEMES - 1) % NUM_THEMES;

  if (input.shaken || input.stomped || input.upsideDown) {
    panicUntilMs = now + 2200;
  }
  bool panic = (now < panicUntilMs);
  bool pretendSleep = input.touching && input.holdMs > 550 && !panic;

  if (input.wasTap) {
    if (input.ty > 120 && input.tx > 90 && input.tx < 230 && !coinActive) {
      // Toss a shiny gold coin for the mimic to eat!
      coinActive = true;
      coinX = input.tx;
      coinY = 160.0f;
      coinVy = -260.0f;
    } else if (input.tx < LCD_W / 2) {
      blinkLUntilMs = now + 280;
    } else {
      blinkRUntilMs = now + 280;
    }
  }

  // Periodic natural blink
  if (!panic && !pretendSleep && now > nextBlinkMs) {
    blinkLUntilMs = now + 150;
    blinkRUntilMs = now + 150;
    nextBlinkMs = now + 2500 + random(0, 3200);
  }

  // Update gold coin toss
  if (coinActive) {
    coinVy += 420.0f * input.dt;
    coinY += coinVy * input.dt;
    if (coinVy > 0 && coinY > 118.0f) {
      coinActive = false;
      chompUntilMs = now + 650;
      for (int i = 0; i < 6; i++) spawnBubble(160, 110);
    }
  }

  bool chomping = (now < chompUntilMs);

  // Sneaky darting gaze
  float gxT = 0.0f, gyT = 0.0f;
  if (coinActive) {
    gxT = clampf((coinX - 160) * 0.14f, -14, 14);
    gyT = clampf((coinY - 86) * 0.16f, -12, 12);
  } else if (input.imuOk) {
    gxT = clampf(input.tiltX * 26.0f + input.gz * 0.08f, -16.0f, 16.0f);
    gyT = clampf(input.tiltY * 14.0f, -10.0f, 10.0f);
  } else if (now > nextPeekMs) {
    nextPeekMs = now + 1200 + random(0, 2000);
    peekTargetX = random(-14, 15);
    peekTargetY = random(-6, 7);
    gxT = peekTargetX;
    gyT = peekTargetY;
  } else {
    gxT = peekTargetX;
    gyT = peekTargetY;
  }
  gazeX = lerpf(gazeX, gxT, coinActive ? 0.35f : 0.22f);
  gazeY = lerpf(gazeY, gyT, coinActive ? 0.35f : 0.22f);

  const MimicTheme &th = THEMES[themeIdx];
  g->fillScreen(rgb565(6, 5, 8));

  // Mismatched goofy eyes (left slightly smaller & squinted unless panicking!)
  int16_t jx = panic ? random(-4, 5) : 0;
  int16_t jy = panic ? random(-3, 4) : 0;
  drawMonsterEye(g, 102 + jx, 86 + jy, panic ? 42 : 34, !panic && !chomping, pretendSleep || (now < blinkLUntilMs), panic, th);
  drawMonsterEye(g, 214 + jx, 84 + jy, panic ? 44 : 41, false,               pretendSleep || (now < blinkRUntilMs), panic, th);

  // Flying spinning gold coin
  if (coinActive) {
    int16_t cw = max((int16_t)3, (int16_t)(fabsf(sinf(nowSec * 18.0f)) * 13.0f));
    g->fillEllipse((int16_t)coinX, (int16_t)coinY, cw, 13, rgb565(255, 210, 40));
    g->drawEllipse((int16_t)coinX, (int16_t)coinY, cw, 13, rgb565(180, 115, 10));
    if (cw > 5) g->fillRect((int16_t)coinX - 2, (int16_t)coinY - 5, 4, 10, rgb565(255, 245, 165));
  }

  // Happy chomp bubbles
  for (int i = 0; i < N_BUBBLES; i++) {
    if (bubbles[i].life > 0.0f) {
      bubbles[i].life -= input.dt;
      bubbles[i].y += bubbles[i].vy * input.dt;
      g->drawCircle((int16_t)bubbles[i].x, (int16_t)bubbles[i].y, bubbles[i].r, rgb565(255, 225, 110));
    }
  }

  // Chattering teeth!
  int16_t chompAmt = chomping ? (int16_t)(fabsf(sinf(nowSec * 28.0f)) * 26.0f)
                   : (panic ? (int16_t)(fabsf(sinf(nowSec * 22.0f)) * 10.0f) : 0);
  drawTeeth(g, chompAmt);

  if (pretendSleep) {
    int16_t zo = (int16_t)(fmodf(nowSec * 18.0f, 28.0f));
    hw.drawText("Zzz", 242, 48 - zo, 2, th.irisGlow);
  }

  hw.flush();
  delay(16);
}
