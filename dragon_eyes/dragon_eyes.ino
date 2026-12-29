/*
 * Fire Dragon Eyes (Issue #4)
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (Landscape 320x172)
 *
 * Mount flush across the brow ridge of a dark-red, black & gold LEGO dragon head:
 *   - Vertical slit pupils track QMI8658 IMU tilt & swoops in real time
 *   - Slits narrow sharply during fast swoops/hunter focus
 *   - Tap center brow to blink & snort glowing ember sparks
 *   - Pet/hold brow to close eyes into happy purring crescents
 *   - Shake hard to ignite a fiery "rage glow" flash
 *   - Drifts off to sleep when left still (> 18 s)
 *   - Press BOOT (GPIO 9) or swipe L/R to cycle 4 Dragon Elements
 */

#define BOARD_LANDSCAPE 1
#include "board_hw.h"

struct DragonElement {
  const char *name;
  uint16_t scaleDark;
  uint16_t scaleMid;
  uint16_t irisOuter;
  uint16_t irisCore;
  uint16_t ember;
};

static const DragonElement ELEMENTS[] = {
  { "Feuer-Drache",  rgb565(36, 10, 8),   rgb565(78, 22, 16),  rgb565(220, 75, 10),  rgb565(255, 215, 55),  rgb565(255, 145, 35) },
  { "Eis-Drache",    rgb565(10, 22, 42),  rgb565(26, 52, 92),  rgb565(30, 155, 235), rgb565(180, 245, 255), rgb565(145, 225, 255) },
  { "Wald-Drache",   rgb565(10, 32, 16),  rgb565(24, 68, 34),  rgb565(45, 195, 65),  rgb565(215, 255, 95),  rgb565(165, 255, 110) },
  { "Schatten",      rgb565(20, 10, 32),  rgb565(48, 24, 72),  rgb565(155, 45, 230), rgb565(255, 130, 255), rgb565(210, 110, 255) },
};
static const uint8_t NUM_ELEMENTS = sizeof(ELEMENTS) / sizeof(ELEMENTS[0]);

struct Ember { float x, y, vx, vy, life; uint8_t r; };
static const int N_EMBERS = 28;
static Ember embers[N_EMBERS];

BoardHW hw;
InputState input;

static uint8_t  elIdx = 0;
static uint32_t lastActiveMs = 0;
static uint32_t rageUntilMs = 0;
static uint32_t nextBlinkMs = 2600;
static uint32_t blinkStartMs = 0;
static bool     blinking = false;
static float    gazeX = 0.0f, gazeY = 0.0f;
static float    slitW = 10.0f;
static float    lidClose = 0.16f;

static void spawnEmber(float x, float y, float spread = 65.0f, float up = 65.0f) {
  for (int i = 0; i < N_EMBERS; i++) {
    if (embers[i].life <= 0.0f) {
      embers[i] = {
        x + random(-12, 13), y + random(-8, 9),
        random(-(int)spread, (int)spread + 1) * 0.6f,
        -random((int)(up * 0.5f), (int)(up * 1.4f)),
        0.55f + random(0, 70) * 0.01f,
        (uint8_t)random(1, 4)
      };
      return;
    }
  }
}

static void drawDragonEye(Arduino_GFX *g, int16_t cx, int16_t cy, int16_t side, const DragonElement &el, float slitHalfW, float closeAmt, bool rage) {
  // Almond outer eye socket glow
  int16_t ew = 54, eh = 40;
  uint16_t glow = rage ? rgb565(255, 220, 140) : el.irisOuter;
  g->fillEllipse(cx, cy, ew + 5, eh + 4, scaleColor(glow, rage ? 0.9f : 0.45f));
  g->fillEllipse(cx, cy, ew, eh, el.irisOuter);

  // Fiery inner gradient rings
  int16_t ix = cx + (int16_t)gazeX;
  int16_t iy = cy + (int16_t)gazeY;
  g->fillEllipse(ix, iy, ew - 10, eh - 8, lerpColor(el.irisOuter, el.irisCore, 0.55f));
  g->fillEllipse(ix, iy, ew - 20, eh - 15, rage ? C_WHITE : el.irisCore);

  // Razor-sharp vertical slit pupil
  int16_t sw = max((int16_t)2, (int16_t)slitHalfW);
  int16_t sh = eh - 4;
  g->fillTriangle(ix, iy - sh, ix - sw, iy, ix + sw, iy, C_BLACK);
  g->fillTriangle(ix, iy + sh, ix - sw, iy, ix + sw, iy, C_BLACK);

  // Fiery catchlight glints
  g->fillCircle(ix - 10, iy - 10, 4, C_WHITE);
  g->fillCircle(ix + 8, iy + 8, 2, el.irisCore);

  // Heavy scaly dragon eyelid triangles sloping inward (fierce reptilian brow!)
  int16_t browDrop = (int16_t)(closeAmt * 66.0f);
  int16_t innerY = cy - eh + 14 + browDrop;
  int16_t outerY = cy - eh - 6 + browDrop / 2;
  if (side < 0) {
    g->fillTriangle(cx - ew - 12, cy - eh - 12, cx + ew + 12, cy - eh - 12, cx + ew + 12, innerY, el.scaleDark);
    g->fillTriangle(cx - ew - 12, cy - eh - 12, cx - ew - 12, outerY, cx + ew + 12, innerY, el.scaleDark);
    hw.drawThickLine(cx - ew - 8, outerY, cx + ew + 8, innerY, 3, el.scaleMid);
  } else {
    g->fillTriangle(cx - ew - 12, cy - eh - 12, cx + ew + 12, cy - eh - 12, cx - ew - 12, innerY, el.scaleDark);
    g->fillTriangle(cx + ew + 12, cy - eh - 12, cx + ew + 12, outerY, cx - ew - 12, innerY, el.scaleDark);
    hw.drawThickLine(cx - ew - 8, innerY, cx + ew + 8, outerY, 3, el.scaleMid);
  }

  // Lower lid close on blink/sleep
  if (closeAmt > 0.35f) {
    int16_t botRise = (int16_t)((closeAmt - 0.3f) * 72.0f);
    g->fillRect(cx - ew - 8, cy + eh - botRise, (ew + 8) * 2, botRise + 10, el.scaleDark);
  }
}

void setup() {
  Serial.begin(115200);
  randomSeed(esp_random());
  hw.begin(245);
  lastActiveMs = millis();
  nextBlinkMs = millis() + 2400;
}

void loop() {
  hw.pollInput(input);
  uint32_t now = input.now;
  float nowSec = now * 0.001f;
  Arduino_GFX *g = hw.gfx;

  if (input.bootPressed || input.swipeRight) {
    elIdx = (elIdx + 1) % NUM_ELEMENTS;
    lastActiveMs = now;
    for (int i = 0; i < 10; i++) spawnEmber(LCD_W / 2, LCD_H / 2, 110, 70);
  } else if (input.swipeLeft) {
    elIdx = (elIdx + NUM_ELEMENTS - 1) % NUM_ELEMENTS;
    lastActiveMs = now;
  }

  bool rage = (now < rageUntilMs);
  if (input.shaken || input.stomped) {
    rageUntilMs = now + 2400;
    rage = true;
    lastActiveMs = now;
    for (int i = 0; i < 14; i++) spawnEmber(random(40, 280), 135, 95, 115);
  } else if (input.wasTap) {
    blinking = true;
    blinkStartMs = now;
    lastActiveMs = now;
    for (int i = 0; i < 12; i++) spawnEmber(160, 128, 120, 85);
  } else if (input.touching && input.holdMs > 300) {
    lastActiveMs = now;
  } else if (input.imuOk && (input.accelDelta > 0.14f || input.gyroMag > 30.0f)) {
    lastActiveMs = now;
  }

  bool sleeping = (now - lastActiveMs > 18000) && !rage;
  bool purring  = input.touching && input.holdMs > 350;

  // Periodic blink
  if (!blinking && !sleeping && now > nextBlinkMs) {
    blinking = true;
    blinkStartMs = now;
    nextBlinkMs = now + 2600 + random(0, 3200);
  }
  float blinkAmt = 0.0f;
  if (blinking) {
    float p = (float)(now - blinkStartMs) / 180.0f;
    if (p >= 1.0f) blinking = false;
    else blinkAmt = sinf(p * 3.14159f);
  }

  float targetClose = sleeping ? 0.96f : (purring ? 0.88f : (rage ? 0.24f : 0.12f));
  lidClose = lerpf(lidClose, max(targetClose, blinkAmt), 0.25f);

  float targetSlit = rage ? 3.0f : (input.gyroMag > 55.0f ? 4.5f : 10.5f + sinf(nowSec * 1.3f) * 1.8f);
  slitW = lerpf(slitW, targetSlit, 0.2f);

  // IMU gaze tracking
  float gxT = input.imuOk ? clampf(input.tiltX * 26.0f + input.gz * 0.09f, -18.0f, 18.0f) : sinf(nowSec * 0.9f) * 10.0f;
  float gyT = input.imuOk ? clampf(input.tiltY * 14.0f, -10.0f, 10.0f) : cosf(nowSec * 0.7f) * 4.0f;
  gazeX = lerpf(gazeX, gxT, 0.22f);
  gazeY = lerpf(gazeY, gyT, 0.22f);

  const DragonElement &el = ELEMENTS[elIdx];
  g->fillScreen(rage ? lerpColor(el.scaleDark, el.irisOuter, 0.35f) : el.scaleDark);

  // Textured scaly brow ridge pattern
  for (int y = 0; y < LCD_H; y += 20) {
    for (int x = 0; x < LCD_W; x += 26) {
      int16_t ox = ((y / 20) % 2) * 13;
      g->drawCircle(x + ox, y, 12, el.scaleMid);
    }
  }
  // Center nose bridge diamond ridge
  g->fillTriangle(142, 0, 178, 0, 160, 118, el.scaleMid);
  g->fillTriangle(148, 0, 172, 0, 160, 100, el.scaleDark);

  int16_t shakeX = rage ? random(-3, 4) : 0;
  int16_t shakeY = rage ? random(-2, 3) : 0;

  if (purring) {
    // Happy purring glowing crescents
    hw.drawThickLine(44, 96, 86, 70, 4, el.irisCore);
    hw.drawThickLine(86, 70, 128, 96, 4, el.irisCore);
    hw.drawThickLine(192, 96, 234, 70, 4, el.irisCore);
    hw.drawThickLine(234, 70, 276, 96, 4, el.irisCore);
  } else {
    drawDragonEye(g, 84 + shakeX,  90 + shakeY, -1, el, slitW, lidClose, rage);
    drawDragonEye(g, 236 + shakeX, 90 + shakeY,  1, el, slitW, lidClose, rage);
  }

  // Ambient rising embers
  if (random(0, rage ? 1 : 6) == 0) spawnEmber(random(20, LCD_W - 20), LCD_H - 6, 35, rage ? 110 : 52);
  for (int i = 0; i < N_EMBERS; i++) {
    if (embers[i].life > 0.0f) {
      embers[i].life -= input.dt;
      embers[i].x += embers[i].vx * input.dt;
      embers[i].y += embers[i].vy * input.dt;
      g->fillCircle((int16_t)embers[i].x, (int16_t)embers[i].y, embers[i].r, scaleColor(el.ember, clampf(embers[i].life, 0, 1)));
    }
  }

  if (sleeping) {
    int16_t zo = (int16_t)(fmodf(nowSec * 16.0f, 30.0f));
    hw.drawText("Zzz", 254, 42 - zo, 2, el.ember);
  }

  hw.flush();
  delay(16);
}
