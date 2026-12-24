/*
 * WeihnachtsBox (christmas_fun_box) — Alles-in-Einem App-Launcher
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (172x320, JD9853 + AXS5106L + QMI8658)
 *
 * Enthaltene Apps & Spiele (8 Stück im 4x2 Raster):
 *   1. Schneekugel     — Schüttelbare Schneephysik + grummeliger Nikolaus/Schneemann
 *   2. Artig / Böse    — Biometrie-Scanner Streich mit geheimem Neige-Trick!
 *   3. Kaminfeuer      — Animiertes Pixelfeuer, Socken & magische Flammen
 *   4. Tischfreund     — Nikolaus / Wichtel / Rudolph (pieksen, schütteln, drehen!)
 *   5. Schlitten       — Neigungsspiel: Geschenke fangen, Kohle ausweichen
 *   6. Flug-Nikolaus   — Tippspiel: zwischen verschneiten Kaminen fliegen
 *   7. VW Käfer Rallye — Roter VW Käfer mit Weihnachtsbaum auf dem Dach!
 *   8. Party Beamer    — Offenes WLAN "XmasFunBox" für Grüße vom Handy
 *
 * Steuerung:
 *   - Kachel antippen zum Starten
 *   - Links/rechts wischen (auf Nicht-Spiel-Seiten) zum Wechseln
 *   - Links oben "<" ODER BOOT-Taste (GPIO 9) -> zurück ins Menü
 */

#include "board_hw.h"
#include "app_snow_globe.h"
#include "app_naughty_nice.h"
#include "app_fireplace.h"
#include "app_desk_buddy.h"
#include "app_sleigh_catcher.h"
#include "app_flappy_santa.h"
#include "app_kaefer_rallye.h"
#include "app_party_beamer.h"

enum AppId : uint8_t {
  APP_HOME = 0,
  APP_SNOW_GLOBE,
  APP_NAUGHTY_NICE,
  APP_FIREPLACE,
  APP_DESK_BUDDY,
  APP_SLEIGH_CATCHER,
  APP_FLAPPY_SANTA,
  APP_KAEFER_RALLYE,
  APP_PARTY_BEAMER,
  APP_COUNT
};

BoardHW hw;
InputState input;

AppSnowGlobe     appSnowGlobe;
AppNaughtyNice   appNaughtyNice;
AppFireplace     appFireplace;
AppDeskBuddy     appDeskBuddy;
AppSleighCatcher appSleighCatcher;
AppFlappySanta   appFlappySanta;
AppKaeferRallye  appKaeferRallye;
AppPartyBeamer   appPartyBeamer;

AppId currentApp = APP_HOME;

struct HomeFlake { float x, y, vy; };
static const int N_HOME_SNOW = 24;
HomeFlake homeSnow[N_HOME_SNOW];

static void switchApp(AppId next) {
  if (next == currentApp) return;

  if (currentApp == APP_PARTY_BEAMER) {
    appPartyBeamer.leave();
  }

  currentApp = next;
  Serial.printf("[FUNBOX] Wechsel zu App %u\n", (unsigned)currentApp);

  switch (currentApp) {
    case APP_SNOW_GLOBE:     appSnowGlobe.enter();     break;
    case APP_NAUGHTY_NICE:   appNaughtyNice.enter();   break;
    case APP_FIREPLACE:      appFireplace.enter();     break;
    case APP_DESK_BUDDY:     appDeskBuddy.enter();     break;
    case APP_SLEIGH_CATCHER: appSleighCatcher.enter(); break;
    case APP_FLAPPY_SANTA:   appFlappySanta.enter();   break;
    case APP_KAEFER_RALLYE:  appKaeferRallye.enter();  break;
    case APP_PARTY_BEAMER:   appPartyBeamer.enter();   break;
    default: break;
  }
}

static void drawLauncher() {
  Arduino_GFX *g = hw.gfx;
  uint32_t now = input.now;

  g->fillScreen(C_NIGHT_DEEP);

  for (int i = 0; i < N_HOME_SNOW; i++) {
    homeSnow[i].y += homeSnow[i].vy;
    if (homeSnow[i].y >= LCD_H) {
      homeSnow[i].y = 0;
      homeSnow[i].x = random(0, LCD_W);
    }
    g->drawPixel((int16_t)homeSnow[i].x, (int16_t)homeSnow[i].y, C_SNOW);
  }

  // Festliches Banner
  g->fillRect(0, 0, LCD_W, 42, C_RED_DARK);
  g->drawFastHLine(0, 42, LCD_W, C_GOLD);
  hw.drawCenteredText("WEIHNACHTSBOX", 7, 2, C_GOLD);
  hw.drawCenteredText("App antippen / wischen!", 27, 1, C_WHITE);

  // 8 Apps im sauberen 4x2 Raster
  struct Tile {
    AppId id;
    const char *line1;
    const char *line2;
    uint16_t bg;
    int16_t x, y, w, h;
  };
  static const Tile tiles[] = {
    { APP_SNOW_GLOBE,     "SCHNEE",    "KUGEL",    0x1250,   6,  48, 77, 56 },
    { APP_NAUGHTY_NICE,   "ARTIG?",    "SCANNER",  0x7001,  89,  48, 77, 56 },
    { APP_FIREPLACE,      "KAMIN",     "FEUER",    0x5180,   6, 110, 77, 56 },
    { APP_DESK_BUDDY,     "TISCH",     "FREUND",   0x0B23,  89, 110, 77, 56 },
    { APP_SLEIGH_CATCHER, "SCHLITTEN", "FANGEN",   0x1949,   6, 172, 77, 56 },
    { APP_FLAPPY_SANTA,   "FLUG",      "NIKOLAUS", 0x6802,  89, 172, 77, 56 },
    { APP_KAEFER_RALLYE,  "VW KÄFER",  "RALLYE",   0xA002,   6, 234, 77, 56 },
    { APP_PARTY_BEAMER,   "PARTY",     "BEAMER",   0x2088,  89, 234, 77, 56 },
  };

  for (size_t i = 0; i < sizeof(tiles) / sizeof(tiles[0]); i++) {
    const Tile &t = tiles[i];
    g->fillRoundRect(t.x, t.y, t.w, t.h, 8, t.bg);
    g->drawRoundRect(t.x, t.y, t.w, t.h, 8, C_GOLD);

    bool blink = ((now / 450 + i) % 2) == 0;
    g->fillCircle(t.x + t.w - 8, t.y + 8, 2, blink ? C_GOLD : C_WHITE);

    char cp1[32], cp2[32];
    size_t l1 = BoardHW::utf8ToCp437(t.line1, cp1, sizeof(cp1));
    size_t l2 = BoardHW::utf8ToCp437(t.line2, cp2, sizeof(cp2));
    int16_t w1 = (int16_t)(l1 * 6);
    int16_t w2 = (int16_t)(l2 * 6);
    g->setTextSize(1);
    g->setTextColor(C_WHITE);
    g->setCursor(t.x + (t.w - w1) / 2, t.y + 16);
    g->print(cp1);
    g->setTextColor(C_GOLD);
    g->setCursor(t.x + (t.w - w2) / 2, t.y + 32);
    g->print(cp2);

    if (input.wasTap &&
        input.tx >= t.x && input.tx <= t.x + t.w &&
        input.ty >= t.y && input.ty <= t.y + t.h) {
      switchApp(t.id);
      return;
    }
  }

  if (input.swipeLeft) {
    switchApp(APP_SNOW_GLOBE);
    return;
  }

  char foot[36];
  snprintf(foot, sizeof(foot), "Touch:%s IMU:%s BOOT=Menü",
           hw.touchOk ? "OK" : "NO", hw.imuOk ? "OK" : "NO");
  hw.drawCenteredText(foot, 299, 1, C_GRAY);
}

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== WeihnachtsBox (christmas_fun_box) startet ===");
  randomSeed(esp_random());

  hw.begin();
  Serial.printf("[HW] Canvas=%d Touch=%d IMU=%d\n", hw.useCanvas, hw.touchOk, hw.imuOk);

  for (int i = 0; i < N_HOME_SNOW; i++) {
    homeSnow[i].x  = random(0, LCD_W);
    homeSnow[i].y  = random(0, LCD_H);
    homeSnow[i].vy = 0.7f + random(0, 12) / 10.0f;
  }
}

void loop() {
  hw.pollInput(input);

  if (input.bootPressed) {
    switchApp(currentApp == APP_HOME ? APP_SNOW_GLOBE : APP_HOME);
  }

  bool goHome = false;
  bool allowSwipeSwitch = (currentApp == APP_SNOW_GLOBE ||
                           currentApp == APP_FIREPLACE  ||
                           currentApp == APP_DESK_BUDDY ||
                           currentApp == APP_PARTY_BEAMER);

  if (allowSwipeSwitch) {
    if (input.swipeLeft) {
      uint8_t nxt = (uint8_t)currentApp + 1;
      switchApp(nxt >= APP_COUNT ? APP_HOME : (AppId)nxt);
    } else if (input.swipeRight) {
      uint8_t prv = (uint8_t)currentApp - 1;
      switchApp((AppId)prv);
    }
  }

  switch (currentApp) {
    case APP_HOME:           drawLauncher(); break;
    case APP_SNOW_GLOBE:     goHome = appSnowGlobe.update(hw, input);     break;
    case APP_NAUGHTY_NICE:   goHome = appNaughtyNice.update(hw, input);   break;
    case APP_FIREPLACE:      goHome = appFireplace.update(hw, input);     break;
    case APP_DESK_BUDDY:     goHome = appDeskBuddy.update(hw, input);     break;
    case APP_SLEIGH_CATCHER: goHome = appSleighCatcher.update(hw, input); break;
    case APP_FLAPPY_SANTA:   goHome = appFlappySanta.update(hw, input);   break;
    case APP_KAEFER_RALLYE:  goHome = appKaeferRallye.update(hw, input);  break;
    case APP_PARTY_BEAMER:   goHome = appPartyBeamer.update(hw, input);   break;
    default:                 switchApp(APP_HOME); break;
  }

  if (goHome) {
    switchApp(APP_HOME);
  }

  hw.flush();
  delay(22);
}
