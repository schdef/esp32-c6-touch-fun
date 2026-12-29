/*
 * Haunted Ghost Trap (Issue #8)
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (Portrait 172x320)
 *
 * Mount vertically inside a black & yellow hazard-stripe LEGO ghost trap:
 *   - 2D gravity-vector physics pulls a glowing slime ghost toward whichever wall is "down"
 *   - Ghost slides, tumbles, squashes against the glass & drips fading ectoplasm trails
 *   - Shake the trap to fling the ghost around like a pinball!
 *   - Tap anywhere on the glass to ZAP it with neon lightning bolts from the corners
 *   - Press BOOT (GPIO 9) or swipe to cycle Ectoplasm / Phantom / Poltergeist palettes
 */

#include "board_hw.h"

struct GhostPalette {
  const char *name;
  uint16_t core;
  uint16_t glow;
  uint16_t halo;
  uint16_t zap;
};

static const GhostPalette PALETTES[] = {
  { "Ectoplasm",   rgb565(95, 255, 95),  rgb565(35, 195, 55),  rgb565(12, 72, 22),  rgb565(190, 255, 165) },
  { "Phantom",     rgb565(95, 235, 255), rgb565(25, 160, 215), rgb565(10, 56, 85),  rgb565(215, 250, 255) },
  { "Poltergeist", rgb565(215, 110, 255),rgb565(135, 45, 210), rgb565(55, 18, 86),  rgb565(250, 195, 255) },
};
static const uint8_t NUM_PALETTES = sizeof(PALETTES) / sizeof(PALETTES[0]);

struct SlimeDrop { float x, y, life; uint8_t r; };
static const int N_DROPS = 22;
static SlimeDrop drops[N_DROPS];

BoardHW hw;
InputState input;

static uint8_t  palIdx = 0;
static float    gx = 86.0f, gy = 160.0f;
static float    gvx = 25.0f, gvy = 10.0f;
static float    squashX = 1.0f, squashY = 1.0f;
static uint32_t spookUntilMs = 0;
static uint32_t zapUntilMs = 0;
static int16_t  zapX = 86, zapY = 160;
static uint32_t lastDropMs = 0;

static void spawnDrop(float x, float y, uint8_t r = 3) {
  for (int i = 0; i < N_DROPS; i++) {
    if (drops[i].life <= 0.0f) {
      drops[i] = { x, y, 1.0f, r };
      return;
    }
  }
}

static void drawLightning(Arduino_GFX *g, int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t col) {
  int16_t px = x0, py = y0;
  const int segs = 6;
  for (int i = 1; i <= segs; i++) {
    float t = (float)i / (float)segs;
    int16_t nx = (i == segs) ? x1 : (int16_t)lerpf(x0, x1, t) + random(-14, 15);
    int16_t ny = (i == segs) ? y1 : (int16_t)lerpf(y0, y1, t) + random(-14, 15);
    g->drawLine(px, py, nx, ny, col);
    g->drawLine(px + 1, py, nx + 1, ny, C_WHITE);
    px = nx; py = ny;
  }
}

static void drawGhost(Arduino_GFX *g, float cx, float cy, bool spooked, float nowSec, const GhostPalette &pal) {
  float rx = 28.0f * squashX;
  float ry = 32.0f * squashY;

  // Soft ectoplasmic glow
  g->fillEllipse((int16_t)cx, (int16_t)cy, (int16_t)(rx + 14), (int16_t)(ry + 14), scaleColor(pal.halo, 0.5f));
  g->fillEllipse((int16_t)cx, (int16_t)cy, (int16_t)(rx + 7),  (int16_t)(ry + 7),  pal.glow);

  // Little waving hands pressed against the glass
  float wave = sinf(nowSec * (spooked ? 22.0f : 6.0f)) * 7.0f;
  g->fillCircle((int16_t)(cx - rx - 4), (int16_t)(cy + wave), 8, pal.glow);
  g->fillCircle((int16_t)(cx + rx + 4), (int16_t)(cy - wave), 8, pal.glow);

  // Main slime body + dripping wavy tail
  g->fillEllipse((int16_t)cx, (int16_t)cy, (int16_t)rx, (int16_t)ry, pal.core);
  for (int i = -2; i <= 2; i++) {
    int16_t tx = (int16_t)(cx + i * (rx * 0.36f));
    int16_t tl = (int16_t)(12 + sinf(nowSec * 7.0f + i * 1.6f) * 6.0f);
    g->fillCircle(tx, (int16_t)(cy + ry - 4 + tl * 0.45f), 8, pal.core);
  }

  // Glossy slime highlight
  g->fillEllipse((int16_t)(cx - rx * 0.35f), (int16_t)(cy - ry * 0.4f), 8, 5, C_WHITE);

  // Expressive cartoon eyes & mouth
  int16_t exL = (int16_t)(cx - 10), exR = (int16_t)(cx + 10), ey = (int16_t)(cy - 6);
  int16_t er = spooked ? 9 : 7;
  g->fillCircle(exL, ey, er, C_WHITE);
  g->fillCircle(exR, ey, er, C_WHITE);
  int16_t pxOff = (int16_t)clampf(gvx * 0.03f, -3, 3);
  int16_t pyOff = (int16_t)clampf(gvy * 0.03f, -3, 3);
  g->fillCircle(exL + pxOff, ey + pyOff, spooked ? 2 : 3, C_BLACK);
  g->fillCircle(exR + pxOff, ey + pyOff, spooked ? 2 : 3, C_BLACK);

  if (spooked) {
    g->fillEllipse((int16_t)cx, (int16_t)(cy + 14), 8, 10, rgb565(12, 32, 16));
  } else {
    g->fillEllipse((int16_t)cx, (int16_t)(cy + 12), 11, 7, rgb565(12, 32, 16));
    g->fillRect((int16_t)(cx - 11), (int16_t)(cy + 6), 22, 6, pal.core);
  }
}

void setup() {
  Serial.begin(115200);
  randomSeed(esp_random());
  hw.begin(240);
}

void loop() {
  hw.pollInput(input);
  uint32_t now = input.now;
  float dt = input.dt;
  float nowSec = now * 0.001f;
  Arduino_GFX *g = hw.gfx;

  if (input.bootPressed || input.swipeRight) palIdx = (palIdx + 1) % NUM_PALETTES;
  else if (input.swipeLeft) palIdx = (palIdx + NUM_PALETTES - 1) % NUM_PALETTES;

  // Pinball shake fling!
  if (input.shaken || input.stomped) {
    gvx += random(-260, 261);
    gvy += random(-280, 281);
    spookUntilMs = now + 1500;
  }

  // Touch zap!
  if (input.wasTap) {
    zapX = input.tx;
    zapY = input.ty;
    zapUntilMs = now + 260;
    float dx = gx - zapX, dy = gy - zapY;
    float d = max(12.0f, sqrtf(dx * dx + dy * dy));
    if (d < 95.0f) {
      gvx += (dx / d) * 260.0f;
      gvy += (dy / d) * 260.0f;
      spookUntilMs = now + 1300;
    }
  }

  // 2D gravity physics from IMU
  float gravX = input.imuOk ? input.tiltX * 520.0f : sinf(nowSec * 0.9f) * 90.0f;
  float gravY = input.imuOk ? input.tiltY * 520.0f : 110.0f;
  gvx = (gvx + gravX * dt) * 0.985f;
  gvy = (gvy + gravY * dt) * 0.985f;
  gvx = clampf(gvx, -420.0f, 420.0f);
  gvy = clampf(gvy, -420.0f, 420.0f);
  gx += gvx * dt;
  gy += gvy * dt;

  // Wall bounce + comedic squash
  const float minX = 36, maxX = LCD_W - 36, minY = 50, maxY = LCD_H - 48;
  if (gx < minX) { gx = minX; gvx = -gvx * 0.72f; squashX = 0.72f; squashY = 1.24f; spawnDrop(10, gy, 4); }
  if (gx > maxX) { gx = maxX; gvx = -gvx * 0.72f; squashX = 0.72f; squashY = 1.24f; spawnDrop(LCD_W - 10, gy, 4); }
  if (gy < minY) { gy = minY; gvy = -gvy * 0.72f; squashY = 0.72f; squashX = 1.24f; spawnDrop(gx, 16, 4); }
  if (gy > maxY) { gy = maxY; gvy = -gvy * 0.72f; squashY = 0.72f; squashX = 1.24f; spawnDrop(gx, LCD_H - 16, 4); }

  squashX = lerpf(squashX, 1.0f, 0.16f);
  squashY = lerpf(squashY, 1.0f, 0.16f);

  // Slime drip trail while moving fast
  if (now - lastDropMs > 180 && (fabsf(gvx) + fabsf(gvy)) > 90.0f) {
    lastDropMs = now;
    spawnDrop(gx + random(-14, 15), gy + random(-10, 18), (uint8_t)random(2, 5));
  }

  const GhostPalette &pal = PALETTES[palIdx];
  bool zapping = (now < zapUntilMs);
  bool spooked = (now < spookUntilMs) || zapping;

  g->fillScreen(zapping ? scaleColor(pal.halo, 0.45f) : C_BLACK);

  // Hazard containment top & bottom stripes
  for (int x = -16; x < LCD_W + 16; x += 20) {
    g->fillTriangle(x, 0, x + 10, 0, x + 2, 12, rgb565(245, 200, 20));
    g->fillTriangle(x + 10, 0, x + 2, 12, x + 12, 12, rgb565(245, 200, 20));
    g->fillTriangle(x, LCD_H - 12, x + 10, LCD_H - 12, x + 2, LCD_H, rgb565(245, 200, 20));
    g->fillTriangle(x + 10, LCD_H - 12, x + 2, LCD_H, x + 12, LCD_H, rgb565(245, 200, 20));
  }
  g->drawRect(4, 14, LCD_W - 8, LCD_H - 28, pal.glow);

  // Fading slime droplets
  for (int i = 0; i < N_DROPS; i++) {
    if (drops[i].life > 0.0f) {
      drops[i].life -= dt * 0.42f;
      g->fillCircle((int16_t)drops[i].x, (int16_t)drops[i].y, drops[i].r, scaleColor(pal.glow, clampf(drops[i].life, 0, 1)));
    }
  }

  // Ambient containment corner sparks
  if (random(0, 7) == 0) drawLightning(g, 6, 18, 28, 42, pal.glow);
  if (random(0, 7) == 0) drawLightning(g, LCD_W - 6, LCD_H - 18, LCD_W - 28, LCD_H - 42, pal.glow);

  drawGhost(g, gx, gy, spooked, nowSec, pal);

  // Player zap arcs from trap corners to touch point
  if (zapping) {
    drawLightning(g, 6, 16, zapX, zapY, pal.zap);
    drawLightning(g, LCD_W - 6, 16, zapX, zapY, pal.zap);
    g->drawCircle(zapX, zapY, 12, C_WHITE);
  }

  hw.flush();
  delay(16);
}
