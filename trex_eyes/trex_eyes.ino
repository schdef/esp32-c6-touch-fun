/*
 * T-Rex Predator Brow Eyes (Issue #10)
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (Landscape 320x172)
 *
 * Embed under the heavy brow ridges of a dark-green & tan LEGO T-Rex head:
 *   - Focused amber-orange predator eyes lock onto jaw tilt & motion (QMI8658 IMU)
 *   - Stomp the head on the desk (IMU shock detection) -> fierce ROARING glare!
 *   - Pet/swipe across the brow -> calms down into happy squinted eyes + pixel hearts
 *   - Quick tap makes it blink or snap alert
 *   - Press BOOT (GPIO 9) or swipe up/down to cycle 3 Dino Skins
 */

#define BOARD_LANDSCAPE 1
#include "board_hw.h"

struct DinoSkin {
  const char *name;
  uint16_t skinDark;
  uint16_t skinMid;
  uint16_t irisOuter;
  uint16_t irisInner;
};

static const DinoSkin SKINS[] = {
  { "T-Rex Classic", rgb565(22, 48, 22), rgb565(56, 98, 42),  rgb565(235, 110, 12), rgb565(255, 220, 62) },
  { "Raptor Teal",   rgb565(12, 44, 48), rgb565(34, 96, 98),  rgb565(215, 165, 12), rgb565(255, 240, 110) },
  { "Vulkan-Rex",    rgb565(52, 18, 16), rgb565(108, 38, 26), rgb565(245, 70, 15),  rgb565(255, 215, 50) },
};
static const uint8_t NUM_SKINS = sizeof(SKINS) / sizeof(SKINS[0]);

struct Heart { float x, y, vy, life; };
static const int N_HEARTS = 8;
static Heart hearts[N_HEARTS];

BoardHW hw;
InputState input;

static uint8_t  skinIdx = 0;
static float    gazeX = 0.0f, gazeY = 0.0f;
static uint32_t roarUntilMs = 0;
static uint32_t happyUntilMs = 0;
static uint32_t nextBlinkMs = 2600;
static uint32_t blinkStartMs = 0;
static bool     blinking = false;

static void spawnHeart(float x, float y) {
  for (int i = 0; i < N_HEARTS; i++) {
    if (hearts[i].life <= 0.0f) {
      hearts[i] = { x + random(-14, 15), y, -random(28, 48), 1.1f };
      return;
    }
  }
}

static void drawPixelHeart(Arduino_GFX *g, int16_t x, int16_t y, uint16_t col) {
  g->fillCircle(x - 4, y - 2, 4, col);
  g->fillCircle(x + 4, y - 2, 4, col);
  g->fillTriangle(x - 8, y, x + 8, y, x, y + 9, col);
}

static void drawRexEye(Arduino_GFX *g, int16_t cx, int16_t cy, int16_t side, const DinoSkin &sk, bool roaring, float blinkAmt) {
  int16_t ew = 52, eh = 38;
  g->fillEllipse(cx, cy, ew + 4, eh + 4, scaleColor(sk.irisOuter, 0.35f));
  g->fillEllipse(cx, cy, ew, eh, sk.irisOuter);

  int16_t ix = cx + (int16_t)gazeX + (roaring ? random(-2, 3) : 0);
  int16_t iy = cy + (int16_t)gazeY + (roaring ? random(-2, 3) : 0);
  g->fillEllipse(ix, iy, ew - 9, eh - 8, lerpColor(sk.irisOuter, sk.irisInner, 0.55f));
  g->fillEllipse(ix, iy, ew - 19, eh - 15, sk.irisInner);

  // Focused predator pupil (contracts tight during a roar!)
  int16_t prX = roaring ? 5 : 10;
  int16_t prY = roaring ? 22 : 18;
  g->fillEllipse(ix, iy, prX, prY, C_BLACK);
  g->fillCircle(ix - 8, iy - 9, 4, C_WHITE);
  g->fillCircle(ix + 7, iy + 7, 2, sk.irisInner);

  // Heavy articulated scaly predator brow
  int16_t drop = (int16_t)(blinkAmt * 66.0f) + (roaring ? 24 : 8);
  int16_t inY = cy - eh + 12 + drop;
  int16_t outY = cy - eh - 4 + (int16_t)(blinkAmt * 42.0f);
  if (side < 0) {
    g->fillTriangle(cx - ew - 10, cy - eh - 12, cx + ew + 10, cy - eh - 12, cx + ew + 10, inY, sk.skinDark);
    g->fillTriangle(cx - ew - 10, cy - eh - 12, cx - ew - 10, outY, cx + ew + 10, inY, sk.skinDark);
    hw.drawThickLine(cx - ew - 8, outY, cx + ew + 8, inY, 4, sk.skinMid);
  } else {
    g->fillTriangle(cx - ew - 10, cy - eh - 12, cx + ew + 10, cy - eh - 12, cx - ew - 10, inY, sk.skinDark);
    g->fillTriangle(cx + ew + 10, cy - eh - 12, cx + ew + 10, outY, cx - ew - 10, inY, sk.skinDark);
    hw.drawThickLine(cx - ew - 8, inY, cx + ew + 8, outY, 4, sk.skinMid);
  }
  if (blinkAmt > 0.35f) {
    int16_t rise = (int16_t)((blinkAmt - 0.3f) * 70.0f);
    g->fillRect(cx - ew - 8, cy + eh - rise, (ew + 8) * 2, rise + 8, sk.skinDark);
  }
}

void setup() {
  Serial.begin(115200);
  randomSeed(esp_random());
  hw.begin(240);
  nextBlinkMs = millis() + 2400;
}

void loop() {
  hw.pollInput(input);
  uint32_t now = input.now;
  float nowSec = now * 0.001f;
  Arduino_GFX *g = hw.gfx;

  if (input.bootPressed || input.swipeUp || input.swipeDown) {
    skinIdx = (skinIdx + 1) % NUM_SKINS;
  }

  // Table stomp / hard shake triggers roaring glare!
  if (input.stomped || input.shaken) {
    roarUntilMs = now + 2200;
    happyUntilMs = 0;
  } else if (input.swipeLeft || input.swipeRight || (input.touching && input.holdMs > 300)) {
    // Petting calms the T-Rex down!
    happyUntilMs = now + 2200;
    roarUntilMs = 0;
    if (random(0, 4) == 0) spawnHeart(random(60, 260), 65);
  } else if (input.wasTap) {
    blinking = true;
    blinkStartMs = now;
  }

  bool roaring = (now < roarUntilMs);
  bool happy   = (now < happyUntilMs) && !roaring;

  if (!blinking && !happy && now > nextBlinkMs) {
    blinking = true; blinkStartMs = now; nextBlinkMs = now + 2700 + random(0, 3100);
  }
  float blinkAmt = 0.0f;
  if (blinking) {
    float p = (float)(now - blinkStartMs) / 160.0f;
    if (p >= 1.0f) blinking = false;
    else blinkAmt = sinf(p * 3.14159f);
  }

  // Motion-tracking gaze
  float gxT = input.imuOk ? clampf(input.tiltX * 26.0f + input.gz * 0.1f, -18.0f, 18.0f) : sinf(nowSec * 0.85f) * 11.0f;
  float gyT = input.imuOk ? clampf(input.tiltY * 14.0f, -10.0f, 10.0f) : cosf(nowSec * 0.7f) * 4.0f;
  gazeX = lerpf(gazeX, gxT, 0.24f);
  gazeY = lerpf(gazeY, gyT, 0.24f);

  const DinoSkin &sk = SKINS[skinIdx];
  g->fillScreen(roaring ? lerpColor(sk.skinDark, sk.irisOuter, 0.28f) : sk.skinDark);

  // Chunky dino brow scales background
  for (int y = 0; y < LCD_H; y += 22) {
    for (int x = 0; x < LCD_W; x += 28) {
      int16_t ox = ((y / 22) % 2) * 14;
      g->fillRoundRect(x + ox - 10, y - 8, 22, 16, 6, scaleColor(sk.skinMid, 0.55f));
    }
  }
  // Heavy snout ridge down center
  g->fillRoundRect(142, 0, 36, 150, 12, sk.skinMid);
  g->fillRoundRect(149, 0, 22, 134, 8, sk.skinDark);

  int16_t sx = roaring ? random(-4, 5) : 0;
  int16_t sy = roaring ? random(-3, 4) : 0;

  if (happy) {
    hw.drawThickLine(44, 102, 86, 70, 5, sk.irisInner);
    hw.drawThickLine(86, 70, 128, 102, 5, sk.irisInner);
    hw.drawThickLine(192, 102, 234, 70, 5, sk.irisInner);
    hw.drawThickLine(234, 70, 276, 102, 5, sk.irisInner);
  } else {
    drawRexEye(g, 86 + sx,  92 + sy, -1, sk, roaring, blinkAmt);
    drawRexEye(g, 234 + sx, 92 + sy,  1, sk, roaring, blinkAmt);
  }

  for (int i = 0; i < N_HEARTS; i++) {
    if (hearts[i].life > 0.0f) {
      hearts[i].life -= input.dt;
      hearts[i].y += hearts[i].vy * input.dt;
      drawPixelHeart(g, (int16_t)hearts[i].x, (int16_t)hearts[i].y, rgb565(255, 75, 110));
    }
  }

  if (roaring) {
    hw.drawCenteredText("ROARRR!!", 142, 2, sk.irisInner);
  }

  hw.flush();
  delay(16);
}
