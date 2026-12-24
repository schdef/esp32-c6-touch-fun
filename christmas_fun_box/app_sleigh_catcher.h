#pragma once

#include "board_hw.h"

// ─── App 5: Schlitten-Fangen (IMU-Neigungsspiel) ────────────────────────────
class AppSleighCatcher {
public:
  enum ItemKind : uint8_t { GIFT_RED = 0, GIFT_GOLD = 1, COAL = 2, FRUITCAKE = 3 };
  struct Item {
    bool active;
    float x, y, vy;
    ItemKind kind;
  };
  static const int MAX_ITEMS = 8;
  Item items[MAX_ITEMS];

  float sleighX = 86.0f;
  int score = 0;
  int highScore = 0;
  int lives = 3;
  bool gameOver = false;
  uint32_t nextSpawnMs = 0;
  uint32_t flashRedUntilMs = 0;
  uint32_t flashGoldUntilMs = 0;

  void enter() {
    resetGame();
  }

  void resetGame() {
    sleighX = LCD_W / 2.0f;
    score = 0;
    lives = 3;
    gameOver = false;
    nextSpawnMs = millis() + 450;
    flashRedUntilMs = 0;
    flashGoldUntilMs = 0;
    for (int i = 0; i < MAX_ITEMS; i++) items[i].active = false;
  }

  bool update(BoardHW &hw, const InputState &in) {
    Arduino_GFX *g = hw.gfx;
    uint32_t now = in.now;

    uint16_t bg = C_NIGHT_DEEP;
    if (now < flashRedUntilMs) bg = 0x4000;
    else if (now < flashGoldUntilMs) bg = 0x2180;
    g->fillScreen(bg);

    bool goHome = hw.drawHeaderBar("SCHLITTEN", C_NAVY, in);

    if (gameOver) {
      drawGameOver(hw, g);
      if (in.wasTap && in.ty > 170) resetGame();
      return goHome;
    }

    if (in.imuOk) {
      float tilt = -in.smoothAx;
      if (fabsf(tilt) > 0.06f) {
        sleighX += tilt * 11.5f;
      }
    }
    if (in.touching && in.ty > 30) {
      sleighX += (in.tx - sleighX) * 0.25f;
    }
    sleighX = constrain(sleighX, 24.0f, LCD_W - 24.0f);

    float speedMul = 1.0f + min(score / 220.0f, 1.4f);
    if (now >= nextSpawnMs) {
      spawnItem(speedMul);
      uint32_t interval = (uint32_t)max(340, 820 - score * 2);
      nextSpawnMs = now + interval;
    }

    const float sleighY = 276.0f;
    for (int i = 0; i < MAX_ITEMS; i++) {
      if (!items[i].active) continue;
      items[i].y += items[i].vy;

      if (items[i].y >= sleighY - 12 && items[i].y <= sleighY + 14 &&
          fabsf(items[i].x - sleighX) < 26.0f) {
        items[i].active = false;
        if (items[i].kind == GIFT_RED) {
          score += 10;
        } else if (items[i].kind == GIFT_GOLD) {
          score += 25;
          flashGoldUntilMs = now + 180;
        } else {
          lives--;
          flashRedUntilMs = now + 260;
          if (lives <= 0) {
            gameOver = true;
            if (score > highScore) highScore = score;
          }
        }
        continue;
      }

      if (items[i].y > LCD_H + 10) {
        items[i].active = false;
      }
    }

    for (int s = 0; s < 14; s++) {
      int16_t sx = (s * 37 + 13) % LCD_W;
      int16_t sy = 44 + (s * 53) % 210;
      g->drawPixel(sx, sy, ((now / 400 + s) % 2) ? C_WHITE : C_GRAY);
    }

    char hudBuf[24];
    snprintf(hudBuf, sizeof(hudBuf), "PUNKTE:%d", score);
    hw.drawText(hudBuf, 6, 30, 1, C_GOLD);

    for (int h = 0; h < 3; h++) {
      uint16_t hc = (h < lives) ? C_RED : C_GRAY_DARK;
      int16_t hx = LCD_W - 14 - h * 14;
      g->fillCircle(hx - 2, 32, 3, hc);
      g->fillCircle(hx + 2, 32, 3, hc);
      g->fillTriangle(hx - 5, 33, hx + 5, 33, hx, 39, hc);
    }

    for (int i = 0; i < MAX_ITEMS; i++) {
      if (!items[i].active) continue;
      int16_t ix = (int16_t)items[i].x;
      int16_t iy = (int16_t)items[i].y;
      if (items[i].kind == GIFT_RED) {
        g->fillRoundRect(ix - 8, iy - 8, 16, 16, 2, C_RED);
        g->fillRect(ix - 1, iy - 8, 3, 16, C_GOLD);
        g->fillRect(ix - 8, iy - 1, 16, 3, C_GOLD);
      } else if (items[i].kind == GIFT_GOLD) {
        g->fillRoundRect(ix - 9, iy - 9, 18, 18, 3, C_GOLD);
        g->fillRect(ix - 2, iy - 9, 4, 18, C_RED);
        g->fillRect(ix - 9, iy - 2, 18, 4, C_RED);
      } else if (items[i].kind == COAL) {
        g->fillCircle(ix, iy, 8, C_GRAY_DARK);
        g->fillCircle(ix - 3, iy - 2, 4, 0x4A49);
        g->drawPixel(ix + 2, iy + 2, C_ORANGE);
      } else {
        g->fillRoundRect(ix - 9, iy - 6, 18, 12, 3, C_BROWN);
        g->fillRect(ix - 5, iy - 3, 3, 3, C_GREEN);
        g->fillRect(ix + 2, iy - 2, 3, 3, C_RED);
        g->fillRect(ix - 1, iy + 1, 3, 3, C_YELLOW);
      }
    }

    g->fillRect(0, 294, LCD_W, 26, C_SNOW);

    int16_t sx = (int16_t)sleighX;
    int16_t sy = (int16_t)sleighY;
    g->drawFastHLine(sx - 22, sy + 14, 44, C_GOLD);
    g->drawFastHLine(sx - 22, sy + 15, 44, C_GOLD);
    g->drawLine(sx - 22, sy + 14, sx - 26, sy + 8, C_GOLD);
    g->drawLine(sx + 22, sy + 14, sx + 26, sy + 8, C_GOLD);
    g->fillRoundRect(sx - 20, sy, 40, 12, 4, C_RED);
    g->drawRoundRect(sx - 20, sy, 40, 12, 4, C_GOLD);
    g->fillCircle(sx, sy - 4, 6, C_SKIN);
    g->fillTriangle(sx - 6, sy - 8, sx + 6, sy - 8, sx + 2, sy - 16, C_RED);
    g->fillCircle(sx + 2, sy - 16, 2, C_WHITE);

    hw.drawCenteredText("Neigen zum Fangen!", 304, 1, C_NAVY);
    return goHome;
  }

private:
  void spawnItem(float speedMul) {
    for (int i = 0; i < MAX_ITEMS; i++) {
      if (!items[i].active) {
        items[i].active = true;
        items[i].x = random(16, LCD_W - 16);
        items[i].y = 40.0f;
        items[i].vy = (2.1f + random(0, 15) / 10.0f) * speedMul;
        int r = random(0, 100);
        if (r < 48)      items[i].kind = GIFT_RED;
        else if (r < 64) items[i].kind = GIFT_GOLD;
        else if (r < 85) items[i].kind = COAL;
        else             items[i].kind = FRUITCAKE;
        return;
      }
    }
  }

  void drawGameOver(BoardHW &hw, Arduino_GFX *g) {
    g->fillRoundRect(10, 70, LCD_W - 20, 128, 10, C_NAVY);
    g->drawRoundRect(10, 70, LCD_W - 20, 128, 10, C_GOLD);
    hw.drawCenteredText("KOHLE-ÜBERLAST!", 86, 1, C_RED);
    hw.drawCenteredText("VORBEI!", 104, 2, C_WHITE);

    char buf[24];
    snprintf(buf, sizeof(buf), "Punkte: %d", score);
    hw.drawCenteredText(buf, 138, 1, C_GOLD);
    snprintf(buf, sizeof(buf), "Rekord: %d", highScore);
    hw.drawCenteredText(buf, 156, 1, C_ICE);

    g->fillRoundRect(22, 222, 128, 36, 8, C_GREEN_DARK);
    g->drawRoundRect(22, 222, 128, 36, 8, C_GOLD);
    hw.drawCenteredText("NOCHMAL SPIELEN", 236, 1, C_WHITE);
  }
};
