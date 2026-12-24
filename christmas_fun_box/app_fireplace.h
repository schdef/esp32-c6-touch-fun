#pragma once

#include "board_hw.h"

// ─── App 3: Gemütliches Kaminfeuer ──────────────────────────────────────────
class AppFireplace {
public:
  static const int FW = 38;
  static const int FH = 36;
  uint8_t heat[FW * FH];

  struct Ember {
    float x, y, vx, vy;
    uint8_t life;
  };
  static const int N_EMBERS = 24;
  Ember embers[N_EMBERS];

  uint8_t flamePalette = 0; // 0 = Gemütlich, 1 = Magisch, 2 = Eiszauber
  uint32_t stokeUntilMs = 0;

  void enter() {
    memset(heat, 0, sizeof(heat));
    for (int i = 0; i < N_EMBERS; i++) embers[i].life = 0;
    stokeUntilMs = millis() + 800;
  }

  bool update(BoardHW &hw, const InputState &in) {
    Arduino_GFX *g = hw.gfx;
    uint32_t now = in.now;

    if (in.wasTap && in.ty > 26) {
      if (in.ty > 266) {
        flamePalette = (flamePalette + 1) % 3;
      }
      stokeUntilMs = now + 1800;
      spawnEmbers(12);
    }
    if (in.shaken) {
      stokeUntilMs = now + 2000;
      spawnEmbers(18);
    }

    bool stoked = (now < stokeUntilMs);

    for (int x = 0; x < FW; x++) {
      int distMid = abs(x - FW / 2);
      int base = stoked ? 255 : 225;
      base -= distMid * 6;
      if (base < 0) base = 0;
      int val = base + random(-35, 35);
      heat[(FH - 1) * FW + x] = (uint8_t)constrain(val, 0, 255);
    }

    int wind = in.imuOk ? (int)constrain(-in.smoothAx * 2.0f, -1, 1) : 0;
    for (int y = 0; y < FH - 1; y++) {
      for (int x = 0; x < FW; x++) {
        int sx = constrain(x + wind + random(-1, 2), 0, FW - 1);
        int below = heat[(y + 1) * FW + sx];
        int cool  = random(4, stoked ? 13 : 18);
        int nv = below - cool;
        heat[y * FW + x] = (nv > 0) ? (uint8_t)nv : 0;
      }
    }

    g->fillScreen(0x2081);
    bool goHome = hw.drawHeaderBar("KAMINFEUER", C_BROWN_DARK, in);

    for (int by = 28; by < 270; by += 14) {
      g->drawFastHLine(0, by, LCD_W, 0x38C2);
      int off = ((by / 14) % 2) * 14;
      for (int bx = off; bx < LCD_W; bx += 28) {
        g->drawFastVLine(bx, by, 14, 0x38C2);
      }
    }

    g->fillRect(4, 34, LCD_W - 8, 12, C_BROWN);
    g->drawRect(4, 34, LCD_W - 8, 12, C_GOLD);

    for (int gx = 10; gx < LCD_W - 10; gx += 12) {
      g->fillCircle(gx, 46, 5, C_GREEN_DARK);
      bool b = ((now / 350 + gx) % 2) == 0;
      g->fillCircle(gx, 47, 2, b ? C_GOLD : C_RED);
    }

    drawStocking(g, 24, 52, C_RED, C_WHITE);
    drawStocking(g, 76, 52, C_GREEN, C_GOLD);
    drawStocking(g, 128, 52, C_RED, C_WHITE);

    const int hx = 10, hy = 98, hwPx = 152, hhPx = 154;
    g->fillRoundRect(hx - 4, hy - 4, hwPx + 8, hhPx + 8, 8, C_GRAY_DARK);
    g->fillRect(hx, hy, hwPx, hhPx, C_BLACK);

    for (int y = 0; y < FH; y++) {
      for (int x = 0; x < FW; x++) {
        uint8_t h = heat[y * FW + x];
        if (h > 22) {
          g->fillRect(hx + x * 4, hy + 4 + y * 4, 4, 4, heatColor(h, flamePalette));
        }
      }
    }

    if (random(0, 100) < (stoked ? 55 : 22)) spawnEmbers(1);
    for (int i = 0; i < N_EMBERS; i++) {
      if (embers[i].life > 0) {
        embers[i].x += embers[i].vx + (in.imuOk ? -in.smoothAx * 0.6f : 0);
        embers[i].y += embers[i].vy;
        embers[i].life--;
        if (embers[i].x > hx + 2 && embers[i].x < hx + hwPx - 2 && embers[i].y > hy + 2) {
          uint16_t ec = (flamePalette == 0) ? C_GOLD : (flamePalette == 1 ? C_GREEN : C_CYAN);
          g->fillRect((int16_t)embers[i].x, (int16_t)embers[i].y, 2, 2, ec);
        }
      }
    }

    g->fillRoundRect(22, 232, 128, 16, 6, C_BROWN_DARK);
    g->drawRoundRect(22, 232, 128, 16, 6, C_BROWN);
    g->fillCircle(28, 240, 6, C_BROWN);
    g->fillCircle(144, 240, 6, C_BROWN);
    g->drawFastHLine(46, 238, 22, C_ORANGE);
    g->drawFastHLine(88, 242, 28, C_RED);

    static const char *names[] = { "Flamme: Gemütlich", "Flamme: Magisch", "Flamme: Eiszauber" };
    g->fillRoundRect(16, 266, 140, 26, 6, C_BROWN_DARK);
    g->drawRoundRect(16, 266, 140, 26, 6, C_GOLD);
    hw.drawCenteredText(names[flamePalette], 275, 1, C_GOLD);
    hw.drawCenteredText("Tippen / Schütteln", 300, 1, C_GRAY);

    return goHome;
  }

private:
  void spawnEmbers(int count) {
    int spawned = 0;
    for (int i = 0; i < N_EMBERS && spawned < count; i++) {
      if (embers[i].life == 0) {
        embers[i].x = random(36, 136);
        embers[i].y = random(210, 232);
        embers[i].vx = random(-8, 9) / 10.0f;
        embers[i].vy = -1.2f - random(0, 18) / 10.0f;
        embers[i].life = 20 + random(0, 24);
        spawned++;
      }
    }
  }

  void drawStocking(Arduino_GFX *g, int16_t x, int16_t y, uint16_t col, uint16_t trim) {
    g->fillRect(x, y, 16, 6, trim);
    g->fillRect(x + 2, y + 6, 12, 18, col);
    g->fillRoundRect(x + 2, y + 20, 20, 10, 4, col);
  }

  uint16_t heatColor(uint8_t h, uint8_t pal) {
    if (pal == 0) {
      if (h > 220) return C_WHITE;
      if (h > 175) return C_YELLOW;
      if (h > 125) return C_ORANGE;
      if (h > 75)  return C_RED;
      return C_RED_DARK;
    } else if (pal == 1) {
      if (h > 220) return C_WHITE;
      if (h > 175) return C_GOLD;
      if (h > 120) return C_GREEN;
      if (h > 70)  return C_GREEN_DARK;
      return 0x0241;
    } else {
      if (h > 220) return C_WHITE;
      if (h > 175) return C_CYAN;
      if (h > 120) return C_MAGENTA;
      if (h > 70)  return 0x5018;
      return C_NAVY;
    }
  }
};
