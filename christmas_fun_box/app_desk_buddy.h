#pragma once

#include "board_hw.h"

// ─── App 4: Poke-able Christmas Desk Buddy ──────────────────────────────────
// 3 Characters: Sleepy Santa, Chaotic Elf, Rudolph the Blinking Reindeer
// Interactions:
//   - Tap face: poke / annoy / tickle with expressive eyes & speech reactions
//   - Shake board: startled / dizzy eyes
//   - Flip upside down (IMU): hangs from ceiling confused!
//   - Tap bottom button: switch character
class AppDeskBuddy {
public:
  enum CharType : uint8_t { SANTA = 0, ELF = 1, RUDOLPH = 2 };
  enum Mood : uint8_t { IDLE = 0, HAPPY, ANNOYED, STARTLED, SLEEPY, UPSIDE_DOWN };

  CharType character = SANTA;
  Mood mood = IDLE;
  uint32_t moodUntilMs = 0;
  uint32_t lastInteractionMs = 0;
  uint32_t nextBlinkMs = 0;
  uint8_t pokeCount = 0;
  uint8_t quoteIdx = 0;

  void enter() {
    mood = IDLE;
    lastInteractionMs = millis();
    nextBlinkMs = millis() + 2000;
    pokeCount = 0;
  }

  bool update(BoardHW &hw, const InputState &in) {
    Arduino_GFX *g = hw.gfx;
    uint32_t now = in.now;

    // 1. Handle physical interactions
    if (in.upsideDown) {
      mood = UPSIDE_DOWN;
      lastInteractionMs = now;
    } else {
      if (mood == UPSIDE_DOWN) {
        mood = STARTLED;
        moodUntilMs = now + 1200;
      }

      if (in.shaken) {
        mood = STARTLED;
        moodUntilMs = now + 2200;
        lastInteractionMs = now;
        quoteIdx = random(0, 4);
      } else if (in.wasTap && in.ty > 26) {
        lastInteractionMs = now;
        if (in.ty > 258) {
          character = (CharType)((character + 1) % 3);
          mood = HAPPY;
          moodUntilMs = now + 1200;
          pokeCount = 0;
        } else {
          pokeCount++;
          if (pokeCount >= 3) {
            mood = ANNOYED;
            moodUntilMs = now + 2000;
            pokeCount = 0;
          } else {
            mood = HAPPY;
            moodUntilMs = now + 1500;
          }
          quoteIdx = random(0, 4);
        }
      }

      if (mood != IDLE && mood != SLEEPY && now > moodUntilMs) {
        mood = IDLE;
      }
      if (mood == IDLE && (now - lastInteractionMs > 12000)) {
        mood = SLEEPY;
      }
    }

    // ─── Draw ────────────────────────────────────────────────────────────────
    uint16_t bg = (character == SANTA) ? 0x3001 : (character == ELF ? 0x01C1 : 0x18A4);
    g->fillScreen(bg);
    bool goHome = hw.drawHeaderBar("DESK BUDDY", C_GREEN_DARK, in);

    // Speech bubble at top
    drawSpeech(hw, g);

    // Subtle floating motion
    int16_t cx = 86;
    int16_t cy = 166 + (int16_t)(sinf(now * 0.004f) * 3.0f);
    if (mood == STARTLED) {
      cx += random(-3, 4);
      cy += random(-2, 3);
    }

    // Eye gaze follows IMU tilt!
    int16_t gazeX = in.imuOk ? (int16_t)constrain(-in.smoothAx * 6.0f, -5, 5) : 0;
    int16_t gazeY = in.imuOk ? (int16_t)constrain(in.smoothAy * 4.0f - 2.0f, -4, 4) : 0;
    bool blinking = (now > nextBlinkMs && now < nextBlinkMs + 140);
    if (now >= nextBlinkMs + 140) {
      nextBlinkMs = now + 2200 + random(0, 2600);
    }

    if (character == SANTA) {
      drawSantaFace(g, cx, cy, gazeX, gazeY, blinking, now);
    } else if (character == ELF) {
      drawElfFace(g, cx, cy, gazeX, gazeY, blinking, now);
    } else {
      drawRudolphFace(g, cx, cy, gazeX, gazeY, blinking, now);
    }

    // Character switcher button
    static const char *charNames[] = { "Buddy: Santa", "Buddy: Elf", "Buddy: Rudolph" };
    g->fillRoundRect(16, 260, 140, 28, 7, C_NAVY);
    g->drawRoundRect(16, 260, 140, 28, 7, C_GOLD);
    hw.drawCenteredText(charNames[character], 270, 1, C_WHITE);
    hw.drawCenteredText("Poke / Shake / Flip!", 298, 1, C_ICE);

    return goHome;
  }

private:
  void drawSpeech(BoardHW &hw, Arduino_GFX *g) {
    const char *msg = "Poke me or shake!";
    if (mood == UPSIDE_DOWN) {
      msg = "WHOA! I'm upside down!";
    } else if (mood == STARTLED) {
      static const char *q[] = { "EEK!! EARTHQUAKE!", "WHOA! Easy there!", "MY HAT!!", "AHH! Too fast!" };
      msg = q[quoteIdx];
    } else if (mood == ANNOYED) {
      static const char *q[] = { "HEY! Stop poking me!", "That's coal for you!", "Personal space!!", "Grumpy mode ON!" };
      msg = q[quoteIdx];
    } else if (mood == HAPPY) {
      static const char *q[] = { "Ho ho! That tickles!", "Merry Christmas!", "Got any cookies?", "Boop! Hehehe!" };
      msg = q[quoteIdx];
    } else if (mood == SLEEPY) {
      msg = "Zzz... waiting for XMAS";
    }

    g->fillRoundRect(8, 32, LCD_W - 16, 26, 7, C_WHITE);
    g->drawRoundRect(8, 32, LCD_W - 16, 26, 7, C_GOLD);
    hw.drawCenteredText(msg, 41, 1, C_BLACK);
  }

  void drawEyes(Arduino_GFX *g, int16_t cx, int16_t ey, int16_t sep, int16_t gx, int16_t gy, bool blinking, uint32_t now) {
    int16_t lx = cx - sep;
    int16_t rx = cx + sep;

    if (mood == SLEEPY) {
      // Closed sleepy arcs + Zzz
      g->drawLine(lx - 8, ey, lx + 8, ey, C_BLACK);
      g->drawLine(lx - 7, ey + 1, lx + 7, ey + 1, C_BLACK);
      g->drawLine(rx - 8, ey, rx + 8, ey, C_BLACK);
      g->drawLine(rx - 7, ey + 1, rx + 7, ey + 1, C_BLACK);
      g->setTextSize(1); g->setTextColor(C_ICE);
      int16_t zOff = (now / 350) % 6;
      g->setCursor(cx + 34, ey - 24 - zOff);
      g->print("Zzz");
      return;
    }

    if (blinking && mood == IDLE) {
      g->fillRect(lx - 8, ey - 1, 16, 3, C_BLACK);
      g->fillRect(rx - 8, ey - 1, 16, 3, C_BLACK);
      return;
    }

    if (mood == HAPPY) {
      // Happy ^ ^ eyes
      g->drawLine(lx - 8, ey + 4, lx, ey - 5, C_BLACK);
      g->drawLine(lx, ey - 5, lx + 8, ey + 4, C_BLACK);
      g->drawLine(rx - 8, ey + 4, rx, ey - 5, C_BLACK);
      g->drawLine(rx, ey - 5, rx + 8, ey + 4, C_BLACK);
      return;
    }

    // White sclera
    int16_t r = (mood == STARTLED || mood == UPSIDE_DOWN) ? 13 : 11;
    g->fillCircle(lx, ey, r, C_WHITE);
    g->fillCircle(rx, ey, r, C_WHITE);
    g->drawCircle(lx, ey, r, C_BLACK);
    g->drawCircle(rx, ey, r, C_BLACK);

    if (mood == STARTLED) {
      // Tiny shocked pupils
      g->fillCircle(lx, ey, 3, C_BLACK);
      g->fillCircle(rx, ey, 3, C_BLACK);
    } else if (mood == UPSIDE_DOWN) {
      // Dizzy X / shifted pupils looking "up" (down on screen)
      g->fillCircle(lx, ey - 5, 4, C_BLACK);
      g->fillCircle(rx, ey + 5, 4, C_BLACK);
    } else {
      g->fillCircle(lx + gx, ey + gy, 5, C_BLACK);
      g->fillCircle(rx + gx, ey + gy, 5, C_BLACK);
      g->fillCircle(lx + gx - 2, ey + gy - 2, 2, C_WHITE);
      g->fillCircle(rx + gx - 2, ey + gy - 2, 2, C_WHITE);
    }

    if (mood == ANNOYED) {
      // Angry furrowed eyebrows
      g->fillTriangle(lx - 13, ey - 14, lx + 12, ey - 5, lx + 12, ey - 14, C_BROWN_DARK);
      g->fillTriangle(rx + 13, ey - 14, rx - 12, ey - 5, rx - 12, ey - 14, C_BROWN_DARK);
    }
  }

  void drawSantaFace(Arduino_GFX *g, int16_t cx, int16_t cy, int16_t gx, int16_t gy, bool blink, uint32_t now) {
    // Big face
    g->fillCircle(cx, cy, 48, C_SKIN);
    // Rosy cheeks
    g->fillCircle(cx - 28, cy + 8, 8, 0xFB32);
    g->fillCircle(cx + 28, cy + 8, 8, 0xFB32);
    // Fluffy beard
    g->fillCircle(cx, cy + 32, 34, C_WHITE);
    g->fillCircle(cx - 26, cy + 24, 20, C_WHITE);
    g->fillCircle(cx + 26, cy + 24, 20, C_WHITE);
    // Santa Hat
    g->fillTriangle(cx - 48, cy - 30, cx + 48, cy - 30, cx + 16, cy - 82, C_RED);
    g->fillRoundRect(cx - 52, cy - 38, 104, 16, 8, C_WHITE);
    g->fillCircle(cx + 20, cy - 82, 10, C_WHITE);

    drawEyes(g, cx, cy - 8, 20, gx, gy, blink, now);

    // Big red button nose
    g->fillCircle(cx, cy + 8, 8, C_RED);
    g->fillCircle(cx - 2, cy + 6, 2, C_WHITE);

    // Mouth in beard
    if (mood == STARTLED || mood == UPSIDE_DOWN) {
      g->fillCircle(cx, cy + 26, 8, C_RED_DARK);
    } else if (mood == ANNOYED) {
      g->drawFastHLine(cx - 10, cy + 26, 20, C_RED_DARK);
      g->drawFastHLine(cx - 10, cy + 27, 20, C_RED_DARK);
    } else {
      g->fillRoundRect(cx - 10, cy + 22, 20, 9, 4, C_RED_DARK);
    }
  }

  void drawElfFace(Arduino_GFX *g, int16_t cx, int16_t cy, int16_t gx, int16_t gy, bool blink, uint32_t now) {
    // Pointy Elf Ears!
    g->fillTriangle(cx - 42, cy - 8, cx - 72, cy - 20, cx - 44, cy + 12, C_SKIN);
    g->fillTriangle(cx + 42, cy - 8, cx + 72, cy - 20, cx + 44, cy + 12, C_SKIN);
    // Face
    g->fillCircle(cx, cy + 4, 44, C_SKIN);
    // Rosy cheeks
    g->fillCircle(cx - 24, cy + 12, 7, 0xFB32);
    g->fillCircle(cx + 24, cy + 12, 7, 0xFB32);
    // Green Elf Hat with gold bell
    g->fillTriangle(cx - 46, cy - 26, cx + 46, cy - 26, cx - 10, cy - 82, C_GREEN);
    g->fillRoundRect(cx - 48, cy - 32, 96, 12, 5, C_RED);
    g->fillCircle(cx - 10, cy - 82, 8, C_GOLD);

    drawEyes(g, cx, cy - 4, 18, gx, gy, blink, now);

    // Cheeky grin / shock
    if (mood == STARTLED || mood == UPSIDE_DOWN) {
      g->fillCircle(cx, cy + 24, 9, C_RED_DARK);
    } else if (mood == ANNOYED) {
      g->drawLine(cx - 14, cy + 26, cx + 14, cy + 22, C_BLACK);
    } else {
      // Big chaotic elf smile
      g->fillRoundRect(cx - 16, cy + 18, 32, 12, 6, C_RED_DARK);
      g->fillRect(cx - 12, cy + 18, 24, 4, C_WHITE);
    }
  }

  void drawRudolphFace(Arduino_GFX *g, int16_t cx, int16_t cy, int16_t gx, int16_t gy, bool blink, uint32_t now) {
    // Antlers
    g->fillRect(cx - 32, cy - 72, 7, 36, C_BROWN_DARK);
    g->fillRect(cx - 48, cy - 64, 20, 6, C_BROWN_DARK);
    g->fillRect(cx - 44, cy - 76, 6, 16, C_BROWN_DARK);

    g->fillRect(cx + 25, cy - 72, 7, 36, C_BROWN_DARK);
    g->fillRect(cx + 28, cy - 64, 20, 6, C_BROWN_DARK);
    g->fillRect(cx + 38, cy - 76, 6, 16, C_BROWN_DARK);

    // Reindeer ears
    g->fillEllipse(cx - 44, cy - 22, 16, 9, C_BROWN);
    g->fillEllipse(cx + 44, cy - 22, 16, 9, C_BROWN);

    // Head + tan snout
    g->fillCircle(cx, cy + 4, 46, C_BROWN);
    g->fillEllipse(cx, cy + 22, 26, 18, 0xCE0C);

    drawEyes(g, cx, cy - 10, 19, gx, gy, blink, now);

    // BLINKING GLOWING RED NOSE!
    bool glow = ((now / 300) % 2) == 0 || mood == HAPPY;
    if (glow) {
      g->fillCircle(cx, cy + 16, 17, C_RED_DARK);
    }
    g->fillCircle(cx, cy + 16, 12, glow ? C_RED : 0xB000);
    g->fillCircle(cx - 4, cy + 12, 3, C_WHITE);

    // Mouth
    if (mood == STARTLED || mood == UPSIDE_DOWN) {
      g->fillCircle(cx, cy + 34, 6, C_BLACK);
    } else if (mood == ANNOYED) {
      g->drawFastHLine(cx - 10, cy + 34, 20, C_BLACK);
    } else {
      g->drawLine(cx - 10, cy + 32, cx, cy + 36, C_BLACK);
      g->drawLine(cx, cy + 36, cx + 10, cy + 32, C_BLACK);
    }
  }
};
