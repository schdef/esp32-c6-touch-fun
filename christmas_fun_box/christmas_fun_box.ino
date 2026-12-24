/*
 * Christmas Fun Box — All-in-One Swipe Launcher (Option 6)
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (172x320, JD9853 + AXS5106L + QMI8658)
 *
 * Included Apps & Games:
 *   1. Snow Globe     — Shakeable snow physics + Grumpy Santa/Snowman
 *   2. Naughty/Nice   — Biometric thumb scanner prank + secret tilt cheat!
 *   3. Yule Fireplace — Flickering pixel-art fire, stockings, magic flames
 *   4. Desk Buddy     — Poke-able Santa / Elf / Rudolph (poke, shake, flip!)
 *   5. Sleigh Catcher — IMU tilt game: catch presents, dodge coal & fruitcake
 *   6. Flappy Santa   — Touch tap game: fly Santa between snowy chimneys
 *   7. Party Beamer   — On-demand Wi-Fi AP "XmasFunBox" to beam phone messages
 *
 * Navigation:
 *   - Tap any tile on the Home Launcher
 *   - Swipe left/right on non-game screens to cycle apps
 *   - Tap top-left "<" OR press onboard BOOT button (GPIO 9) to return Home
 */

#include "board_hw.h"
#include "app_snow_globe.h"
#include "app_naughty_nice.h"
#include "app_fireplace.h"
#include "app_desk_buddy.h"
#include "app_sleigh_catcher.h"
#include "app_flappy_santa.h"
#include "app_party_beamer.h"

enum AppId : uint8_t {
  APP_HOME = 0,
  APP_SNOW_GLOBE,
  APP_NAUGHTY_NICE,
  APP_FIREPLACE,
  APP_DESK_BUDDY,
  APP_SLEIGH_CATCHER,
  APP_FLAPPY_SANTA,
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
AppPartyBeamer   appPartyBeamer;

AppId currentApp = APP_HOME;

// Background snow for Home Launcher
struct HomeFlake { float x, y, vy; };
static const int N_HOME_SNOW = 24;
HomeFlake homeSnow[N_HOME_SNOW];

static void switchApp(AppId next) {
  if (next == currentApp) return;

  // Clean up Wi-Fi AP if leaving Party Beamer
  if (currentApp == APP_PARTY_BEAMER) {
    appPartyBeamer.leave();
  }

  currentApp = next;
  Serial.printf("[FUNBOX] Switched to app %u\n", (unsigned)currentApp);

  switch (currentApp) {
    case APP_SNOW_GLOBE:     appSnowGlobe.enter();     break;
    case APP_NAUGHTY_NICE:   appNaughtyNice.enter();   break;
    case APP_FIREPLACE:      appFireplace.enter();     break;
    case APP_DESK_BUDDY:     appDeskBuddy.enter();     break;
    case APP_SLEIGH_CATCHER: appSleighCatcher.enter(); break;
    case APP_FLAPPY_SANTA:   appFlappySanta.enter();   break;
    case APP_PARTY_BEAMER:   appPartyBeamer.enter();   break;
    default: break;
  }
}

static void drawLauncher() {
  Arduino_GFX *g = hw.gfx;
  uint32_t now = input.now;

  g->fillScreen(C_NIGHT_DEEP);

  // Subtle falling snow behind tiles
  for (int i = 0; i < N_HOME_SNOW; i++) {
    homeSnow[i].y += homeSnow[i].vy;
    if (homeSnow[i].y >= LCD_H) {
      homeSnow[i].y = 0;
      homeSnow[i].x = random(0, LCD_W);
    }
    g->drawPixel((int16_t)homeSnow[i].x, (int16_t)homeSnow[i].y, C_SNOW);
  }

  // Festive Banner
  g->fillRect(0, 0, LCD_W, 44, C_RED_DARK);
  g->drawFastHLine(0, 44, LCD_W, C_GOLD);
  hw.drawCenteredText("XMAS FUN BOX", 8, 2, C_GOLD);
  hw.drawCenteredText("Tap an app or swipe!", 28, 1, C_WHITE);

  // 7 App Tiles (2 columns x 3 rows + 1 wide bottom tile for Party Beamer)
  struct Tile {
    AppId id;
    const char *line1;
    const char *line2;
    uint16_t bg;
    int16_t x, y, w, h;
  };
  static const Tile tiles[] = {
    { APP_SNOW_GLOBE,     "SNOW",    "GLOBE",   0x1250,   6,  52,  77, 56 },
    { APP_NAUGHTY_NICE,   "NAUGHTY", "SCANNER", 0x7001,  89,  52,  77, 56 },
    { APP_FIREPLACE,      "YULE",    "FIRE",    0x5180,   6, 114,  77, 56 },
    { APP_DESK_BUDDY,     "DESK",    "BUDDY",   0x0B23,  89, 114,  77, 56 },
    { APP_SLEIGH_CATCHER, "SLEIGH",  "CATCH",   0x1949,   6, 176,  77, 56 },
    { APP_FLAPPY_SANTA,   "FLAPPY",  "SANTA",   0x6802,  89, 176,  77, 56 },
    { APP_PARTY_BEAMER,   "PARTY BEAMER", "WiFi Msg Display", 0x2088, 6, 238, 160, 48 },
  };

  for (size_t i = 0; i < sizeof(tiles) / sizeof(tiles[0]); i++) {
    const Tile &t = tiles[i];
    g->fillRoundRect(t.x, t.y, t.w, t.h, 8, t.bg);
    g->drawRoundRect(t.x, t.y, t.w, t.h, 8, C_GOLD);

    // Twinkling corner dot
    bool blink = ((now / 450 + i) % 2) == 0;
    g->fillCircle(t.x + t.w - 8, t.y + 8, 2, blink ? C_GOLD : C_WHITE);

    if (t.w > 100) {
      // Wide tile
      g->setTextSize(1); g->setTextColor(C_GOLD);
      g->setCursor(t.x + 14, t.y + 12);
      g->print(t.line1);
      g->setTextColor(C_ICE);
      g->setCursor(t.x + 14, t.y + 28);
      g->print(t.line2);
    } else {
      g->setTextSize(1); g->setTextColor(C_WHITE);
      int16_t w1 = strlen(t.line1) * 6;
      int16_t w2 = strlen(t.line2) * 6;
      g->setCursor(t.x + (t.w - w1) / 2, t.y + 16);
      g->print(t.line1);
      g->setTextColor(C_GOLD);
      g->setCursor(t.x + (t.w - w2) / 2, t.y + 32);
      g->print(t.line2);
    }

    if (input.wasTap &&
        input.tx >= t.x && input.tx <= t.x + t.w &&
        input.ty >= t.y && input.ty <= t.y + t.h) {
      switchApp(t.id);
      return;
    }
  }

  // Swipe left from home -> start Snow Globe
  if (input.swipeLeft) {
    switchApp(APP_SNOW_GLOBE);
    return;
  }

  // Footer status
  g->setTextSize(1); g->setTextColor(C_GRAY);
  g->setCursor(10, 298);
  g->printf("Touch:%s IMU:%s BOOT=Home",
            hw.touchOk ? "OK" : "NO", hw.imuOk ? "OK" : "NO");
}

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== Christmas Fun Box (Option 6) Booting ===");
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

  // Hardware BOOT button always returns to Home (or launches Snow Globe from Home)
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
    case APP_PARTY_BEAMER:   goHome = appPartyBeamer.update(hw, input);   break;
    default:                 switchApp(APP_HOME); break;
  }

  if (goHome) {
    switchApp(APP_HOME);
  }

  hw.flush();
  delay(22);
}
