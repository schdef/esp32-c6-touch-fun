#pragma once

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace chest_render {

static constexpr int16_t W = 320;
static constexpr int16_t H = 172;
static constexpr int32_t PIXEL_COUNT = (int32_t)W * H;
static constexpr float PI_F = 3.14159265f;

// ─── RGB565 Helpers ─────────────────────────────────────────────────────────
static inline constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

static inline uint8_t r565(uint16_t c) {
  uint8_t r = (uint8_t)((c >> 11) & 0x1F);
  return (uint8_t)((r << 3) | (r >> 2));
}

static inline uint8_t g565(uint16_t c) {
  uint8_t g = (uint8_t)((c >> 5) & 0x3F);
  return (uint8_t)((g << 2) | (g >> 4));
}

static inline uint8_t b565(uint16_t c) {
  uint8_t b = (uint8_t)(c & 0x1F);
  return (uint8_t)((b << 3) | (b >> 2));
}

static inline uint16_t blend565(uint16_t dst, uint16_t src, uint8_t alpha) {
  if (alpha == 0) return dst;
  if (alpha >= 255) return src;
  uint32_t inv = 256 - alpha;
  uint32_t a   = alpha;
  uint32_t dr = (dst >> 11) & 0x1F, dg = (dst >> 5) & 0x3F, db = dst & 0x1F;
  uint32_t sr = (src >> 11) & 0x1F, sg = (src >> 5) & 0x3F, sb = src & 0x1F;
  uint32_t r = (dr * inv + sr * a) >> 8;
  uint32_t g = (dg * inv + sg * a) >> 8;
  uint32_t b = (db * inv + sb * a) >> 8;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline uint16_t scale565(uint16_t c, uint8_t mul255) {
  uint32_t m = mul255;
  uint32_t r = (((c >> 11) & 0x1F) * m) >> 8;
  uint32_t g = (((c >> 5) & 0x3F) * m) >> 8;
  uint32_t b = ((c & 0x1F) * m) >> 8;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline uint16_t brighten565(uint16_t c, uint8_t amt) {
  return blend565(c, 0xFFFF, amt);
}

static inline float clampF(float v, float lo, float hi) {
  return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline int16_t clampI16(int32_t v, int16_t lo, int16_t hi) {
  return (v < lo) ? lo : ((v > hi) ? hi : (int16_t)v);
}

static inline int32_t clampI32(int32_t v, int32_t lo, int32_t hi) {
  return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline float wrapDeg(float deg) {
  while (deg < 0.0f) deg += 360.0f;
  while (deg >= 360.0f) deg -= 360.0f;
  return deg;
}

static inline float angleDiffDeg(float a, float b) {
  float d = fmodf(a - b + 540.0f, 360.0f) - 180.0f;
  return d;
}

static inline uint32_t hashU32(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

// ─── Shared Antique Treasure Palette ────────────────────────────────────────
static constexpr uint16_t C_BLACK        = 0x0000;
static constexpr uint16_t C_WHITE        = 0xFFFF;
static constexpr uint16_t C_BRASS_HI     = rgb565(0xF6, 0xD2, 0x74);
static constexpr uint16_t C_BRASS        = rgb565(0xC9, 0x98, 0x3C);
static constexpr uint16_t C_BRASS_DARK   = rgb565(0x73, 0x52, 0x1B);
static constexpr uint16_t C_BRASS_DEEP   = rgb565(0x3D, 0x2A, 0x0D);
static constexpr uint16_t C_COPPER_HI    = rgb565(0xF2, 0xA3, 0x66);
static constexpr uint16_t C_COPPER       = rgb565(0xB8, 0x65, 0x32);
static constexpr uint16_t C_COPPER_DARK  = rgb565(0x5E, 0x30, 0x14);
static constexpr uint16_t C_IRON_HI      = rgb565(0x78, 0x7E, 0x86);
static constexpr uint16_t C_IRON         = rgb565(0x42, 0x47, 0x4E);
static constexpr uint16_t C_IRON_DARK    = rgb565(0x21, 0x24, 0x29);
static constexpr uint16_t C_WOOD_HI      = rgb565(0x6E, 0x40, 0x23);
static constexpr uint16_t C_WOOD         = rgb565(0x4B, 0x2A, 0x16);
static constexpr uint16_t C_WOOD_DARK    = rgb565(0x2A, 0x16, 0x0A);
static constexpr uint16_t C_PARCHMENT    = rgb565(0xD8, 0xBE, 0x8E);
static constexpr uint16_t C_PARCH_DARK   = rgb565(0x32, 0x25, 0x17);
static constexpr uint16_t C_GOLD_GLOW    = rgb565(0xFF, 0xDC, 0x52);
static constexpr uint16_t C_AMBER        = rgb565(0xF5, 0x9E, 0x0B);
static constexpr uint16_t C_RUBY         = rgb565(0xE8, 0x2C, 0x44);
static constexpr uint16_t C_RUBY_DARK    = rgb565(0x66, 0x0D, 0x1B);
static constexpr uint16_t C_EMERALD      = rgb565(0x22, 0xD9, 0x6E);
static constexpr uint16_t C_EMERALD_DARK = rgb565(0x0B, 0x5C, 0x2D);
static constexpr uint16_t C_CYAN         = rgb565(0x48, 0xE5, 0xFF);
static constexpr uint16_t C_CYAN_DARK    = rgb565(0x0D, 0x4A, 0x66);
static constexpr uint16_t C_SAPPHIRE     = rgb565(0x36, 0x8E, 0xFF);
static constexpr uint16_t C_SAPPH_DARK   = rgb565(0x0D, 0x33, 0x6E);

// ─── Basic Drawing Primitives ───────────────────────────────────────────────
static inline void putPx(uint16_t *fb, int32_t x, int32_t y, uint16_t col) {
  if ((uint32_t)x < (uint32_t)W && (uint32_t)y < (uint32_t)H) {
    fb[y * W + x] = col;
  }
}

static inline void blendPx(uint16_t *fb, int32_t x, int32_t y, uint16_t col, uint8_t alpha) {
  if ((uint32_t)x < (uint32_t)W && (uint32_t)y < (uint32_t)H && alpha > 0) {
    uint16_t &dst = fb[y * W + x];
    dst = blend565(dst, col, alpha);
  }
}

static inline void fillRect(uint16_t *fb, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t col, uint8_t alpha = 255) {
  int32_t x0 = clampI32(x, 0, W), x1 = clampI32(x + w, 0, W);
  int32_t y0 = clampI32(y, 0, H), y1 = clampI32(y + h, 0, H);
  for (int32_t yy = y0; yy < y1; yy++) {
    uint16_t *row = fb + yy * W;
    if (alpha >= 255) {
      for (int32_t xx = x0; xx < x1; xx++) row[xx] = col;
    } else {
      for (int32_t xx = x0; xx < x1; xx++) row[xx] = blend565(row[xx], col, alpha);
    }
  }
}

static inline void drawHLine(uint16_t *fb, int32_t x0, int32_t x1, int32_t y, uint16_t col, uint8_t alpha = 255) {
  if (x0 > x1) { int32_t t = x0; x0 = x1; x1 = t; }
  fillRect(fb, x0, y, x1 - x0 + 1, 1, col, alpha);
}

static inline void drawVLine(uint16_t *fb, int32_t x, int32_t y0, int32_t y1, uint16_t col, uint8_t alpha = 255) {
  if (y0 > y1) { int32_t t = y0; y0 = y1; y1 = t; }
  fillRect(fb, x, y0, 1, y1 - y0 + 1, col, alpha);
}

static inline void drawRect(uint16_t *fb, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t col, uint8_t alpha = 255) {
  drawHLine(fb, x, x + w - 1, y, col, alpha);
  drawHLine(fb, x, x + w - 1, y + h - 1, col, alpha);
  drawVLine(fb, x, y, y + h - 1, col, alpha);
  drawVLine(fb, x + w - 1, y, y + h - 1, col, alpha);
}

static inline void fillRoundRect(uint16_t *fb, int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t col, uint8_t alpha = 255) {
  if (r < 0) r = 0;
  if (r > w / 2) r = w / 2;
  if (r > h / 2) r = h / 2;
  int32_t r2 = r * r;
  for (int32_t dy = 0; dy < h; dy++) {
    int32_t sy = y + dy;
    if ((uint32_t)sy >= (uint32_t)H) continue;
    int32_t inset = 0;
    if (dy < r) {
      int32_t ry = r - dy;
      while (inset < r && (r - inset) * (r - inset) + ry * ry > r2) inset++;
    } else if (dy >= h - r) {
      int32_t ry = dy - (h - 1 - r);
      while (inset < r && (r - inset) * (r - inset) + ry * ry > r2) inset++;
    }
    drawHLine(fb, x + inset, x + w - 1 - inset, sy, col, alpha);
  }
}

static inline void drawRoundRect(uint16_t *fb, int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t col, uint8_t alpha = 255) {
  if (r < 0) r = 0;
  if (r > w / 2) r = w / 2;
  if (r > h / 2) r = h / 2;
  int32_t r2 = r * r;
  for (int32_t dy = 0; dy < h; dy++) {
    int32_t sy = y + dy;
    if ((uint32_t)sy >= (uint32_t)H) continue;
    int32_t inset = 0;
    if (dy < r) {
      int32_t ry = r - dy;
      while (inset < r && (r - inset) * (r - inset) + ry * ry > r2) inset++;
    } else if (dy >= h - r) {
      int32_t ry = dy - (h - 1 - r);
      while (inset < r && (r - inset) * (r - inset) + ry * ry > r2) inset++;
    }
    int32_t lx = x + inset, rx = x + w - 1 - inset;
    if (dy == 0 || dy == h - 1) {
      drawHLine(fb, lx, rx, sy, col, alpha);
    } else {
      blendPx(fb, lx, sy, col, alpha);
      blendPx(fb, rx, sy, col, alpha);
    }
  }
}

static inline void fillCircle(uint16_t *fb, int32_t cx, int32_t cy, int32_t r, uint16_t col, uint8_t alpha = 255) {
  if (r <= 0) { blendPx(fb, cx, cy, col, alpha); return; }
  int32_t y0 = clampI32(cy - r, 0, H - 1);
  int32_t y1 = clampI32(cy + r, 0, H - 1);
  int32_t r2 = r * r;
  for (int32_t yy = y0; yy <= y1; yy++) {
    int32_t dy = yy - cy;
    int32_t span = (int32_t)sqrtf((float)(r2 - dy * dy));
    drawHLine(fb, cx - span, cx + span, yy, col, alpha);
  }
}

static inline void drawCircle(uint16_t *fb, int32_t cx, int32_t cy, int32_t r, uint16_t col, int32_t thick = 1, uint8_t alpha = 255) {
  if (r <= 0) return;
  int32_t ro = r + (thick - 1) / 2;
  int32_t ri = ro - thick;
  if (ri < 0) ri = 0;
  int32_t ro2 = ro * ro;
  int32_t ri2 = ri * ri;
  int32_t y0 = clampI32(cy - ro - 1, 0, H - 1);
  int32_t y1 = clampI32(cy + ro + 1, 0, H - 1);
  int32_t x0 = clampI32(cx - ro - 1, 0, W - 1);
  int32_t x1 = clampI32(cx + ro + 1, 0, W - 1);
  for (int32_t yy = y0; yy <= y1; yy++) {
    int32_t dy = yy - cy;
    int32_t dy2 = dy * dy;
    uint16_t *row = fb + yy * W;
    for (int32_t xx = x0; xx <= x1; xx++) {
      int32_t dx = xx - cx;
      int32_t d2 = dx * dx + dy2;
      if (d2 <= ro2 && d2 >= ri2) {
        row[xx] = (alpha >= 255) ? col : blend565(row[xx], col, alpha);
      }
    }
  }
}

static inline void drawLine(uint16_t *fb, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t col, uint8_t alpha = 255) {
  int32_t dx = abs(x1 - x0), sx = (x0 < x1) ? 1 : -1;
  int32_t dy = -abs(y1 - y0), sy = (y0 < y1) ? 1 : -1;
  int32_t err = dx + dy;
  for (;;) {
    blendPx(fb, x0, y0, col, alpha);
    if (x0 == x1 && y0 == y1) break;
    int32_t e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

static inline void drawThickLine(uint16_t *fb, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t r, uint16_t col, uint8_t alpha = 255) {
  int32_t dx = x1 - x0, dy = y1 - y0;
  int32_t steps = (abs(dx) > abs(dy)) ? abs(dx) : abs(dy);
  if (steps == 0) { fillCircle(fb, x0, y0, r, col, alpha); return; }
  for (int32_t i = 0; i <= steps; i++) {
    int32_t px = x0 + (dx * i) / steps;
    int32_t py = y0 + (dy * i) / steps;
    fillCircle(fb, px, py, r, col, alpha);
  }
}

// Fast triangle fill (for compass needles, gems, arrows)
static inline void fillTriangle(uint16_t *fb, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint16_t col, uint8_t alpha = 255) {
  if (y0 > y1) { int32_t t=x0; x0=x1; x1=t; t=y0; y0=y1; y1=t; }
  if (y1 > y2) { int32_t t=x1; x1=x2; x2=t; t=y1; y1=y2; y2=t; }
  if (y0 > y1) { int32_t t=x0; x0=x1; x1=t; t=y0; y0=y1; y1=t; }
  int32_t totalH = y2 - y0;
  if (totalH == 0) return;
  for (int32_t y = y0; y <= y2; y++) {
    bool second = (y > y1) || (y1 == y0);
    int32_t segH = second ? (y2 - y1) : (y1 - y0);
    if (segH == 0) continue;
    int32_t xa = x0 + ((x2 - x0) * (y - y0)) / totalH;
    int32_t xb = second ? (x1 + ((x2 - x1) * (y - y1)) / segH)
                        : (x0 + ((x1 - x0) * (y - y0)) / segH);
    drawHLine(fb, xa, xb, y, col, alpha);
  }
}

// ─── Crisp 5x7 Font (ASCII + Basic German Symbols) ─────────────────────────
static inline void getGlyph5x7(char c, uint8_t out[7]) {
  static const uint8_t blank[7] = {0,0,0,0,0,0,0};
  if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
  switch (c) {
    case 'A': { const uint8_t g[7]={0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; memcpy(out,g,7); return; }
    case 'B': { const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; memcpy(out,g,7); return; }
    case 'C': { const uint8_t g[7]={0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}; memcpy(out,g,7); return; }
    case 'D': { const uint8_t g[7]={0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}; memcpy(out,g,7); return; }
    case 'E': { const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; memcpy(out,g,7); return; }
    case 'F': { const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; memcpy(out,g,7); return; }
    case 'G': { const uint8_t g[7]={0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}; memcpy(out,g,7); return; }
    case 'H': { const uint8_t g[7]={0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; memcpy(out,g,7); return; }
    case 'I': { const uint8_t g[7]={0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; memcpy(out,g,7); return; }
    case 'J': { const uint8_t g[7]={0x07,0x02,0x02,0x02,0x12,0x12,0x0C}; memcpy(out,g,7); return; }
    case 'K': { const uint8_t g[7]={0x11,0x12,0x14,0x18,0x14,0x12,0x11}; memcpy(out,g,7); return; }
    case 'L': { const uint8_t g[7]={0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; memcpy(out,g,7); return; }
    case 'M': { const uint8_t g[7]={0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; memcpy(out,g,7); return; }
    case 'N': { const uint8_t g[7]={0x11,0x19,0x15,0x13,0x11,0x11,0x11}; memcpy(out,g,7); return; }
    case 'O': { const uint8_t g[7]={0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; memcpy(out,g,7); return; }
    case 'P': { const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; memcpy(out,g,7); return; }
    case 'Q': { const uint8_t g[7]={0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; memcpy(out,g,7); return; }
    case 'R': { const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; memcpy(out,g,7); return; }
    case 'S': { const uint8_t g[7]={0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; memcpy(out,g,7); return; }
    case 'T': { const uint8_t g[7]={0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; memcpy(out,g,7); return; }
    case 'U': { const uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; memcpy(out,g,7); return; }
    case 'V': { const uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x0A,0x04}; memcpy(out,g,7); return; }
    case 'W': { const uint8_t g[7]={0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; memcpy(out,g,7); return; }
    case 'X': { const uint8_t g[7]={0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}; memcpy(out,g,7); return; }
    case 'Y': { const uint8_t g[7]={0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; memcpy(out,g,7); return; }
    case 'Z': { const uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; memcpy(out,g,7); return; }
    case '0': { const uint8_t g[7]={0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}; memcpy(out,g,7); return; }
    case '1': { const uint8_t g[7]={0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}; memcpy(out,g,7); return; }
    case '2': { const uint8_t g[7]={0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}; memcpy(out,g,7); return; }
    case '3': { const uint8_t g[7]={0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}; memcpy(out,g,7); return; }
    case '4': { const uint8_t g[7]={0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}; memcpy(out,g,7); return; }
    case '5': { const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x01,0x01,0x1E}; memcpy(out,g,7); return; }
    case '6': { const uint8_t g[7]={0x0E,0x10,0x10,0x1E,0x11,0x11,0x0E}; memcpy(out,g,7); return; }
    case '7': { const uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; memcpy(out,g,7); return; }
    case '8': { const uint8_t g[7]={0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; memcpy(out,g,7); return; }
    case '9': { const uint8_t g[7]={0x0E,0x11,0x11,0x0F,0x01,0x01,0x0E}; memcpy(out,g,7); return; }
    case ':': { const uint8_t g[7]={0x00,0x04,0x04,0x00,0x04,0x04,0x00}; memcpy(out,g,7); return; }
    case '.': { const uint8_t g[7]={0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}; memcpy(out,g,7); return; }
    case '-': { const uint8_t g[7]={0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; memcpy(out,g,7); return; }
    case '+': { const uint8_t g[7]={0x00,0x04,0x04,0x1F,0x04,0x04,0x00}; memcpy(out,g,7); return; }
    case '/': { const uint8_t g[7]={0x01,0x02,0x02,0x04,0x08,0x08,0x10}; memcpy(out,g,7); return; }
    case '!': { const uint8_t g[7]={0x04,0x04,0x04,0x04,0x04,0x00,0x04}; memcpy(out,g,7); return; }
    case '?': { const uint8_t g[7]={0x0E,0x11,0x01,0x06,0x04,0x00,0x04}; memcpy(out,g,7); return; }
    case '<': { const uint8_t g[7]={0x02,0x04,0x08,0x10,0x08,0x04,0x02}; memcpy(out,g,7); return; }
    case '>': { const uint8_t g[7]={0x08,0x04,0x02,0x01,0x02,0x04,0x08}; memcpy(out,g,7); return; }
    case '=': { const uint8_t g[7]={0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}; memcpy(out,g,7); return; }
    case '%': { const uint8_t g[7]={0x19,0x1A,0x02,0x04,0x08,0x0B,0x13}; memcpy(out,g,7); return; }
    default:  memcpy(out, blank, 7); return;
  }
}

static inline int32_t textW(const char *s, int32_t scale = 1) {
  if (!s || !*s) return 0;
  int32_t n = (int32_t)strlen(s);
  return (n * 6 - 1) * scale;
}

static inline void drawText(uint16_t *fb, const char *s, int32_t x, int32_t y, uint16_t col, int32_t scale = 1, uint8_t alpha = 255) {
  if (!s || alpha == 0) return;
  for (int32_t i = 0; s[i]; i++) {
    uint8_t g[7];
    getGlyph5x7(s[i], g);
    int32_t ox = x + i * 6 * scale;
    for (int32_t gy = 0; gy < 7; gy++) {
      uint8_t bits = g[gy];
      if (!bits) continue;
      for (int32_t gx = 0; gx < 5; gx++) {
        if (bits & (0x10 >> gx)) {
          if (scale == 1) blendPx(fb, ox + gx, y + gy, col, alpha);
          else fillRect(fb, ox + gx * scale, y + gy * scale, scale, scale, col, alpha);
        }
      }
    }
  }
}

static inline void drawCenteredText(uint16_t *fb, const char *s, int32_t cx, int32_t y, uint16_t col, int32_t scale = 1, uint8_t alpha = 255) {
  drawText(fb, s, cx - textW(s, scale) / 2, y, col, scale, alpha);
}

// ─── Procedural Antique Background Textures (Zero Heap, Fast Integer) ───────
static inline void drawRivet(uint16_t *fb, int32_t cx, int32_t cy, uint16_t hi, uint16_t mid, uint16_t dark) {
  fillCircle(fb, cx + 1, cy + 1, 2, dark);
  fillCircle(fb, cx, cy, 2, mid);
  putPx(fb, cx - 1, cy - 1, hi);
}

static inline void drawCornerBrackets(uint16_t *fb, uint16_t plate, uint16_t hi, uint16_t dark) {
  // 4 antique riveted iron/brass chest corners
  for (int c = 0; c < 4; c++) {
    int sx = (c & 1) ? (W - 18) : 0;
    int sy = (c & 2) ? (H - 18) : 0;
    fillRect(fb, sx, sy, 18, 5, plate);
    fillRect(fb, (c & 1) ? (W - 5) : 0, sy, 5, 18, plate);
    drawRivet(fb, (c & 1) ? (W - 12) : 11, (c & 2) ? (H - 3) : 2, hi, plate, dark);
    drawRivet(fb, (c & 1) ? (W - 3) : 2, (c & 2) ? (H - 12) : 11, hi, plate, dark);
  }
}

// 1. Mahogany wood planks + dark iron corners (Vault & Safe Dial)
static inline void drawWoodBg(uint16_t *fb, uint16_t baseCol, uint16_t darkCol, uint16_t hiCol, bool ironCorners = true) {
  for (int32_t y = 0; y < H; y++) {
    int32_t plank = y / 34;
    int32_t localY = y % 34;
    bool seam = (localY == 0);
    bool bevel = (localY == 1);
    int32_t shadeBase = (plank & 1) ? 14 : -4;
    int32_t vy = abs(y - H / 2);
    uint16_t *row = fb + y * W;
    for (int32_t x = 0; x < W; x++) {
      if (seam) {
        row[x] = scale565(darkCol, 130);
        continue;
      }
      // Gentle smooth horizontal wood fiber wave (zero blocky rects)
      int32_t wave = ((y * 5 + plank * 17 + ((x * 3) >> 5)) & 15);
      int32_t grain = (wave < 8) ? wave : (15 - wave); // triangle wave 0..7
      uint16_t col = bevel ? blend565(baseCol, hiCol, 70)
                   : blend565(darkCol, hiCol, (uint8_t)(88 + grain * 14));
      int32_t vx = abs(x - W / 2);
      int32_t vig = (vx * 48) / (W / 2) + (vy * 52) / (H / 2);
      int32_t bright = clampI32(236 + shadeBase - vig, 108, 255);
      row[x] = scale565(col, (uint8_t)bright);
    }
  }
  drawRect(fb, 0, 0, W, H, C_IRON_DARK);
  drawRect(fb, 1, 1, W - 2, H - 2, ironCorners ? C_IRON : C_BRASS_DARK);
  if (ironCorners) drawCornerBrackets(fb, C_IRON, C_IRON_HI, C_IRON_DARK);
  else drawCornerBrackets(fb, C_BRASS, C_BRASS_HI, C_BRASS_DEEP);
}

// 2. Dark weathered slate + brass trim (Compass Rune Seal)
static inline void drawSlateBg(uint16_t *fb) {
  const uint16_t cBase = rgb565(0x1E, 0x24, 0x2E);
  const uint16_t cHi   = rgb565(0x28, 0x30, 0x3D);
  const uint16_t cDark = rgb565(0x13, 0x17, 0x1E);
  for (int32_t y = 0; y < H; y++) {
    uint16_t *row = fb + y * W;
    int32_t vy = abs(y - H / 2);
    for (int32_t x = 0; x < W; x++) {
      // Subtle low-contrast mottled slate (no harsh checkerboard)
      uint8_t n = (uint8_t)(hashU32((uint32_t)(x * 37 + y * 197)) & 31);
      int32_t strata = ((y * 2 + (x >> 4)) & 7);
      uint16_t col = (strata < 2) ? cHi : cBase;
      if (n < 5) col = blend565(col, cDark, 90);
      else if (n > 27) col = blend565(col, cHi, 80);
      int32_t vig = (abs(x - W / 2) * 58) / (W / 2) + (vy * 62) / (H / 2);
      row[x] = scale565(col, (uint8_t)clampI32(248 - vig, 120, 255));
    }
  }
  drawRect(fb, 0, 0, W, H, C_BRASS_DEEP);
  drawRect(fb, 2, 2, W - 4, H - 4, C_BRASS_DARK);
  drawCornerBrackets(fb, C_BRASS, C_BRASS_HI, C_BRASS_DEEP);
}

// 3. Riveted brushed iron plates + amber corner lamp glow (Clockwork Gear Maze)
static inline void drawSteampunkBg(uint16_t *fb) {
  const uint16_t cPlate = rgb565(0x36, 0x39, 0x3F);
  const uint16_t cDark  = rgb565(0x1D, 0x1F, 0x24);
  for (int32_t y = 0; y < H; y++) {
    uint16_t *row = fb + y * W;
    bool hSeam = (y == 57 || y == 114);
    for (int32_t x = 0; x < W; x++) {
      bool vSeam = (x == 68 || x == 252);
      if (hSeam || vSeam) {
        row[x] = cDark;
        continue;
      }
      int32_t brush = (y & 3) * 4;
      uint16_t col = scale565(cPlate, (uint8_t)(214 + brush));
      int32_t dx = (x < W / 2) ? x : (W - 1 - x);
      int32_t dy = (y < H / 2) ? y : (H - 1 - y);
      int32_t dist = dx + dy;
      if (dist < 46) {
        col = blend565(col, C_AMBER, (uint8_t)(((46 - dist) * 75) / 46));
      }
      row[x] = col;
    }
  }
  drawRect(fb, 0, 0, W, H, C_COPPER_DARK);
  drawRect(fb, 2, 2, W - 4, H - 4, C_COPPER);
  drawRivet(fb, 8, 8, C_COPPER_HI, C_COPPER, C_COPPER_DARK);
  drawRivet(fb, W - 9, 8, C_COPPER_HI, C_COPPER, C_COPPER_DARK);
  drawRivet(fb, 8, H - 9, C_COPPER_HI, C_COPPER, C_COPPER_DARK);
  drawRivet(fb, W - 9, H - 9, C_COPPER_HI, C_COPPER, C_COPPER_DARK);
}

// 4. Carved basalt temple stone + gold frame (Rune Cipher)
static inline void drawBasaltBg(uint16_t *fb) {
  const uint16_t cStone = rgb565(0x1B, 0x21, 0x28);
  const uint16_t cHi    = rgb565(0x26, 0x2D, 0x36);
  const uint16_t cDark  = rgb565(0x12, 0x16, 0x1C);
  for (int32_t y = 0; y < H; y++) {
    uint16_t *row = fb + y * W;
    bool hCut = (y % 42 == 0);
    for (int32_t x = 0; x < W; x++) {
      bool vCut = ((x + (y / 42) * 32) % 64 == 0);
      if (hCut || vCut) {
        row[x] = cDark;
        continue;
      }
      uint8_t n = (uint8_t)(hashU32((uint32_t)(x * 53 + y * 193)) & 15);
      uint16_t col = (n < 4) ? cDark : ((n > 12) ? cHi : cStone);
      int32_t vig = (abs(x - W / 2) * 48) / (W / 2) + (abs(y - H / 2) * 52) / (H / 2);
      row[x] = scale565(col, (uint8_t)clampI32(248 - vig, 125, 255));
    }
  }
  drawRect(fb, 0, 0, W, H, C_BRASS_DEEP);
  drawRect(fb, 2, 2, W - 4, H - 4, C_BRASS);
  drawCornerBrackets(fb, C_BRASS, C_BRASS_HI, C_BRASS_DEEP);
}

// ─── Shared Ornate UI Elements ──────────────────────────────────────────────
static inline void drawJewel(uint16_t *fb, int32_t cx, int32_t cy, int32_t r, uint16_t litCol, uint16_t darkCol, bool lit) {
  fillCircle(fb, cx, cy, r + 2, C_BRASS_DEEP);
  drawCircle(fb, cx, cy, r + 2, C_BRASS, 1);
  uint16_t base = lit ? litCol : scale565(darkCol, 150);
  // Faceted diamond inside brass bezel
  fillTriangle(fb, cx, cy - r, cx + r, cy, cx, cy, brighten565(base, lit ? 95 : 20));
  fillTriangle(fb, cx, cy - r, cx - r, cy, cx, cy, base);
  fillTriangle(fb, cx, cy + r, cx - r, cy, cx, cy, scale565(base, 175));
  fillTriangle(fb, cx, cy + r, cx + r, cy, cx, cy, scale565(base, 130));
  if (lit) {
    putPx(fb, cx - r / 3, cy - r / 2, C_WHITE);
    putPx(fb, cx - r / 3 + 1, cy - r / 2, C_WHITE);
    // Soft outer halo
    drawCircle(fb, cx, cy, r + 4, litCol, 1, 70);
  }
}

static inline void drawKeyhole(uint16_t *fb, int32_t cx, int32_t cy, int32_t r, uint16_t glowCol, bool active) {
  if (active) fillCircle(fb, cx, cy, r + 4, glowCol, 60);
  fillCircle(fb, cx, cy, r, active ? C_BRASS_HI : C_BRASS);
  drawCircle(fb, cx, cy, r, C_BRASS_DEEP, 2);
  drawCircle(fb, cx, cy, r - 3, active ? glowCol : C_BRASS_DARK, 1);
  // Classic keyhole slot
  fillCircle(fb, cx, cy - r / 4, r / 3, C_BLACK);
  fillTriangle(fb, cx, cy - 1, cx - r / 3, cy + r / 2 + 1, cx + r / 3, cy + r / 2 + 1, C_BLACK);
}

static inline void drawRune(uint16_t *fb, uint8_t runeId, int32_t cx, int32_t cy, int32_t r, uint16_t col) {
  switch (runeId % 6) {
    case 0: // Sun
      fillCircle(fb, cx, cy, r / 2, col);
      for (int i = 0; i < 8; i++) {
        float a = i * (PI_F / 4.0f);
        int32_t x0 = cx + (int32_t)lrintf(cosf(a) * (r * 0.65f));
        int32_t y0 = cy + (int32_t)lrintf(sinf(a) * (r * 0.65f));
        int32_t x1 = cx + (int32_t)lrintf(cosf(a) * r);
        int32_t y1 = cy + (int32_t)lrintf(sinf(a) * r);
        drawLine(fb, x0, y0, x1, y1, col);
      }
      break;
    case 1: // Crescent Moon
      fillCircle(fb, cx, cy, r - 1, col);
      fillCircle(fb, cx + r / 2, cy - r / 5, r - 2, rgb565(0x18, 0x1E, 0x26));
      break;
    case 2: // 4-Point North Star
      fillTriangle(fb, cx, cy - r, cx - 2, cy, cx + 2, cy, col);
      fillTriangle(fb, cx, cy + r, cx - 2, cy, cx + 2, cy, col);
      fillTriangle(fb, cx - r, cy, cx, cy - 2, cx, cy + 2, col);
      fillTriangle(fb, cx + r, cy, cx, cy - 2, cx, cy + 2, col);
      break;
    case 3: // Anchor
      drawCircle(fb, cx, cy - r + 2, 2, col);
      drawVLine(fb, cx, cy - r + 4, cy + r - 1, col);
      drawHLine(fb, cx - r / 2, cx + r / 2, cy - r / 4, col);
      drawLine(fb, cx - r + 2, cy + r / 3, cx, cy + r - 1, col);
      drawLine(fb, cx + r - 2, cy + r / 3, cx, cy + r - 1, col);
      break;
    case 4: // Wave
      drawLine(fb, cx - r, cy - 1, cx - r / 2, cy - r / 2, col);
      drawLine(fb, cx - r / 2, cy - r / 2, cx, cy + 1, col);
      drawLine(fb, cx, cy + 1, cx + r / 2, cy - r / 2, col);
      drawLine(fb, cx + r / 2, cy - r / 2, cx + r, cy + 1, col);
      drawLine(fb, cx - r, cy + 3, cx - r / 2, cy + 0, col);
      drawLine(fb, cx - r / 2, cy + 0, cx, cy + 5, col);
      drawLine(fb, cx, cy + 5, cx + r / 2, cy + 0, col);
      drawLine(fb, cx + r / 2, cy + 0, cx + r, cy + 5, col);
      break;
    case 5: // Feather / Arrowhead
      drawLine(fb, cx - r + 1, cy + r - 1, cx + r - 1, cy - r + 1, col);
      drawLine(fb, cx - r / 2, cy + 1, cx + r / 2, cy - r / 2, col);
      drawLine(fb, cx, cy + r / 2, cx + r - 2, cy - r / 2, col);
      break;
  }
}

static inline void drawBackPill(uint16_t *fb) {
  fillRoundRect(fb, 5, 5, 24, 18, 4, C_BRASS_DEEP, 220);
  drawRoundRect(fb, 5, 5, 24, 18, 4, C_BRASS_HI);
  drawCenteredText(fb, "<", 17, 11, C_GOLD_GLOW, 1);
}

static inline bool isBackHit(int16_t tx, int16_t ty) {
  return tx >= 0 && tx < 36 && ty >= 0 && ty < 30;
}

static inline void drawOsdPill(uint16_t *fb, const char *txt, uint8_t alpha, uint16_t accent) {
  if (!txt || !txt[0] || alpha < 6) return;
  int32_t tw = textW(txt, 1);
  int32_t pw = tw + 16;
  int32_t ph = 17;
  int32_t px = (W - pw) / 2;
  int32_t py = H - 23;
  fillRoundRect(fb, px, py, pw, ph, 4, rgb565(0x0E, 0x11, 0x18), (uint8_t)((alpha * 220) >> 8));
  drawRoundRect(fb, px, py, pw, ph, 4, accent, alpha);
  drawText(fb, txt, px + 8, py + 5, C_WHITE, 1, alpha);
}

static inline void drawSparkle(uint16_t *fb, int32_t cx, int32_t cy, int32_t arm, uint16_t col, uint8_t alpha = 255) {
  drawLine(fb, cx - arm, cy, cx + arm, cy, col, alpha);
  drawLine(fb, cx, cy - arm, cx, cy + arm, col, alpha);
  if (arm >= 4) {
    int32_t d = (arm * 2) / 3;
    drawLine(fb, cx - d, cy - d, cx + d, cy + d, brighten565(col, 90), (uint8_t)(alpha / 2));
    drawLine(fb, cx - d, cy + d, cx + d, cy - d, brighten565(col, 90), (uint8_t)(alpha / 2));
  }
  blendPx(fb, cx, cy, C_WHITE, alpha);
}

} // namespace chest_render
