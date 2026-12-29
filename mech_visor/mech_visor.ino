/*
 * Sci-Fi Mech Robot Visor (Issue #5)
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (Landscape 320x172)
 *
 * Mount recessed inside a gunmetal, blue & white LEGO mech robot head:
 *   - Expressive cyan cyber-eyes with scanlines & corner telemetry HUD
 *   - QMI8658 IMU movement sweeps visor eyes smoothly side to side
 *   - Flip upside down -> glitchy static + "SYSTEM REBOOT..." sequence
 *   - Hard shake -> crimson OVERDRIVE plasma surge
 *   - Touch anywhere -> animated rotating targeting reticle locks on (LOCK: X,Y)
 *   - Press BOOT (GPIO 9) or swipe L/R to cycle Friendly / Combat / NVG / Sleepy
 */

#define BOARD_LANDSCAPE 1
#include "board_hw.h"

struct VisorMode {
  const char *name;
  uint16_t bg;
  uint16_t primary;
  uint16_t dim;
  uint16_t accent;
};

static const VisorMode MODES[] = {
  { "FRIENDLY", rgb565(6, 16, 32),  rgb565(60, 225, 255),  rgb565(18, 72, 96),  rgb565(175, 250, 255) },
  { "COMBAT",   rgb565(26, 6, 8),   rgb565(255, 65, 55),   rgb565(110, 20, 18), rgb565(255, 205, 85) },
  { "NVG SCAN", rgb565(4, 22, 10),  rgb565(75, 255, 115),  rgb565(20, 92, 36),  rgb565(205, 255, 160) },
  { "STANDBY",  rgb565(8, 10, 20),  rgb565(95, 125, 220),  rgb565(28, 36, 72),  rgb565(145, 175, 255) },
};
static const uint8_t NUM_MODES = sizeof(MODES) / sizeof(MODES[0]);

BoardHW hw;
InputState input;

static uint8_t  modeIdx = 0;
static float    gazeX = 0.0f, gazeY = 0.0f;
static uint32_t nextBlinkMs = 2500;
static uint32_t blinkStartMs = 0;
static bool     blinking = false;

static int16_t  lockX = 160, lockY = 86;
static uint32_t lockUntilMs = 0;
static uint32_t rebootStartMs = 0;
static bool     rebooting = false;
static uint32_t overdriveUntilMs = 0;

static void drawCyberEye(Arduino_GFX *g, int16_t cx, int16_t cy, int16_t side, float hScale, const VisorMode &vm, bool overdrive) {
  int16_t w = 44, h = max((int16_t)3, (int16_t)(30 * hScale));
  uint16_t col = overdrive ? rgb565(255, 85, 55) : vm.primary;
  uint16_t glow = overdrive ? rgb565(140, 20, 15) : vm.dim;

  g->fillRoundRect(cx - w - 5, cy - h - 5, (w + 5) * 2, (h + 5) * 2, 12, glow);
  g->fillRoundRect(cx - w, cy - h, w * 2, h * 2, 10, col);

  // Inner sharp geometric pupil cutout
  if (h > 10) {
    int16_t px = cx + (int16_t)(gazeX * 0.45f);
    int16_t py = cy + (int16_t)(gazeY * 0.35f);
    g->fillCircle(px, py, 10, vm.bg);
    g->fillCircle(px - 3, py - 3, 4, vm.accent);
  }

  // Angular combat/overdrive eyebrow slash
  if (modeIdx == 1 || overdrive) {
    int16_t yIn = cy - h + 16;
    int16_t yOut = cy - h - 8;
    if (side < 0) {
      g->fillTriangle(cx - w - 8, cy - h - 10, cx + w + 8, cy - h - 10, cx + w + 8, yIn, vm.bg);
      g->fillTriangle(cx - w - 8, cy - h - 10, cx - w - 8, yOut, cx + w + 8, yIn, vm.bg);
    } else {
      g->fillTriangle(cx - w - 8, cy - h - 10, cx + w + 8, cy - h - 10, cx - w - 8, yIn, vm.bg);
      g->fillTriangle(cx + w + 8, cy - h - 10, cx + w + 8, yOut, cx - w - 8, yIn, vm.bg);
    }
  }
}

static void drawReticle(Arduino_GFX *g, int16_t x, int16_t y, float nowSec, uint16_t col) {
  int16_t r = 20 + (int16_t)(sinf(nowSec * 12.0f) * 3.0f);
  g->drawCircle(x, y, r, col);
  g->drawCircle(x, y, r - 6, scaleColor(col, 0.7f));
  float a = nowSec * 4.5f;
  for (int i = 0; i < 4; i++) {
    float ang = a + i * 1.5708f;
    int16_t x0 = x + (int16_t)(cosf(ang) * (r - 10));
    int16_t y0 = y + (int16_t)(sinf(ang) * (r - 10));
    int16_t x1 = x + (int16_t)(cosf(ang) * (r + 7));
    int16_t y1 = y + (int16_t)(sinf(ang) * (r + 7));
    g->drawLine(x0, y0, x1, y1, C_WHITE);
  }
  char b[24];
  snprintf(b, sizeof(b), "LOCK %d,%d", x, y);
  hw.drawText(b, clampf(x - 28, 6, 232), clampf(y + r + 5, 16, 156), 1, col);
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

  if (input.justFlipped && !rebooting) {
    rebooting = true;
    rebootStartMs = now;
  }

  if (rebooting) {
    uint32_t el = now - rebootStartMs;
    g->fillScreen(rgb565(6, 8, 14));
    if (el < 700) {
      // Glitch static bands
      for (int i = 0; i < 24; i++) {
        g->fillRect(random(0, 260), random(0, 170), random(30, 120), random(3, 12),
          (i % 2) ? rgb565(60, 230, 255) : rgb565(255, 60, 80));
      }
      hw.drawCenteredText("SIGNAL LOST", 76, 2, C_WHITE);
    } else if (el < 2100) {
      float p = (float)(el - 700) / 1400.0f;
      hw.drawCenteredText("SYSTEM REBOOT...", 62, 2, rgb565(60, 230, 255));
      g->drawRect(56, 98, 208, 18, rgb565(60, 230, 255));
      g->fillRect(60, 102, (int16_t)(200 * p), 10, rgb565(130, 250, 255));
    } else {
      rebooting = false;
    }
    hw.flush();
    delay(16);
    return;
  }

  if (input.bootPressed || input.swipeRight) modeIdx = (modeIdx + 1) % NUM_MODES;
  else if (input.swipeLeft) modeIdx = (modeIdx + NUM_MODES - 1) % NUM_MODES;

  if (input.shaken || input.stomped) overdriveUntilMs = now + 2000;
  bool overdrive = (now < overdriveUntilMs);

  if (input.wasTap) {
    lockX = input.tx;
    lockY = input.ty;
    lockUntilMs = now + 2000;
  }

  const VisorMode &vm = MODES[modeIdx];
  g->fillScreen(vm.bg);

  // Subtle horizontal scanlines
  for (int y = 0; y < LCD_H; y += 6) {
    g->drawFastHLine(0, y, LCD_W, scaleColor(vm.dim, 0.25f));
  }

  // Animated corner telemetry brackets
  uint16_t bCol = overdrive ? rgb565(255, 85, 55) : vm.primary;
  g->drawFastHLine(8, 8, 28, bCol); g->drawFastVLine(8, 8, 24, bCol);
  g->drawFastHLine(LCD_W - 36, 8, 28, bCol); g->drawFastVLine(LCD_W - 9, 8, 24, bCol);
  g->drawFastHLine(8, LCD_H - 9, 28, bCol); g->drawFastVLine(8, LCD_H - 32, 24, bCol);
  g->drawFastHLine(LCD_W - 36, LCD_H - 9, 28, bCol); g->drawFastVLine(LCD_W - 9, LCD_H - 32, 24, bCol);

  // Gaze sweeps with IMU
  float gxT = (now < lockUntilMs) ? clampf((lockX - 160) * 0.16f, -22, 22)
            : (input.imuOk ? clampf(input.tiltX * 28.0f + input.gz * 0.12f, -24.0f, 24.0f) : sinf(nowSec * 1.1f) * 18.0f);
  float gyT = (now < lockUntilMs) ? clampf((lockY - 86) * 0.16f, -12, 12)
            : (input.imuOk ? clampf(input.tiltY * 14.0f, -12.0f, 12.0f) : 0.0f);
  gazeX = lerpf(gazeX, gxT, 0.24f);
  gazeY = lerpf(gazeY, gyT, 0.24f);

  if (!blinking && now > nextBlinkMs) {
    blinking = true; blinkStartMs = now; nextBlinkMs = now + 2600 + random(0, 2600);
  }
  float hScale = (modeIdx == 3) ? 0.18f : 1.0f;
  if (blinking) {
    float p = (float)(now - blinkStartMs) / 140.0f;
    if (p >= 1.0f) blinking = false;
    else hScale *= max(0.08f, fabsf(cosf(p * 3.14159f)));
  }

  int16_t jx = overdrive ? random(-3, 4) : 0;
  int16_t jy = overdrive ? random(-2, 3) : 0;
  drawCyberEye(g, 92 + (int16_t)gazeX + jx,  88 + (int16_t)gazeY + jy, -1, hScale, vm, overdrive);
  drawCyberEye(g, 228 + (int16_t)gazeX + jx, 88 + (int16_t)gazeY + jy,  1, hScale, vm, overdrive);

  if (now < lockUntilMs) drawReticle(g, lockX, lockY, nowSec, bCol);

  // Top & bottom HUD status text
  hw.drawText(overdrive ? "OVERDRIVE!" : vm.name, 42, 12, 1, bCol);
  char imuBuf[24];
  snprintf(imuBuf, sizeof(imuBuf), "G:%.1f", input.shakeMag);
  hw.drawText(imuBuf, 250, 12, 1, vm.accent);
  hw.drawCenteredText("BOOT: Modus  |  Tipp: Lock-On", 154, 1, scaleColor(bCol, 0.65f));

  hw.flush();
  delay(16);
}
