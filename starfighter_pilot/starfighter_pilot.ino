/*
 * Starfighter Alien Pilot Cockpit (Issue #7)
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (Landscape 320x172)
 *
 * Mount as the front canopy of a swooshy white & orange LEGO space starfighter:
 *   - Cute green alien pilot in white helmet & goggles with 3D radial starfield
 *   - QMI8658 IMU banking/pitch leans the pilot, tilts stars, and tracks turns
 *   - Fast swoosh triggers hyper-speed warp blue/white star streaks
 *   - Hard shake triggers dizzy barrel-roll face & flashing red cockpit alerts
 *   - Touch cockpit to fire twin glowing laser bolts with muzzle flash
 *   - Press BOOT (GPIO 9) or swipe to cycle laser & helmet trim colors
 */

#define BOARD_LANDSCAPE 1
#include "board_hw.h"

struct ShipTheme {
  const char *name;
  uint16_t trim;
  uint16_t laser;
  uint16_t hud;
};

static const ShipTheme THEMES[] = {
  { "Orange-Laser", rgb565(250, 125, 25), rgb565(65, 255, 115),  rgb565(90, 225, 255) },
  { "Hyper-Cyan",   rgb565(55, 185, 255), rgb565(75, 240, 255),  rgb565(130, 255, 185) },
  { "Red-Squadron", rgb565(235, 45, 45),  rgb565(255, 70, 55),   rgb565(255, 210, 75) },
};
static const uint8_t NUM_THEMES = sizeof(THEMES) / sizeof(THEMES[0]);

struct Star { float x, y, z; };
static const int N_STARS = 42;
static Star stars[N_STARS];

struct Laser { float p; bool active; }; // p: 0 = cockpit, 1 = vanishing point
static Laser lasers[4];

BoardHW hw;
InputState input;

static uint8_t  themeIdx = 0;
static float    leanX = 0.0f, leanY = 0.0f;
static uint32_t warpUntilMs = 0;
static uint32_t rollUntilMs = 0;
static uint32_t flashUntilMs = 0;
static uint32_t nextBlinkMs = 2400;

static void resetStar(Star &s) {
  s.x = (random(-160, 161)) * 0.65f;
  s.y = (random(-90, 91)) * 0.65f;
  s.z = 0.45f + random(0, 100) * 0.01f;
}

static void drawAlienPilot(Arduino_GFX *g, float cx, float cy, bool warp, bool dizzy, bool grin, float nowSec, const ShipTheme &th) {
  // White space suit shoulders
  g->fillEllipse((int16_t)cx, (int16_t)(cy + 58), 52, 28, rgb565(232, 238, 248));
  g->fillRect((int16_t)(cx - 18), (int16_t)(cy + 34), 36, 18, th.trim);

  // Cute rounded white helmet
  g->fillCircle((int16_t)cx, (int16_t)cy, 44, rgb565(242, 246, 252));
  g->drawCircle((int16_t)cx, (int16_t)cy, 44, rgb565(175, 186, 205));
  // Helmet stripe
  g->fillRect((int16_t)(cx - 7), (int16_t)(cy - 44), 14, 18, th.trim);

  // Cute green alien ears/antennae peeking from sides
  g->fillCircle((int16_t)(cx - 38), (int16_t)(cy - 18), 6, rgb565(115, 225, 75));
  g->fillCircle((int16_t)(cx + 38), (int16_t)(cy - 18), 6, rgb565(115, 225, 75));

  // Green alien face inside helmet
  g->fillCircle((int16_t)cx, (int16_t)(cy + 2), 34, rgb565(110, 220, 72));
  g->fillCircle((int16_t)cx, (int16_t)(cy + 8), 26, rgb565(138, 240, 92));

  // Goggles band on forehead
  g->fillRoundRect((int16_t)(cx - 34), (int16_t)(cy - 34), 68, 16, 6, rgb565(65, 74, 90));
  g->fillCircle((int16_t)(cx - 16), (int16_t)(cy - 26), 11, rgb565(165, 175, 192));
  g->fillCircle((int16_t)(cx + 16), (int16_t)(cy - 26), 11, rgb565(165, 175, 192));
  g->fillCircle((int16_t)(cx - 16), (int16_t)(cy - 26), 8, th.hud);
  g->fillCircle((int16_t)(cx + 16), (int16_t)(cy - 26), 8, th.hud);

  // Expressive eyes
  int16_t ex = (int16_t)(cx + leanX * 0.25f);
  int16_t ey = (int16_t)(cy + 2);
  bool blink = (!dizzy && !warp && millis() > nextBlinkMs && millis() < nextBlinkMs + 140);
  if (millis() >= nextBlinkMs + 140) nextBlinkMs = millis() + 2400 + random(0, 2600);

  if (dizzy) {
    hw.drawSpiral(ex - 13, ey, 9.0f, nowSec * 14.0f, C_BLACK, 2);
    hw.drawSpiral(ex + 13, ey, 9.0f, -nowSec * 14.0f, C_BLACK, 2);
    g->fillCircle((int16_t)cx, (int16_t)(cy + 22), 7, rgb565(28, 72, 24));
  } else if (blink) {
    hw.drawThickLine(ex - 21, ey, ex - 5, ey, 2, C_BLACK);
    hw.drawThickLine(ex + 5, ey, ex + 21, ey, 2, C_BLACK);
  } else {
    g->fillEllipse(ex - 13, ey, 9, warp ? 11 : 10, C_BLACK);
    g->fillEllipse(ex + 13, ey, 9, warp ? 11 : 10, C_BLACK);
    g->fillCircle(ex - 16, ey - 3, 3, C_WHITE);
    g->fillCircle(ex + 10, ey - 3, 3, C_WHITE);
    // Thrilled grin
    int16_t mw = (warp || grin) ? 16 : 12;
    g->fillEllipse((int16_t)cx, (int16_t)(cy + 20), mw, (warp || grin) ? 9 : 6, rgb565(30, 82, 26));
    g->fillRect((int16_t)(cx - mw), (int16_t)(cy + 12), mw * 2, 7, rgb565(138, 240, 92));
    if (warp || grin) {
      g->fillRect((int16_t)(cx - 9), (int16_t)(cy + 19), 18, 3, C_WHITE);
    }
  }
}

void setup() {
  Serial.begin(115200);
  randomSeed(esp_random());
  hw.begin(240);
  for (int i = 0; i < N_STARS; i++) resetStar(stars[i]);
  for (int i = 0; i < 4; i++) lasers[i].active = false;
}

void loop() {
  hw.pollInput(input);
  uint32_t now = input.now;
  float nowSec = now * 0.001f;
  Arduino_GFX *g = hw.gfx;

  if (input.bootPressed || input.swipeRight) themeIdx = (themeIdx + 1) % NUM_THEMES;
  else if (input.swipeLeft) themeIdx = (themeIdx + NUM_THEMES - 1) % NUM_THEMES;

  if (input.shaken || input.stomped) {
    rollUntilMs = now + 1900;
  } else if (input.imuOk && (input.accelDelta > 0.35f || input.gyroMag > 130.0f)) {
    warpUntilMs = now + 1600;
  }

  bool dizzy = (now < rollUntilMs) || input.upsideDown;
  bool warp  = (now < warpUntilMs) && !dizzy;

  if (input.wasTap) {
    flashUntilMs = now + 180;
    for (int i = 0; i < 4; i++) {
      if (!lasers[i].active) { lasers[i] = { 0.0f, true }; break; }
    }
  }
  bool firing = (now < flashUntilMs);

  // Pilot lean from IMU banking
  float targetLX = input.imuOk ? clampf(input.tiltX * 48.0f, -34.0f, 34.0f) : sinf(nowSec * 1.1f) * 14.0f;
  float targetLY = input.imuOk ? clampf(input.tiltY * 22.0f, -14.0f, 14.0f) : cosf(nowSec * 0.9f) * 5.0f;
  leanX = lerpf(leanX, targetLX, 0.22f);
  leanY = lerpf(leanY, targetLY, 0.22f);

  const ShipTheme &th = THEMES[themeIdx];
  g->fillScreen(firing ? lerpColor(rgb565(8, 12, 32), th.laser, 0.22f) : rgb565(6, 10, 26));

  // 3D radial starfield
  float speed = warp ? 2.4f : (dizzy ? 1.5f : 0.72f);
  for (int i = 0; i < N_STARS; i++) {
    float prevZ = stars[i].z;
    stars[i].z -= speed * input.dt;
    if (stars[i].z <= 0.08f) {
      resetStar(stars[i]);
      continue;
    }
    float sx = 160 + (stars[i].x - leanX * 0.8f) / stars[i].z;
    float sy = 86  + (stars[i].y - leanY * 0.6f) / stars[i].z;
    float px = 160 + (stars[i].x - leanX * 0.8f) / prevZ;
    float py = 86  + (stars[i].y - leanY * 0.6f) / prevZ;
    uint16_t sc = warp ? rgb565(135, 225, 255) : C_WHITE;
    g->drawLine((int16_t)px, (int16_t)py, (int16_t)sx, (int16_t)sy, sc);
  }

  // Twin laser bolts shooting forward
  for (int i = 0; i < 4; i++) {
    if (!lasers[i].active) continue;
    lasers[i].p += input.dt * 2.8f;
    if (lasers[i].p >= 1.0f) { lasers[i].active = false; continue; }
    float p0 = lasers[i].p;
    float p1 = min(1.0f, p0 + 0.25f);
    int16_t lx0 = (int16_t)lerpf(20, 160, p0), lx1 = (int16_t)lerpf(20, 160, p1);
    int16_t rx0 = (int16_t)lerpf(300, 160, p0), rx1 = (int16_t)lerpf(300, 160, p1);
    int16_t ly0 = (int16_t)lerpf(145, 76, p0), ly1 = (int16_t)lerpf(145, 76, p1);
    hw.drawThickLine(lx0, ly0, lx1, ly1, 2, th.laser);
    hw.drawThickLine(rx0, ly0, rx1, ly1, 2, th.laser);
  }

  // Alien pilot leaning in cockpit
  int16_t jx = dizzy ? random(-4, 5) : 0;
  drawAlienPilot(g, 160 + leanX + jx, 86 + leanY, warp, dizzy, firing, nowSec, th);

  // Diagonal canopy frame struts
  hw.drawThickLine(0, 171, 56, 0, 5, rgb565(42, 48, 62));
  hw.drawThickLine(319, 171, 263, 0, 5, rgb565(42, 48, 62));
  hw.drawThickLine(0, 171, 56, 0, 2, rgb565(92, 102, 122));
  hw.drawThickLine(319, 171, 263, 0, 2, rgb565(92, 102, 122));

  // Bottom cockpit dashboard with blinking LEDs
  g->fillRect(0, 146, LCD_W, 26, rgb565(34, 38, 48));
  g->drawFastHLine(0, 146, LCD_W, th.hud);
  for (int i = 0; i < 6; i++) {
    bool on = ((now / (180 + i * 70)) % 2) == 0;
    uint16_t lc = dizzy ? rgb565(255, 50, 40) : (i % 2 ? th.hud : rgb565(255, 210, 60));
    g->fillRect(28 + i * 16, 154, 10, 8, on ? lc : rgb565(20, 22, 28));
    g->fillRect(212 + i * 16, 154, 10, 8, !on ? lc : rgb565(20, 22, 28));
  }
  hw.drawCenteredText(dizzy ? "BARREL ROLL!" : (warp ? "HYPERSPACE!" : "LASER READY"), 154, 1, dizzy ? rgb565(255, 85, 65) : th.hud);

  hw.flush();
  delay(16);
}
