#pragma once

#include "board_hw.h"

// ─── App 6: Flug-Nikolaus (Touch-Tippspiel) ─────────────────────────────────
class AppFlappySanta {
public:
  struct Chimney {
    float x;
    int16_t gapY;
    bool passed;
  };
  static const int N_PIPES = 2;
  static const int PIPE_W  = 32;
  static const int GAP_H   = 82;

  Chimney pipes[N_PIPES];
  float santaY = 160.0f;
  float santaVy = 0.0f;
  bool started = false;
  bool gameOver = false;
  int score = 0;
  int highScore = 0;
  uint32_t gameOverMs = 0;

  void enter() {
    resetGame();
  }

  void resetGame() {
    santaY = 156.0f;
    santaVy = 0.0f;
    started = false;
    gameOver = false;
    score = 0;
    pipes[0] = { (float)(LCD_W + 40),  150, false };
    pipes[1] = { (float)(LCD_W + 145), 185, false };
  }

  bool update(BoardHW &hw, const InputState &in) {
    Arduino_GFX *g = hw.gfx;
    uint32_t now = in.now;

    g->fillScreen(C_NIGHT);
    bool goHome = hw.drawHeaderBar("FLUG-NIKOLAUS", C_RED_DARK, in);

    bool flapTap = in.justPressed && in.ty > 28;

    if (!started && !gameOver) {
      santaY = 156.0f + sinf(now * 0.008f) * 8.0f;
      if (flapTap) {
        started = true;
        santaVy = -5.4f;
      }
    } else if (started && !gameOver) {
      if (flapTap) {
        santaVy = -5.4f;
      }
      santaVy += 0.34f;
      santaVy = min(santaVy, 7.2f);
      santaY += santaVy;

      float speed = 2.15f + min(score * 0.06f, 1.3f);
      const float santaX = 46.0f;

      for (int i = 0; i < N_PIPES; i++) {
        pipes[i].x -= speed;
        if (pipes[i].x < -PIPE_W) {
          pipes[i].x = LCD_W + 42;
          pipes[i].gapY = random(98, 224);
          pipes[i].passed = false;
        }
        if (!pipes[i].passed && pipes[i].x + PIPE_W < santaX) {
          pipes[i].passed = true;
          score++;
          if (score > highScore) highScore = score;
        }
        if (santaX + 9 > pipes[i].x && santaX - 9 < pipes[i].x + PIPE_W) {
          int16_t topEdge = pipes[i].gapY - GAP_H / 2;
          int16_t botEdge = pipes[i].gapY + GAP_H / 2;
          if (santaY - 9 < topEdge || santaY + 9 > botEdge) {
            triggerGameOver(now);
          }
        }
      }

      if (santaY < 34 || santaY > 286) {
        triggerGameOver(now);
      }
    } else if (gameOver) {
      if (flapTap && (now - gameOverMs > 450)) {
        resetGame();
      }
    }

    for (int s = 0; s < 16; s++) {
      int16_t sx = (LCD_W - ((int)(now / 28 + s * 29) % LCD_W));
      int16_t sy = 36 + (s * 43) % 245;
      g->drawPixel(sx, sy, (s % 3 == 0) ? C_GOLD : C_SNOW);
    }

    for (int i = 0; i < N_PIPES; i++) {
      int16_t px = (int16_t)pipes[i].x;
      int16_t topH = (pipes[i].gapY - GAP_H / 2) - 25;
      int16_t botY = pipes[i].gapY + GAP_H / 2;
      int16_t botH = 294 - botY;

      if (topH > 0) {
        g->fillRect(px, 25, PIPE_W, topH, C_RED_DARK);
        g->drawRect(px, 25, PIPE_W, topH, C_BROWN);
        g->fillRect(px - 3, 25 + topH - 10, PIPE_W + 6, 10, C_RED);
        g->fillRect(px - 3, 25 + topH - 3,  PIPE_W + 6, 4,  C_SNOW);
      }
      if (botH > 0) {
        g->fillRect(px, botY, PIPE_W, botH, C_RED_DARK);
        g->drawRect(px, botY, PIPE_W, botH, C_BROWN);
        g->fillRect(px - 3, botY, PIPE_W + 6, 10, C_RED);
        g->fillRect(px - 3, botY, PIPE_W + 6, 4,  C_SNOW);
      }
    }

    g->fillRect(0, 294, LCD_W, 26, C_SNOW);

    int16_t sx = 46;
    int16_t sy = (int16_t)santaY;
    if (santaVy < 0 && started && !gameOver) {
      g->fillTriangle(sx - 12, sy + 2, sx - 24, sy + 5, sx - 12, sy + 9, C_ORANGE);
      g->fillTriangle(sx - 12, sy + 4, sx - 19, sy + 5, sx - 12, sy + 7, C_YELLOW);
    }
    g->fillCircle(sx, sy, 11, C_RED);
    g->fillCircle(sx + 3, sy - 2, 7, C_SKIN);
    g->fillCircle(sx + 5, sy + 3, 6, C_WHITE);
    g->fillCircle(sx + 6, sy - 4, 2, C_BLACK);
    g->fillTriangle(sx - 8, sy - 8, sx + 8, sy - 8, sx - 10, sy - 17, C_RED);
    g->fillCircle(sx - 10, sy - 17, 3, C_WHITE);

    char scoreBuf[16];
    snprintf(scoreBuf, sizeof(scoreBuf), "%d", score);
    hw.drawCenteredText(scoreBuf, 34, 3, C_GOLD);

    if (!started && !gameOver) {
      g->fillRoundRect(16, 198, 140, 38, 8, C_NAVY);
      g->drawRoundRect(16, 198, 140, 38, 8, C_GOLD);
      hw.drawCenteredText("TIPPEN ZUM FLIEGEN!", 212, 1, C_WHITE);
    } else if (gameOver) {
      g->fillRoundRect(14, 104, LCD_W - 28, 110, 10, C_NAVY);
      g->drawRoundRect(14, 104, LCD_W - 28, 110, 10, C_RED);
      hw.drawCenteredText("KAMIN-CRASH!", 118, 1, C_ORANGE);
      char b1[24], b2[24];
      snprintf(b1, sizeof(b1), "Punkte: %d", score);
      snprintf(b2, sizeof(b2), "Rekord: %d", highScore);
      hw.drawCenteredText(b1, 142, 1, C_WHITE);
      hw.drawCenteredText(b2, 160, 1, C_GOLD);
      hw.drawCenteredText("Tippen für Neustart", 188, 1, C_CYAN);
    }

    hw.drawCenteredText("Tippen zum Fliegen", 304, 1, C_NAVY);
    return goHome;
  }

private:
  void triggerGameOver(uint32_t now) {
    gameOver = true;
    gameOverMs = now;
    if (score > highScore) highScore = score;
  }
};
