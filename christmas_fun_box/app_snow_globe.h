#pragma once

#include "board_hw.h"

// ─── App 1: Interactive Shakeable Snow Globe (Grumpy Santa / Snowman) ───────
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
  bool santaMode = true;       // toggle Santa <-> Snowman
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

  // Returns true to return to Launcher
  bool update(BoardHW &hw, const InputState &in) {
    Arduino_GFX *g = hw.gfx;
    uint32_t now = in.now;

    // Handle shake -> swirl snow + make Santa/Snowman grumpy!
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

    // Handle taps
    if (in.wasTap && in.ty > 26) {
      if (in.ty > 258 && in.tx < 86) {
        santaMode = !santaMode;
        hatPopUntilMs = now + 500;
      } else if (in.ty > 258 && in.tx >= 86) {
        lightsOn = !lightsOn;
      } else {
        // Poked the character!
        hatPopUntilMs = now + 700;
        dizzyUntilMs  = now + 1800;
        quoteIdx = random(0, 5);
      }
    }

    // Physics update inside globe circle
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
        // Wrap or settle softly inside globe
        if (f.y > CY + 36) {
          // Respawn near top of globe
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

    // ─── Draw ────────────────────────────────────────────────────────────────
    g->fillScreen(C_NIGHT_DEEP);
    bool goHome = hw.drawHeaderBar("SNOW GLOBE", C_NAVY, in);

    // Globe background & circular clipped snowy floor
    g->fillCircle(CX, CY, R, C_NIGHT);
    for (int16_t dy = 42; dy <= R - 1; dy++) {
      int16_t hwSpan = (int16_t)sqrtf((float)(R * R - dy * dy));
      g->drawFastHLine(CX - hwSpan, CY + dy, hwSpan * 2, C_SNOW);
    }

    // Mini twinkling tree behind character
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

    // Draw snowflakes
    for (int i = 0; i < N_FLAKES; i++) {
      g->fillCircle((int16_t)flakes[i].x, (int16_t)flakes[i].y, flakes[i].r, C_SNOW);
    }

    // Outer mask cleanup + glossy glass rim + wooden base
    g->drawCircle(CX, CY, R, C_ICE);
    g->drawCircle(CX, CY, R + 1, C_WHITE);
    // Glass highlight arc
    g->drawLine(CX - 52, CY - 36, CX - 42, CY - 48, C_WHITE);
    g->drawLine(CX - 51, CY - 35, CX - 41, CY - 47, C_ICE);

    // Wooden pedestal
    g->fillRoundRect(34, 212, 104, 24, 6, C_BROWN);
    g->drawRoundRect(34, 212, 104, 24, 6, C_GOLD);
    hw.drawCenteredText("XMAS 2026", 220, 1, C_GOLD);

    // Speech bubble when shaken/poked
    if (dizzy) {
      static const char *santaQuotes[] = {
        "HEY! Watch the beard!",
        "Whoa! Stop shaking!",
        "My cookies!!",
        "You're on the list!",
        "I'm getting dizzy!"
      };
      static const char *snowQuotes[] = {
        "My carrot nose!!",
        "Brrr! Chill out!",
        "Hey! No poking!",
        "I'm melting... NOT!",
        "Whoa, blizzard!!"
      };
      const char *q = santaMode ? santaQuotes[quoteIdx] : snowQuotes[quoteIdx];
      g->fillRoundRect(8, 32, LCD_W - 16, 24, 6, C_WHITE);
      g->drawRoundRect(8, 32, LCD_W - 16, 24, 6, C_RED);
      hw.drawCenteredText(q, 40, 1, C_BLACK);
    } else {
      hw.drawCenteredText("Shake or poke me!", 40, 1, C_ICE);
    }

    // Bottom buttons
    g->fillRoundRect(8, 260, 74, 28, 6, C_RED_DARK);
    g->drawRoundRect(8, 260, 74, 28, 6, C_GOLD);
    g->setTextSize(1); g->setTextColor(C_WHITE);
    g->setCursor(16, 270);
    g->print(santaMode ? "Snowman" : "Santa");

    g->fillRoundRect(90, 260, 74, 28, 6, lightsOn ? C_GREEN_DARK : C_GRAY_DARK);
    g->drawRoundRect(90, 260, 74, 28, 6, C_GOLD);
    g->setCursor(100, 270);
    g->print(lightsOn ? "Lights:ON" : "Lights:OF");

    hw.drawCenteredText("Swipe < > or tap <", 300, 1, C_GRAY);
    return goHome;
  }

private:
  void drawSanta(Arduino_GFX *g, int16_t x, int16_t y, bool dizzy, int16_t hatLift, uint32_t now) {
    // Coat body
    g->fillRoundRect(x - 18, y + 6, 36, 28, 8, C_RED);
    g->fillRect(x - 18, y + 18, 36, 5, C_BLACK);
    g->fillRect(x - 4,  y + 17, 8, 7, C_GOLD);
    // Head
    g->fillCircle(x, y - 6, 15, C_SKIN);
    // Fluffy beard
    g->fillCircle(x, y + 4, 14, C_WHITE);
    g->fillCircle(x - 7, y + 2, 8, C_WHITE);
    g->fillCircle(x + 7, y + 2, 8, C_WHITE);
    // Rosy nose
    g->fillCircle(x, y - 4, 3, C_RED);
    // Eyes
    if (dizzy) {
      // Spiral / grumpy X eyes
      bool flip = ((now / 120) % 2) == 0;
      g->drawLine(x - 8, y - 11, x - 3, y - 7, C_BLACK);
      g->drawLine(x - 3, y - 11, x - 8, y - 7, C_BLACK);
      g->drawLine(x + 3, y - 11, x + 8, y - 7, C_BLACK);
      g->drawLine(x + 8, y - 11, x + 3, y - 7, C_BLACK);
      g->fillCircle(x, y + 3, flip ? 3 : 2, C_RED_DARK); // open grumpy mouth
    } else {
      g->fillCircle(x - 5, y - 9, 2, C_BLACK);
      g->fillCircle(x + 5, y - 9, 2, C_BLACK);
    }
    // Santa hat (pops up on tap!)
    int16_t hy = y - 16 + hatLift;
    g->fillTriangle(x - 15, hy, x + 15, hy, x + 4, hy - 22, C_RED);
    g->fillRoundRect(x - 16, hy - 3, 32, 6, 3, C_WHITE);
    g->fillCircle(x + 6, hy - 22, 4, C_WHITE);
  }

  void drawSnowman(Arduino_GFX *g, int16_t x, int16_t y, bool dizzy, int16_t hatLift, uint32_t now) {
    // Bottom & top snowballs
    g->fillCircle(x, y + 18, 17, C_SNOW);
    g->fillCircle(x, y - 5, 13, C_SNOW);
    // Scarf
    g->fillRect(x - 12, y + 4, 24, 5, C_RED);
    g->fillRect(x + 6, y + 8, 5, 11, C_RED);
    // Coal buttons
    g->fillCircle(x, y + 14, 2, C_BLACK);
    g->fillCircle(x, y + 21, 2, C_BLACK);
    // Carrot nose
    g->fillTriangle(x, y - 5, x, y - 1, x + (dizzy ? 14 : 11), y - 3, C_ORANGE);
    // Eyes
    if (dizzy) {
      int16_t wob = ((now / 100) % 2) ? 1 : -1;
      g->drawCircle(x - 5, y - 9 + wob, 3, C_BLACK);
      g->drawCircle(x + 5, y - 9 - wob, 3, C_BLACK);
    } else {
      g->fillCircle(x - 5, y - 9, 2, C_BLACK);
      g->fillCircle(x + 5, y - 9, 2, C_BLACK);
    }
    // Top hat
    int16_t hy = y - 16 + hatLift;
    g->fillRect(x - 14, hy - 2, 28, 4, C_BLACK);
    g->fillRect(x - 9, hy - 18, 18, 16, C_BLACK);
    g->fillRect(x - 9, hy - 6, 18, 3, C_RED);
  }
};
