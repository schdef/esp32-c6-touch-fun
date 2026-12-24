#pragma once

#include "board_hw.h"

// ─── App 2: "Artig oder Böse" Biometrie-Scanner (Tisch-Streich) ─────────────
// Geheimer Trick: beim Scannen leicht zur Seite neigen -> garantiert BÖSE oder ARTIG!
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
    bool goHome = hw.drawHeaderBar("ARTIG / BÖSE", C_RED_DARK, in);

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
        state = IDLE;
      } else {
        if (in.imuOk) {
          tiltSum += in.smoothAx;
          tiltSamples++;
        }
        uint32_t elapsed = now - scanStartMs;
        if (elapsed >= 2200) {
          float avgTilt = (tiltSamples > 0) ? (tiltSum / tiltSamples) : 0.0f;
          if (avgTilt > 0.25f) {
            isNice = false;
          } else if (avgTilt < -0.25f) {
            isNice = true;
          } else {
            isNice = (random(0, 100) < 42);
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

    if (state == IDLE || state == SCANNING) {
      hw.drawCenteredText("NIKOLAUS BIOMETRIE", 36, 1, C_ICE);
      hw.drawCenteredText(state == SCANNING ? "SEELE WIRD GEPRÜFT..." : "DAUMEN AUFLEGEN", 54, 1,
                          state == SCANNING ? C_GOLD : C_WHITE);

      uint16_t ringCol = (state == SCANNING) ? C_CYAN : C_GREEN;
      g->drawCircle(padX, padY, padR, ringCol);
      g->drawCircle(padX, padY, padR - 4, C_GRAY_DARK);
      for (int r = 10; r <= 42; r += 8) {
        g->drawCircle(padX, padY, r, state == SCANNING ? 0x0555 : 0x1A64);
      }
      g->drawRoundRect(padX - 18, padY - 26, 36, 52, 16, ringCol);

      if (state == SCANNING) {
        uint32_t elapsed = now - scanStartMs;
        float pct = min(1.0f, elapsed / 2200.0f);
        int16_t scanY = padY - padR + (int16_t)((sinf(elapsed * 0.012f) * 0.5f + 0.5f) * (padR * 2));
        g->drawFastHLine(padX - 42, scanY - 1, 84, C_RED);
        g->drawFastHLine(padX - 42, scanY,     84, C_WHITE);
        g->drawFastHLine(padX - 42, scanY + 1, 84, C_RED);

        g->drawRoundRect(16, 236, 140, 18, 5, C_WHITE);
        g->fillRoundRect(18, 238, (int16_t)(136 * pct), 14, 4, C_GOLD);

        static const char *steps[] = {
          "Prüfe Plätzchen-Diebstahl",
          "Lese Browser-Verlauf...",
          "Rufe den Nordpol an...",
          "Wiege Kohle-Vorrat ab..."
        };
        hw.drawCenteredText(steps[(elapsed / 550) % 4], 264, 1, C_CYAN);
      } else {
        hw.drawCenteredText("Finger gedrückt halten", 240, 1, C_GRAY);
        hw.drawCenteredText("bis der Scan fertig ist", 254, 1, C_GRAY);
      }
    } else {
      uint16_t bannerCol = isNice ? C_GREEN_DARK : C_RED_DARK;
      uint16_t accentCol = isNice ? C_GREEN : C_RED;

      bool blink = ((now / 260) % 2) == 0;
      g->drawRoundRect(6, 32, LCD_W - 12, 206, 10, blink ? C_GOLD : accentCol);
      g->fillRoundRect(10, 36, LCD_W - 20, 44, 8, bannerCol);

      hw.drawCenteredText(isNice ? "ZERTIFIZIERT" : "E R W I S C H T !", 42, 1, C_GOLD);
      hw.drawCenteredText(isNice ? "SEHR ARTIG!" : "SEHR BÖSE!", 56, 2, C_WHITE);

      char pctBuf[24];
      snprintf(pctBuf, sizeof(pctBuf), "%u%% %s", scorePct, isNice ? "ENGEL" : "ÄRGER");
      hw.drawCenteredText(pctBuf, 96, 2, isNice ? C_CYAN : C_ORANGE);

      if (isNice) {
        g->drawEllipse(86, 134, 18, 6, C_GOLD);
        g->fillRoundRect(68, 146, 36, 30, 4, C_GREEN);
        g->fillRect(83, 146, 6, 30, C_GOLD);
        g->fillRect(68, 158, 36, 6, C_GOLD);
      } else {
        g->fillCircle(80, 162, 16, C_GRAY_DARK);
        g->fillCircle(94, 160, 14, C_GRAY_DARK);
        g->fillCircle(86, 152, 12, 0x4208);
        g->fillCircle(82, 156, 3, C_ORANGE);
        g->drawLine(72, 152, 82, 156, C_RED);
        g->drawLine(100, 152, 90, 156, C_RED);
      }

      static const char *niceLine1[] = {
        "Extra-Geschenke frei!",
        "Verdächtig brav heute...",
        "Nikolaus ist stolz!",
        "Top-Wichtel Material!",
        "Doppelte Plätzchen!"
      };
      static const char *niceLine2[] = {
        "Rentier-VIP Zugang",
        "Prüfung läuft noch",
        "Null Kohle entdeckt",
        "Goldener Schlittenpass",
        "Reine Festtags-Magie"
      };
      static const char *naughtyLine1[] = {
        "Kohle-Express gestartet!",
        "Nikolaus sah ALLES!",
        "Nur Socken dieses Jahr!",
        "Die Wichtel lachen!",
        "Geschenke storniert!"
      };
      static const char *naughtyLine2[] = {
        "Ankunft: Heute 00:01",
        "Bestechung: Plätzchen!",
        "Und zwar graue Wolle!",
        "Maximale Kohle-Ladung",
        "Nächstes Jahr wieder"
      };

      hw.drawCenteredText(isNice ? niceLine1[verdictIdx] : naughtyLine1[verdictIdx], 192, 1, C_WHITE);
      hw.drawCenteredText(isNice ? niceLine2[verdictIdx] : naughtyLine2[verdictIdx], 208, 1, C_GOLD);

      g->fillRoundRect(20, 250, 132, 34, 8, C_NAVY);
      g->drawRoundRect(20, 250, 132, 34, 8, C_GOLD);
      hw.drawCenteredText("NOCHMAL SCANNEN", 263, 1, C_WHITE);
    }

    hw.drawCenteredText("Tippe < für Menü", 302, 1, C_GRAY);
    return goHome;
  }
};
