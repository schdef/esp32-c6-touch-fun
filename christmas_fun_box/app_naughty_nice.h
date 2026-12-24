#pragma once

#include "board_hw.h"

// ─── App 2: "Naughty or Nice" Biometric Thumb Scanner (Table Prank) ─────────
// Secret cheat mode: tilt board slightly LEFT while scanning -> guaranteed NAUGHTY!
//                    tilt board slightly RIGHT while scanning -> guaranteed SAINT!
//                    hold level -> funny random verdict!
class AppNaughtyNice {
public:
  enum State : uint8_t { IDLE, SCANNING, RESULT };
  State state = IDLE;
  uint32_t scanStartMs = 0;
  uint32_t resultStartMs = 0;
  bool isNice = false;
  uint8_t scorePct = 0;
  uint8_t verdictIdx = 0;
  float tiltSum = 0.0f;
  int tiltSamples = 0;

  void enter() {
    state = IDLE;
    tiltSum = 0;
    tiltSamples = 0;
  }

  bool update(BoardHW &hw, const InputState &in) {
    Arduino_GFX *g = hw.gfx;
    uint32_t now = in.now;

    g->fillScreen(C_NIGHT_DEEP);
    bool goHome = hw.drawHeaderBar("NAUGHTY/NICE", C_RED_DARK, in);

    const int16_t padX = 86;
    const int16_t padY = 164;
    const int16_t padR = 52;
    bool onPad = in.touching && in.ty > 50 && in.ty < 265;

    if (state == IDLE) {
      if (onPad) {
        state = SCANNING;
        scanStartMs = now;
        tiltSum = 0.0f;
        tiltSamples = 0;
      }
    } else if (state == SCANNING) {
      if (!onPad) {
        // Lifted thumb too early!
        state = IDLE;
      } else {
        if (in.imuOk) {
          tiltSum += in.smoothAx;
          tiltSamples++;
        }
        uint32_t elapsed = now - scanStartMs;
        if (elapsed >= 2200) {
          // Compute verdict with secret tilt prank!
          float avgTilt = (tiltSamples > 0) ? (tiltSum / tiltSamples) : 0.0f;
          if (avgTilt > 0.25f) {
            isNice = false; // Secret tilt left/one side -> NAUGHTY
          } else if (avgTilt < -0.25f) {
            isNice = true;  // Secret tilt other side -> SAINT
          } else {
            isNice = (random(0, 100) < 42); // slightly biased toward funny naughty!
          }
          scorePct   = isNice ? random(88, 100) : random(76, 100);
          verdictIdx = random(0, 5);
          state = RESULT;
          resultStartMs = now;
        }
      }
    } else if (state == RESULT) {
      if ((in.wasTap && in.ty > 245) || in.shaken) {
        state = IDLE;
      }
    }

    // ─── Draw ────────────────────────────────────────────────────────────────
    if (state == IDLE || state == SCANNING) {
      hw.drawCenteredText("SANTA BIOMETRICS", 36, 1, C_ICE);
      hw.drawCenteredText(state == SCANNING ? "ANALYZING SOUL..." : "HOLD THUMB HERE", 54, 1,
                          state == SCANNING ? C_GOLD : C_WHITE);

      // Fingerprint pad rings
      uint16_t ringCol = (state == SCANNING) ? C_CYAN : C_GREEN;
      g->drawCircle(padX, padY, padR, ringCol);
      g->drawCircle(padX, padY, padR - 4, C_GRAY_DARK);
      for (int r = 10; r <= 42; r += 8) {
        g->drawCircle(padX, padY, r, state == SCANNING ? 0x0555 : 0x1A64);
      }
      // Thumb silhouette lines
      g->drawRoundRect(padX - 18, padY - 26, 36, 52, 16, ringCol);

      if (state == SCANNING) {
        uint32_t elapsed = now - scanStartMs;
        float pct = min(1.0f, elapsed / 2200.0f);
        // Sweeping laser bar
        int16_t scanY = padY - padR + (int16_t)((sinf(elapsed * 0.012f) * 0.5f + 0.5f) * (padR * 2));
        g->drawFastHLine(padX - 42, scanY - 1, 84, C_RED);
        g->drawFastHLine(padX - 42, scanY,     84, C_WHITE);
        g->drawFastHLine(padX - 42, scanY + 1, 84, C_RED);

        // Progress bar
        g->drawRoundRect(16, 236, 140, 18, 5, C_WHITE);
        g->fillRoundRect(18, 238, (int16_t)(136 * pct), 14, 4, C_GOLD);

        static const char *steps[] = {
          "Checking cookie theft...",
          "Reading browser history..",
          "Calling North Pole...",
          "Weighing coal supply..."
        };
        hw.drawCenteredText(steps[(elapsed / 550) % 4], 264, 1, C_CYAN);
      } else {
        hw.drawCenteredText("Keep finger pressed", 240, 1, C_GRAY);
        hw.drawCenteredText("until scan completes", 254, 1, C_GRAY);
      }
    } else {
      // RESULT screen!
      uint16_t bannerCol = isNice ? C_GREEN_DARK : C_RED_DARK;
      uint16_t accentCol = isNice ? C_GREEN : C_RED;

      // Flashing festive border
      bool blink = ((now / 260) % 2) == 0;
      g->drawRoundRect(6, 32, LCD_W - 12, 206, 10, blink ? C_GOLD : accentCol);
      g->fillRoundRect(10, 36, LCD_W - 20, 44, 8, bannerCol);

      hw.drawCenteredText(isNice ? "CERTIFIED" : "B U S T E D !", 42, 1, C_GOLD);
      hw.drawCenteredText(isNice ? "NICE LIST!" : "NAUGHTY!", 56, 2, C_WHITE);

      // Big score
      char pctBuf[24];
      snprintf(pctBuf, sizeof(pctBuf), "%u%% %s", scorePct, isNice ? "ANGEL" : "TROUBLE");
      hw.drawCenteredText(pctBuf, 96, 2, isNice ? C_CYAN : C_ORANGE);

      // Icon: halo gift vs lump of coal
      if (isNice) {
        // Golden halo + gift
        g->drawEllipse(86, 134, 18, 6, C_GOLD);
        g->fillRoundRect(68, 146, 36, 30, 4, C_GREEN);
        g->fillRect(83, 146, 6, 30, C_GOLD);
        g->fillRect(68, 158, 36, 6, C_GOLD);
      } else {
        // Smoking lump of coal!
        g->fillCircle(80, 162, 16, C_GRAY_DARK);
        g->fillCircle(94, 160, 14, C_GRAY_DARK);
        g->fillCircle(86, 152, 12, 0x4208);
        g->fillCircle(82, 156, 3, C_ORANGE); // ember
        // Angry eyebrows
        g->drawLine(72, 152, 82, 156, C_RED);
        g->drawLine(100, 152, 90, 156, C_RED);
      }

      static const char *niceLine1[] = {
        "Extra presents unlocked!",
        "Suspiciously Nice...",
        "Santa approves!",
        "Top Elf material!",
        "Double cookies tonight!"
      };
      static const char *niceLine2[] = {
        "Reindeer VIP access",
        "Audit still pending",
        "Zero coal detected",
        "Golden sleigh pass",
        "Pure holiday magic"
      };
      static const char *naughtyLine1[] = {
        "Coal Express dispatched!",
        "Santa saw EVERYTHING!",
        "Socks only this year!",
        "Elves are laughing!",
        "Refund on your gifts!"
      };
      static const char *naughtyLine2[] = {
        "ETA: Tonight 00:01",
        "Bribe with cookies ASAP",
        "Plain grey ones too",
        "Max coal capacity",
        "Try again next year"
      };

      hw.drawCenteredText(isNice ? niceLine1[verdictIdx] : naughtyLine1[verdictIdx], 192, 1, C_WHITE);
      hw.drawCenteredText(isNice ? niceLine2[verdictIdx] : naughtyLine2[verdictIdx], 208, 1, C_GOLD);

      // Scan Again button
      g->fillRoundRect(24, 250, 124, 34, 8, C_NAVY);
      g->drawRoundRect(24, 250, 124, 34, 8, C_GOLD);
      hw.drawCenteredText("SCAN AGAIN", 263, 1, C_WHITE);
    }

    hw.drawCenteredText("Tap < for Home", 302, 1, C_GRAY);
    return goHome;
  }
};
