#pragma once

#include "board_hw.h"

// ─── App 6: Flappy Santa (Touch Tap Mini-Game) ──────────────────────────────
// Tap anywhere below the header bar to fly Santa between snowy brick chimneys!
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
    bool goHome = hw.drawHeaderBar("FLAPPY SANTA", C_RED_DARK, in);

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
      santaVy += 0.34f; // gravity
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
        // Scoring
        if (!pipes[i].passed && pipes[i].x + PIPE_W < santaX) {
          pipes[i].passed = true;
          score++;
          if (score > highScore) highScore = score;
        }
        // Collision with chimney
        if (santaX + 9 > pipes[i].x && santaX - 9 < pipes[i].x + PIPE_W) {
          int16_t topEdge = pipes[i].gapY - GAP_H / 2;
          int16_t botEdge = pipes[i].gapY + GAP_H / 2;
          if (santaY - 9 < topEdge || santaY + 9 > botEdge) {
            triggerGameOver(now);
          }
        }
      }

      // Floor / ceiling check
      if (santaY < 34 || santaY > 286) {
        triggerGameOver(now);
      }
    } else if (gameOver) {
      if (flapTap && (now - gameOverMs > 450)) {
        resetGame();
      }
    }

    // ─── Draw Scene ──────────────────────────────────────────────────────────
    // Parallax stars & drifting snow
    for (int s = 0; s < 16; s++) {
      int16_t sx = (LCD_W - ((int)(now / 28 + s * 29) % LCD_W));
      int16_t sy = 36 + (s * 43) % 245;
      g->drawPixel(sx, sy, (s % 3 == 0) ? C_GOLD : C_SNOW);
    }

    // Draw snowy brick chimneys
    for (int i = 0; i < N_PIPES; i++) {
      int16_t px = (int16_t)pipes[i].x;
      int16_t topH = (pipes[i].gapY - GAP_H / 2) - 25;
      int16_t botY = pipes[i].gapY + GAP_H / 2;
      int16_t botH = 294 - botY;

      // Top chimney
      if (topH > 0) {
        g->fillRect(px, 25, PIPE_W, topH, C_RED_DARK);
        g->drawRect(px, 25, PIPE_W, topH, C_BROWN);
        g->fillRect(px - 3, 25 + topH - 10, PIPE_W + 6, 10, C_RED);
        g->fillRect(px - 3, 25 + topH - 3,  PIPE_W + 6, 4,  C_SNOW);
      }
      // Bottom chimney
      if (botH > 0) {
        g->fillRect(px, botY, PIPE_W, botH, C_RED_DARK);
        g->drawRect(px, botY, PIPE_W, botH, C_BROWN);
        g->fillRect(px - 3, botY, PIPE_W + 6, 10, C_RED);
        g->fillRect(px - 3, botY, PIPE_W + 6, 4,  C_SNOW);
      }
    }

    // Snowy rooftops at bottom
    g->fillRect(0, 294, LCD_W, 26, C_SNOW);

    // Draw Flying Santa!
    int16_t sx = 46;
    int16_t sy = (int16_t)santaY;
    // Jetpack flame when flapping!
    if (santaVy < 0 && started && !gameOver) {
      g->fillTriangle(sx - 12, sy + 2, sx - 24, sy + 5, sx - 12, sy + 9, C_ORANGE);
      g->fillTriangle(sx - 12, sy + 4, sx - 19, sy + 5, sx - 12, sy + 7, C_YELLOW);
    }
    // Santa body + beard + hat
    g->fillCircle(sx, sy, 11, C_RED);
    g->fillCircle(sx + 3, sy - 2, 7, C_SKIN);
    g->fillCircle(sx + 5, sy + 3, 6, C_WHITE); // beard
    g->fillCircle(sx + 6, sy - 4, 2, C_BLACK); // eye
    g->fillTriangle(sx - 8, sy - 8, sx + 8, sy - 8, sx - 10, sy - 17, C_RED);
    g->fillCircle(sx - 10, sy - 17, 3, C_WHITE);

    // Score banner
    char scoreBuf[16];
    snprintf(scoreBuf, sizeof(scoreBuf), "%d", score);
    hw.drawCenteredText(scoreBuf, 34, 3, C_GOLD);

    if (!started && !gameOver) {
      g->fillRoundRect(22, 198, 128, 38, 8, C_NAVY);
      g->drawRoundRect(22, 198, 128, 38, 8, C_GOLD);
      hw.drawCenteredText("TAP TO FLY!", 212, 1, C_WHITE);
    } else if (gameOver) {
      g->fillRoundRect(16, 104, LCD_W - 32, 110, 10, C_NAVY);
      g->drawRoundRect(16, 104, LCD_W - 32, 110, 10, C_RED);
      hw.drawCenteredText("CHIMNEY CRASH!", 118, 1, C_ORANGE);
      char b1[24], b2[24];
      snprintf(b1, sizeof(b1), "Score: %d", score);
      snprintf(b2, sizeof(b2), "Best:  %d", highScore);
      hw.drawCenteredText(b1, 140, 2, C_WHITE);
      hw.drawCenteredText(b2, 168, 1, C_GOLD);
      hw.drawCenteredText("Tap to retry", 190, 1, C_CYAN);
    }

    g->setTextSize(1); g->setTextColor(C_NAVY);
    g->setCursor(28, 304);
    g->print("Tap anywhere to flap");

    return goHome;
  }

private:
  void triggerGameOver(uint32_t now) {
    gameOver = true;
    gameOverMs = now;
    if (score > highScore) highScore = score;
  }
};
