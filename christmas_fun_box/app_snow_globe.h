#pragma once

#include "board_hw.h"

// ─── App 1: Interaktive Schneekugel (Grummeliger Nikolaus / Schneemann) ─────
class AppSnowGlobe {
public:
  static const int N_FLAKES = 56;
  static const int CX = 86;
  static const int CY = 148;
  static const int R  = 74;

  struct Flake {
    float x, y, vx, vy;
    uint8_t r;
  };

  Flake flakes[N_FLAKES];
  bool santaMode = true;       // Nikolaus <-> Schneemann umschalten
  bool lightsOn  = true;
  float shakeEnergy = 0.0f;
  uint32_t dizzyUntilMs = 0;
  uint32_t hatPopUntilMs = 0;
  uint8_t quoteIdx = 0;

  void enter() {
    shakeEnergy = 0.0f;
    dizzyUntilMs = 0;
    hatPopUntilMs = 0;
    for (int i = 0; i < N_FLAKES; i++) {
      float a = (random(0, 360) * PI) / 180.0f;
      float d = random(4, R - 6);
      flakes[i].x  = CX + cosf(a) * d;
      flakes[i].y  = CY + sinf(a) * d;
      flakes[i].vx = 0;
      flakes[i].vy = 0.5f + random(0, 10) / 10.0f;
      flakes[i].r  = (i % 5 == 0) ? 2 : 1;
    }
  }

  bool update(BoardHW &hw, const InputState &in) {
    Arduino_GFX *g = hw.gfx;
    uint32_t now = in.now;

    if (in.shaken) {
      shakeEnergy = min(shakeEnergy + 1.6f, 4.0f);
      for (int i = 0; i < N_FLAKES; i++) {
        flakes[i].vx += random(-45, 46) / 10.0f;
        flakes[i].vy += random(-55, 25) / 10.0f;
      }
      if (shakeEnergy > 2.2f) {
        dizzyUntilMs = now + 2600;
        quoteIdx = random(0, 5);
      }
    }
    shakeEnergy *= 0.96f;

    if (in.wasTap && in.ty > 26) {
      if (in.ty > 258 && in.tx < 86) {
        santaMode = !santaMode;
        hatPopUntilMs = now + 500;
      } else if (in.ty > 258 && in.tx >= 86) {
        lightsOn = !lightsOn;
      } else {
        hatPopUntilMs = now + 700;
        dizzyUntilMs  = now + 1800;
        quoteIdx = random(0, 5);
      }
    }

    float gx = in.imuOk ? constrain(-in.smoothAx * 0.25f, -0.35f, 0.35f) : 0.0f;
    float gy = in.imuOk ? constrain(in.smoothAy * 0.22f + 0.14f, -0.25f, 0.35f) : 0.14f;
    if (fabsf(gy) < 0.05f) gy = 0.08f;

    for (int i = 0; i < N_FLAKES; i++) {
      Flake &f = flakes[i];
      f.vx = f.vx * 0.96f + gx + (random(-12, 13) / 100.0f);
      f.vy = f.vy * 0.96f + gy;
      f.vx = constrain(f.vx, -5.0f, 5.0f);
      f.vy = constrain(f.vy, -5.0f, 4.5f);
      f.x += f.vx;
      f.y += f.vy;

      float dx = f.x - CX;
      float dy = f.y - CY;
      float dist = sqrtf(dx * dx + dy * dy);
      if (dist > R - 3) {
        if (f.y > CY + 36) {
          float a = (-PI * 0.85f) + (random(0, 70) / 100.0f) * PI;
          f.x = CX + cosf(a) * (R - 6);
          f.y = CY + sinf(a) * (R - 6);
          f.vy = 0.4f;
        } else {
          float nx = dx / dist;
          float ny = dy / dist;
          f.x = CX + nx * (R - 4);
          f.y = CY + ny * (R - 4);
          f.vx *= -0.5f;
          f.vy *= -0.5f;
        }
      }
    }

    // ─── Zeichnen ────────────────────────────────────────────────────────────
    g->fillScreen(C_NIGHT_DEEP);
    bool goHome = hw.drawHeaderBar("SCHNEEKUGEL", C_NAVY, in);

    g->fillCircle(CX, CY, R, C_NIGHT);
    for (int16_t dy = 42; dy <= R - 1; dy++) {
      int16_t hwSpan = (int16_t)sqrtf((float)(R * R - dy * dy));
      g->drawFastHLine(CX - hwSpan, CY + dy, hwSpan * 2, C_SNOW);
    }

    g->fillTriangle(46, 134, 30, 178, 62, 178, C_GREEN_DARK);
    g->fillTriangle(46, 152, 26, 194, 66, 194, C_GREEN);
    if (lightsOn) {
      bool blink = ((now / 320) % 2) == 0;
      g->fillCircle(46, 132, 3, C_GOLD);
      g->fillCircle(40, 160, 2, blink ? C_RED : C_CYAN);
      g->fillCircle(52, 168, 2, blink ? C_GOLD : C_MAGENTA);
      g->fillCircle(36, 182, 2, blink ? C_CYAN : C_RED);
      g->fillCircle(54, 186, 2, blink ? C_MAGENTA : C_GOLD);
    }

    bool dizzy = (now < dizzyUntilMs);
    int16_t hatLift = (now < hatPopUntilMs) ? -12 : 0;

    if (santaMode) {
      drawSanta(g, 98, 166, dizzy, hatLift, now);
    } else {
      drawSnowman(g, 98, 166, dizzy, hatLift, now);
    }

    for (int i = 0; i < N_FLAKES; i++) {
      g->fillCircle((int16_t)flakes[i].x, (int16_t)flakes[i].y, flakes[i].r, C_SNOW);
    }

    g->drawCircle(CX, CY, R, C_ICE);
    g->drawCircle(CX, CY, R + 1, C_WHITE);
    g->drawLine(CX - 52, CY - 36, CX - 42, CY - 48, C_WHITE);
    g->drawLine(CX - 51, CY - 35, CX - 41, CY - 47, C_ICE);

    g->fillRoundRect(34, 212, 104, 24, 6, C_BROWN);
    g->drawRoundRect(34, 212, 104, 24, 6, C_GOLD);
    hw.drawCenteredText("WEIHNACHT 26", 220, 1, C_GOLD);

    if (dizzy) {
      static const char *santaQuotes[] = {
        "EY! Pass auf den Bart!",
        "Halt! Nicht schütteln!",
        "Meine Plätzchen!!",
        "Du landest auf d. Liste!",
        "Mir wird schwindelig!"
      };
      static const char *snowQuotes[] = {
        "Meine Karottennase!!",
        "Brrr! Bleib locker!",
        "Hey! Nicht pieksen!",
        "Ich schmelze... NICHT!",
        "Whoa, Schneesturm!!"
      };
      const char *q = santaMode ? santaQuotes[quoteIdx] : snowQuotes[quoteIdx];
      g->fillRoundRect(6, 32, LCD_W - 12, 24, 6, C_WHITE);
      g->drawRoundRect(6, 32, LCD_W - 12, 24, 6, C_RED);
      hw.drawCenteredText(q, 40, 1, C_BLACK);
    } else {
      hw.drawCenteredText("Schütteln oder tippen!", 40, 1, C_ICE);
    }

    g->fillRoundRect(8, 260, 74, 28, 6, C_RED_DARK);
    g->drawRoundRect(8, 260, 74, 28, 6, C_GOLD);
    const char *btn1 = santaMode ? "Schneemann" : "Nikolaus";
    hw.drawText(btn1, 8 + (74 - (int16_t)strlen(btn1) * 6) / 2, 270, 1, C_WHITE);

    g->fillRoundRect(90, 260, 74, 28, 6, lightsOn ? C_GREEN_DARK : C_GRAY_DARK);
    g->drawRoundRect(90, 260, 74, 28, 6, C_GOLD);
    const char *btn2 = lightsOn ? "Licht:AN" : "Licht:AUS";
    hw.drawText(btn2, 90 + (74 - (int16_t)strlen(btn2) * 6) / 2, 270, 1, C_WHITE);

    hw.drawCenteredText("Wischen < > oder <", 300, 1, C_GRAY);
    return goHome;
  }

private:
  void drawSanta(Arduino_GFX *g, int16_t x, int16_t y, bool dizzy, int16_t hatLift, uint32_t now) {
    g->fillRoundRect(x - 18, y + 6, 36, 28, 8, C_RED);
    g->fillRect(x - 18, y + 18, 36, 5, C_BLACK);
    g->fillRect(x - 4,  y + 17, 8, 7, C_GOLD);
    g->fillCircle(x, y - 6, 15, C_SKIN);
    g->fillCircle(x, y + 4, 14, C_WHITE);
    g->fillCircle(x - 7, y + 2, 8, C_WHITE);
    g->fillCircle(x + 7, y + 2, 8, C_WHITE);
    g->fillCircle(x, y - 4, 3, C_RED);
    if (dizzy) {
      bool flip = ((now / 120) % 2) == 0;
      g->drawLine(x - 8, y - 11, x - 3, y - 7, C_BLACK);
      g->drawLine(x - 3, y - 11, x - 8, y - 7, C_BLACK);
      g->drawLine(x + 3, y - 11, x + 8, y - 7, C_BLACK);
      g->drawLine(x + 8, y - 11, x + 3, y - 7, C_BLACK);
      g->fillCircle(x, y + 3, flip ? 3 : 2, C_RED_DARK);
    } else {
      g->fillCircle(x - 5, y - 9, 2, C_BLACK);
      g->fillCircle(x + 5, y - 9, 2, C_BLACK);
    }
    int16_t hy = y - 16 + hatLift;
    g->fillTriangle(x - 15, hy, x + 15, hy, x + 4, hy - 22, C_RED);
    g->fillRoundRect(x - 16, hy - 3, 32, 6, 3, C_WHITE);
    g->fillCircle(x + 6, hy - 22, 4, C_WHITE);
  }

  void drawSnowman(Arduino_GFX *g, int16_t x, int16_t y, bool dizzy, int16_t hatLift, uint32_t now) {
    g->fillCircle(x, y + 18, 17, C_SNOW);
    g->fillCircle(x, y - 5, 13, C_SNOW);
    g->fillRect(x - 12, y + 4, 24, 5, C_RED);
    g->fillRect(x + 6, y + 8, 5, 11, C_RED);
    g->fillCircle(x, y + 14, 2, C_BLACK);
    g->fillCircle(x, y + 21, 2, C_BLACK);
    g->fillTriangle(x, y - 5, x, y - 1, x + (dizzy ? 14 : 11), y - 3, C_ORANGE);
    if (dizzy) {
      int16_t wob = ((now / 100) % 2) ? 1 : -1;
      g->drawCircle(x - 5, y - 9 + wob, 3, C_BLACK);
      g->drawCircle(x + 5, y - 9 - wob, 3, C_BLACK);
    } else {
      g->fillCircle(x - 5, y - 9, 2, C_BLACK);
      g->fillCircle(x + 5, y - 9, 2, C_BLACK);
    }
    int16_t hy = y - 16 + hatLift;
    g->fillRect(x - 14, hy - 2, 28, 4, C_BLACK);
    g->fillRect(x - 9, hy - 18, 18, 16, C_BLACK);
    g->fillRect(x - 9, hy - 6, 18, 3, C_RED);
  }
};
