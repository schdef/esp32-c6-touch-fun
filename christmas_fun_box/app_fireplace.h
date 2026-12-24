#pragma once

#include "board_hw.h"

// ─── App 3: Cozy Pocket Yule-Log Fireplace ──────────────────────────────────
// Tap the fire to stoke it / toss a magic pine cone (classic <-> blue/green Xmas flames!)
// Shake the board to fan a shower of golden sparks!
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

  uint8_t flamePalette = 0; // 0 = classic warm, 1 = magic emerald/gold, 2 = frost cyan/violet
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

    // 1. Seed bottom row of fire simulation
    for (int x = 0; x < FW; x++) {
      int distMid = abs(x - FW / 2);
      int base = stoked ? 255 : 225;
      base -= distMid * 6;
      if (base < 0) base = 0;
      int val = base + random(-35, 35);
      heat[(FH - 1) * FW + x] = (uint8_t)constrain(val, 0, 255);
    }

    // 2. Propagate upward with cooling & gentle IMU wind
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

    // ─── Draw Scene ──────────────────────────────────────────────────────────
    g->fillScreen(0x2081); // cozy dark brick wall
    bool goHome = hw.drawHeaderBar("YULE FIREPLACE", C_BROWN_DARK, in);

    // Brick pattern around hearth
    for (int by = 28; by < 270; by += 14) {
      g->drawFastHLine(0, by, LCD_W, 0x38C2);
      int off = ((by / 14) % 2) * 14;
      for (int bx = off; bx < LCD_W; bx += 28) {
        g->drawFastVLine(bx, by, 14, 0x38C2);
      }
    }

    // Wooden Mantelpiece
    g->fillRect(4, 34, LCD_W - 8, 12, C_BROWN);
    g->drawRect(4, 34, LCD_W - 8, 12, C_GOLD);

    // Garland & blinking fairy lights on mantel
    for (int gx = 10; gx < LCD_W - 10; gx += 12) {
      g->fillCircle(gx, 46, 5, C_GREEN_DARK);
      bool b = ((now / 350 + gx) % 2) == 0;
      g->fillCircle(gx, 47, 2, b ? C_GOLD : C_RED);
    }

    // Hanging Christmas stockings!
    drawStocking(g, 24, 52, C_RED, C_WHITE);
    drawStocking(g, 76, 52, C_GREEN, C_GOLD);
    drawStocking(g, 128, 52, C_RED, C_WHITE);

    // Hearth dark opening
    const int hx = 10, hy = 98, hwPx = 152, hhPx = 154;
    g->fillRoundRect(hx - 4, hy - 4, hwPx + 8, hhPx + 8, 8, C_GRAY_DARK);
    g->fillRect(hx, hy, hwPx, hhPx, C_BLACK);

    // Render pixel-art fire (4x4 blocks -> 152x144)
    for (int y = 0; y < FH; y++) {
      for (int x = 0; x < FW; x++) {
        uint8_t h = heat[y * FW + x];
        if (h > 22) {
          g->fillRect(hx + x * 4, hy + 4 + y * 4, 4, 4, heatColor(h, flamePalette));
        }
      }
    }

    // Rising glowing embers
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

    // Yule logs at bottom of hearth
    g->fillRoundRect(22, 232, 128, 16, 6, C_BROWN_DARK);
    g->drawRoundRect(22, 232, 128, 16, 6, C_BROWN);
    g->fillCircle(28, 240, 6, C_BROWN);
    g->fillCircle(144, 240, 6, C_BROWN);
    // Glowing ember cracks on logs
    g->drawFastHLine(46, 238, 22, C_ORANGE);
    g->drawFastHLine(88, 242, 28, C_RED);

    // Footer button to switch flame magic
    static const char *names[] = { "Flame: Cozy", "Flame: Magic", "Flame: Frost" };
    g->fillRoundRect(20, 266, 132, 26, 6, C_BROWN_DARK);
    g->drawRoundRect(20, 266, 132, 26, 6, C_GOLD);
    hw.drawCenteredText(names[flamePalette], 275, 1, C_GOLD);
    hw.drawCenteredText("Tap fire / Shake sparks", 300, 1, C_GRAY);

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
      // Warm Yule fire
      if (h > 220) return C_WHITE;
      if (h > 175) return C_YELLOW;
      if (h > 125) return C_ORANGE;
      if (h > 75)  return C_RED;
      return C_RED_DARK;
    } else if (pal == 1) {
      // Magic Xmas pine-cone fire (gold + emerald)
      if (h > 220) return C_WHITE;
      if (h > 175) return C_GOLD;
      if (h > 120) return C_GREEN;
      if (h > 70)  return C_GREEN_DARK;
      return 0x0241;
    } else {
      // Northern lights frost fire
      if (h > 220) return C_WHITE;
      if (h > 175) return C_CYAN;
      if (h > 120) return C_MAGENTA;
      if (h > 70)  return 0x5018;
      return C_NAVY;
    }
  }
};
