/*
 * Living Lab Slime Capsule (Issue #9)
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (Portrait 172x320)
 *
 * Mount vertically as a glowing mad-scientist tank framed by LEGO pipes & valves:
 *   - Coupled 1D spring-wave surface simulation sloshes smoothly with QMI8658 IMU tilt
 *   - Two bobbing goofy cartoon eyes float inside the squishy gel and blink
 *   - Shake vigorously for wavy stretch-bounces and bursts of fizzy bubbles
 *   - Poke or drag inside the tank to push waves, pop eyes wide & spawn bubbles
 *   - Flip upside down (or press BOOT) to morph through 5 glowing lab slime colors
 */

#include "board_hw.h"

struct SlimeTheme {
  const char *name;
  uint16_t deep;
  uint16_t body;
  uint16_t crest;
  uint16_t bg;
};

static const SlimeTheme THEMES[] = {
  { "TOXIC LIME",   rgb565(36, 145, 22),  rgb565(98, 232, 48),  rgb565(198, 255, 130), rgb565(10, 32, 34) },
  { "PLASMA CYAN",  rgb565(14, 118, 165), rgb565(45, 218, 245), rgb565(180, 250, 255), rgb565(8, 20, 38) },
  { "MAGMA ORANGE", rgb565(155, 52, 12),  rgb565(250, 125, 28), rgb565(255, 220, 115), rgb565(30, 12, 14) },
  { "BERRY GOO",    rgb565(132, 22, 120), rgb565(238, 72, 205), rgb565(255, 185, 245), rgb565(24, 10, 30) },
  { "RADIO GOLD",   rgb565(145, 118, 12), rgb565(245, 212, 38), rgb565(255, 250, 155), rgb565(22, 22, 12) },
};
static const uint8_t NUM_THEMES = sizeof(THEMES) / sizeof(THEMES[0]);

static const int N_COLS = 22;
static float waveY[N_COLS];
static float waveVy[N_COLS];

struct Bubble { float x, y, vy, life; uint8_t r; };
static const int N_BUBBLES = 28;
static Bubble bubbles[N_BUBBLES];

BoardHW hw;
InputState input;

static uint8_t  themeIdx = 0;
static uint32_t surpriseUntilMs = 0;
static uint32_t nextBlinkMs = 2600;
static float    eyeX = 86.0f, eyeY = 232.0f;

static void spawnBubble(float x, float y, uint8_t r = 0) {
  for (int i = 0; i < N_BUBBLES; i++) {
    if (bubbles[i].life <= 0.0f) {
      bubbles[i] = { x, y, -random(26, 72), 1.0f + random(0, 80) * 0.01f, r ? r : (uint8_t)random(2, 7) };
      return;
    }
  }
}

void setup() {
  Serial.begin(115200);
  randomSeed(esp_random());
  hw.begin(240);
  for (int i = 0; i < N_COLS; i++) { waveY[i] = 178.0f; waveVy[i] = 0.0f; }
}

void loop() {
  hw.pollInput(input);
  uint32_t now = input.now;
  float dt = input.dt;
  float nowSec = now * 0.001f;
  Arduino_GFX *g = hw.gfx;

  // Flip upside down or press BOOT to morph slime color!
  if (input.justFlipped || input.bootPressed || input.swipeRight) {
    themeIdx = (themeIdx + 1) % NUM_THEMES;
    for (int i = 0; i < 10; i++) spawnBubble(random(22, LCD_W - 22), random(190, 290));
    for (int i = 0; i < N_COLS; i++) waveVy[i] -= random(60, 140);
  } else if (input.swipeLeft) {
    themeIdx = (themeIdx + NUM_THEMES - 1) % NUM_THEMES;
  }

  // Shake makes huge splash waves!
  if (input.shaken || input.stomped) {
    surpriseUntilMs = now + 1500;
    for (int i = 0; i < N_COLS; i++) waveVy[i] += random(-240, 241);
    for (int i = 0; i < 8; i++) spawnBubble(random(20, LCD_W - 20), random(180, 280));
  }

  // Poke / drag depresses the slime surface locally
  if (input.touching) {
    int col = constrain((int)(input.tx * N_COLS / LCD_W), 0, N_COLS - 1);
    waveVy[col] += 260.0f;
    if (col > 0) waveVy[col - 1] += 130.0f;
    if (col < N_COLS - 1) waveVy[col + 1] += 130.0f;
    if (random(0, 2) == 0) spawnBubble(input.tx + random(-8, 9), max(175.0f, (float)input.ty));
    surpriseUntilMs = now + 500;
  }

  // Coupled spring-wave physics tilted by IMU
  float tiltSlope = input.imuOk ? clampf(input.tiltX * 58.0f, -54.0f, 54.0f) : sinf(nowSec * 0.8f) * 14.0f;
  const float baseLevel = 178.0f;
  const float k = 19.0f;
  const float damp = 0.92f;
  for (int i = 0; i < N_COLS; i++) {
    float frac = ((float)i / (float)(N_COLS - 1)) - 0.5f;
    float target = baseLevel + frac * 2.0f * tiltSlope;
    float force = (target - waveY[i]) * k;
    waveVy[i] = (waveVy[i] + force * dt) * damp;
    waveY[i] += waveVy[i] * dt;
    waveY[i] = clampf(waveY[i], 85.0f, 290.0f);
  }
  // Spread waves between neighbors
  for (int pass = 0; pass < 2; pass++) {
    for (int i = 0; i < N_COLS - 1; i++) {
      float diff = waveY[i + 1] - waveY[i];
      waveVy[i]     += diff * 2.2f;
      waveVy[i + 1] -= diff * 2.2f;
    }
  }

  const SlimeTheme &th = THEMES[themeIdx];
  g->fillScreen(th.bg);

  // Subtle glass tank measurement ticks on the left
  for (int y = 40; y < LCD_H - 20; y += 22) {
    int16_t tw = ((y - 40) % 44 == 0) ? 14 : 7;
    g->drawFastHLine(8, y, tw, lerpColor(th.bg, C_WHITE, 0.3f));
  }
  hw.drawCenteredText(th.name, 14, 1, th.crest);

  // Draw squishy slime columns
  int colW = (LCD_W + N_COLS - 1) / N_COLS;
  for (int i = 0; i < N_COLS; i++) {
    int16_t x = i * colW;
    int16_t sy = (int16_t)waveY[i];
    int16_t h = LCD_H - sy;
    if (h > 0) {
      g->fillRect(x, sy, colW + 1, h, th.body);
      g->fillRect(x, sy + 24, colW + 1, max(0, h - 24), th.deep);
      g->fillRect(x, sy, colW + 1, 7, th.crest);
    }
  }

  // Rising fizzy bubbles (inside and bursting above the surface)
  if (random(0, 6) == 0) spawnBubble(random(16, LCD_W - 16), random(220, 310));
  for (int i = 0; i < N_BUBBLES; i++) {
    if (bubbles[i].life <= 0.0f) continue;
    bubbles[i].life -= dt * 0.45f;
    bubbles[i].y += bubbles[i].vy * dt;
    bubbles[i].x += sinf(nowSec * 4.0f + i) * 10.0f * dt;
    int16_t bx = (int16_t)bubbles[i].x, by = (int16_t)bubbles[i].y;
    g->drawCircle(bx, by, bubbles[i].r, th.crest);
    g->drawPixel(bx - 1, by - 1, C_WHITE);
  }

  // Floating goofy cartoon eyes inside the slime
  float targetEyeX = 86.0f + (input.imuOk ? input.tiltX * 30.0f : sinf(nowSec * 0.7f) * 14.0f);
  int midCol = constrain((int)(targetEyeX * N_COLS / LCD_W), 0, N_COLS - 1);
  float targetEyeY = max(waveY[midCol] + 38.0f, 224.0f) + sinf(nowSec * 2.2f) * 6.0f;
  eyeX = lerpf(eyeX, clampf(targetEyeX, 46, LCD_W - 46), 0.14f);
  eyeY = lerpf(eyeY, clampf(targetEyeY, 150, 275), 0.14f);

  bool surprised = (now < surpriseUntilMs);
  bool blink = (!surprised && now > nextBlinkMs && now < nextBlinkMs + 160);
  if (now >= nextBlinkMs + 160) nextBlinkMs = now + 2600 + random(0, 2800);

  if (blink) {
    hw.drawThickLine((int16_t)eyeX - 28, (int16_t)eyeY, (int16_t)eyeX - 10, (int16_t)eyeY, 2, C_BLACK);
    hw.drawThickLine((int16_t)eyeX + 10, (int16_t)eyeY, (int16_t)eyeX + 28, (int16_t)eyeY, 2, C_BLACK);
  } else {
    int16_t r1 = surprised ? 16 : 13;
    int16_t r2 = surprised ? 14 : 11;
    g->fillCircle((int16_t)eyeX - 20, (int16_t)eyeY, r1, C_WHITE);
    g->fillCircle((int16_t)eyeX + 20, (int16_t)eyeY - 4, r2, C_WHITE);
    g->drawCircle((int16_t)eyeX - 20, (int16_t)eyeY, r1, C_BLACK);
    g->drawCircle((int16_t)eyeX + 20, (int16_t)eyeY - 4, r2, C_BLACK);
    int16_t gxOff = (int16_t)(input.imuOk ? input.tiltX * 5.0f : 0);
    g->fillCircle((int16_t)eyeX - 20 + gxOff, (int16_t)eyeY, surprised ? 4 : 5, C_BLACK);
    g->fillCircle((int16_t)eyeX + 20 + gxOff, (int16_t)eyeY - 4, surprised ? 3 : 4, C_BLACK);
  }

  // Glossy curved tank reflection streak along right edge
  g->drawFastVLine(LCD_W - 14, 34, LCD_H - 58, lerpColor(th.bg, C_WHITE, 0.28f));
  g->drawFastVLine(LCD_W - 12, 46, LCD_H - 82, lerpColor(th.bg, C_WHITE, 0.16f));

  hw.flush();
  delay(16);
}
