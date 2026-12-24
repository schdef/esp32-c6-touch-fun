#pragma once

#include "board_hw.h"

// ─── App 7: VW Käfer Rallye (Ausweich-Rennspiel mit Weihnachtsbaum!) ────────
// Steuere einen roten Volkswagen Käfer mit festgebundenem Weihnachtsbaum auf
// dem Dach über eine verschneite Winterstraße und weiche Hindernissen aus.
// Steuerung: Board neigen (IMU) oder mit dem Finger links/rechts lenken!
class AppKaeferRallye {
public:
  static const int16_t ROAD_X  = 24;
  static const int16_t ROAD_W  = 124;
  static const int16_t CAR_Y   = 236;
  static const int16_t LANE_CX[3];

  enum ObsKind : uint8_t {
    OBS_SNOWMAN = 0,
    OBS_ICE     = 1,
    OBS_LOG     = 2,
    OBS_CONE    = 3,
    OBS_STAR    = 4   // Bonus-Stern (+50m)
  };

  struct Obstacle {
    bool active;
    uint8_t lane;
    float y;
    ObsKind kind;
  };

  static const int MAX_OBS = 6;
  Obstacle obs[MAX_OBS];

  float carX = 86.0f;
  float steerTilt = 0.0f;
  float roadScroll = 0.0f;
  float distanceM = 0.0f;
  int score = 0;
  int highScore = 0;
  int lives = 3;
  bool gameOver = false;
  uint32_t invulnUntilMs = 0;
  uint32_t flashRedUntilMs = 0;
  uint32_t flashGoldUntilMs = 0;
  uint32_t nextSpawnMs = 0;
  uint8_t lastSpawnLane = 1;

  void enter() {
    resetGame();
  }

  void resetGame() {
    carX = 86.0f;
    steerTilt = 0.0f;
    roadScroll = 0.0f;
    distanceM = 0.0f;
    score = 0;
    lives = 3;
    gameOver = false;
    invulnUntilMs = 0;
    flashRedUntilMs = 0;
    flashGoldUntilMs = 0;
    nextSpawnMs = millis() + 650;
    for (int i = 0; i < MAX_OBS; i++) obs[i].active = false;
  }

  bool update(BoardHW &hw, const InputState &in) {
    Arduino_GFX *g = hw.gfx;
    uint32_t now = in.now;

    bool goHome = false;

    if (!gameOver) {
      // 1. Steuerung per IMU-Neigung + Touch-Lenkung
      float prevX = carX;
      if (in.imuOk) {
        float tilt = -in.smoothAx;
        if (fabsf(tilt) > 0.05f) {
          carX += tilt * 11.5f;
        }
      }
      if (in.touching && in.ty > 28 && in.ty < 294) {
        carX += (in.tx - carX) * 0.28f;
      }
      carX = constrain(carX, 40.0f, 132.0f);
      steerTilt = steerTilt * 0.65f + (carX - prevX) * 0.35f;

      // 2. Straße & Geschwindigkeit
      float speed = 3.0f + min(score / 450.0f, 3.6f);
      roadScroll += speed;
      if (roadScroll >= 40.0f) roadScroll -= 40.0f;
      distanceM += speed * 0.18f;
      int distInt = (int)distanceM;
      if (distInt > score) score = distInt;

      // 3. Hindernisse spawnen (faires Mindest-Spacing, nie alle 3 Spuren blockiert)
      if (now >= nextSpawnMs) {
        spawnWave();
        uint32_t interval = (uint32_t)max(460, 1020 - score / 2);
        nextSpawnMs = now + interval;
      }

      // 4. Hindernisse bewegen & Kollision prüfen
      bool invuln = (now < invulnUntilMs);
      for (int i = 0; i < MAX_OBS; i++) {
        if (!obs[i].active) continue;
        obs[i].y += speed;

        float ox = (float)LANE_CX[obs[i].lane];
        float oy = obs[i].y;

        if (fabsf(ox - carX) < 22.0f && fabsf(oy - (CAR_Y + 2)) < 24.0f) {
          obs[i].active = false;
          if (obs[i].kind == OBS_STAR) {
            distanceM += 50.0f;
            score += 50;
            flashGoldUntilMs = now + 220;
          } else if (!invuln) {
            lives--;
            flashRedUntilMs = now + 320;
            invulnUntilMs = now + 1150;
            if (lives <= 0) {
              gameOver = true;
              if (score > highScore) highScore = score;
            }
          }
          continue;
        }

        if (obs[i].y > LCD_H + 24) {
          obs[i].active = false;
        }
      }
    } else {
      if (in.wasTap && in.ty > 175 && in.ty < 280) {
        resetGame();
      }
    }

    // ─── Szene zeichnen ──────────────────────────────────────────────────────
    drawRoad(g, roadScroll, now < flashRedUntilMs, now < flashGoldUntilMs);
    goHome = hw.drawHeaderBar("VW KÄFER RALLYE", C_RED_DARK, in);

    // HUD: Strecke & Herzen
    char distBuf[20];
    snprintf(distBuf, sizeof(distBuf), "%dm", score);
    g->fillRoundRect(4, 28, 62, 16, 4, C_NAVY);
    hw.drawText(distBuf, 9, 32, 1, C_GOLD);

    for (int h = 0; h < 3; h++) {
      uint16_t hc = (h < lives) ? C_RED : C_GRAY_DARK;
      int16_t hx = LCD_W - 13 - h * 14;
      g->fillCircle(hx - 2, 34, 3, hc);
      g->fillCircle(hx + 2, 34, 3, hc);
      g->fillTriangle(hx - 5, 35, hx + 5, 35, hx, 41, hc);
    }

    // Hindernisse & Sterne
    for (int i = 0; i < MAX_OBS; i++) {
      if (!obs[i].active) continue;
      drawObstacle(g, LANE_CX[obs[i].lane], (int16_t)obs[i].y, obs[i].kind, now);
    }

    // Roter VW Käfer mit Weihnachtsbaum auf dem Dach
    bool blinkHide = (now < invulnUntilMs) && (((now / 90) % 2) == 0);
    if (!blinkHide) {
      drawKaefer(g, (int16_t)carX, CAR_Y, steerTilt, now);
    }

    // Schneeleiste unten
    g->fillRect(0, 296, LCD_W, 24, C_SNOW);
    g->drawFastHLine(0, 296, LCD_W, C_ICE);
    hw.drawCenteredText("Neigen/Tippen: Lenken!", 304, 1, C_NAVY);

    if (gameOver) {
      drawGameOver(hw, g);
    }

    return goHome;
  }

  static void drawRoad(Arduino_GFX *g, float scroll, bool hitRed, bool hitGold) {
    // Verschneite Seitenstreifen
    g->fillRect(0, 25, ROAD_X, LCD_H - 25, C_SNOW);
    g->fillRect(ROAD_X + ROAD_W, 25, LCD_W - (ROAD_X + ROAD_W), LCD_H - 25, C_SNOW);

    // Asphalt-Fahrbahn
    uint16_t asphalt = hitRed ? 0x5000 : (hitGold ? 0x3260 : 0x2124);
    g->fillRect(ROAD_X, 25, ROAD_W, LCD_H - 25, asphalt);

    // Straßenränder (rot-weiße Leitpfosten)
    int16_t off = (int16_t)scroll;
    for (int16_t y = 20 + off - 40; y < 300; y += 40) {
      if (y < 25) continue;
      // Leitpfosten links & rechts
      g->fillRect(ROAD_X - 3, y, 3, 18, C_RED);
      g->fillRect(ROAD_X - 3, y + 18, 3, 22, C_WHITE);
      g->fillRect(ROAD_X + ROAD_W, y, 3, 18, C_RED);
      g->fillRect(ROAD_X + ROAD_W, y + 18, 3, 22, C_WHITE);

      // Kleine Tannen am Straßenrand
      drawSidePine(g, 11, y + 10);
      drawSidePine(g, 161, y + 26);

      // Gestrichelte weiße Fahrbahnmarkierungen (3 Spuren)
      g->fillRect(64,  y + 2, 3, 18, C_WHITE);
      g->fillRect(105, y + 2, 3, 18, C_WHITE);
    }
  }

  static void drawSidePine(Arduino_GFX *g, int16_t x, int16_t y) {
    if (y < 32 || y > 290) return;
    g->fillTriangle(x, y - 10, x - 8, y + 4, x + 8, y + 4, C_GREEN_DARK);
    g->fillTriangle(x, y - 6, x - 6, y + 6, x + 6, y + 6, C_GREEN);
    g->fillCircle(x, y - 9, 2, C_SNOW);
  }

  static void drawObstacle(Arduino_GFX *g, int16_t x, int16_t y, ObsKind kind, uint32_t now) {
    switch (kind) {
      case OBS_SNOWMAN:
        g->fillCircle(x, y + 6, 10, C_SNOW);
        g->fillCircle(x, y - 5, 7, C_SNOW);
        g->fillRect(x - 6, y + 1, 12, 3, C_RED);       // Schal
        g->fillRect(x - 5, y - 15, 10, 8, C_BLACK);    // Zylinder
        g->fillRect(x - 7, y - 8, 14, 2, C_BLACK);
        g->fillTriangle(x, y - 6, x, y - 3, x + 8, y - 4, C_ORANGE); // Karottennase
        g->fillCircle(x - 2, y - 7, 1, C_BLACK);
        g->fillCircle(x + 2, y - 7, 1, C_BLACK);
        break;
      case OBS_ICE:
        g->fillEllipse(x, y + 2, 13, 8, C_ICE);
        g->fillEllipse(x - 3, y, 8, 5, C_WHITE);
        g->drawLine(x - 8, y + 2, x + 8, y + 2, C_CYAN);
        break;
      case OBS_LOG:
        g->fillRoundRect(x - 16, y - 5, 32, 11, 4, C_BROWN);
        g->fillCircle(x - 15, y, 5, C_BROWN_DARK);
        g->fillCircle(x + 15, y, 5, 0xCE0C);
        g->fillRect(x - 10, y - 5, 12, 3, C_SNOW); // Schnee auf Stamm
        break;
      case OBS_CONE:
        g->fillRoundRect(x - 9, y + 6, 18, 4, 2, C_ORANGE);
        g->fillTriangle(x, y - 11, x - 7, y + 7, x + 7, y + 7, C_ORANGE);
        g->drawFastHLine(x - 4, y - 1, 8, C_WHITE);
        g->drawFastHLine(x - 5, y, 10, C_WHITE);
        break;
      case OBS_STAR: {
        bool pulse = ((now / 200) % 2) == 0;
        uint16_t sc = pulse ? C_GOLD : C_YELLOW;
        g->fillTriangle(x, y - 10, x - 8, y + 6, x + 8, y + 6, sc);
        g->fillTriangle(x, y + 10, x - 8, y - 5, x + 8, y - 5, sc);
        g->fillCircle(x, y, 3, C_WHITE);
        break;
      }
    }
  }

  // Ikonischer roter Volkswagen Käfer (Draufsicht) mit Weihnachtsbaum auf dem Dach!
  static void drawKaefer(Arduino_GFX *g, int16_t x, int16_t y, float tilt, uint32_t now) {
    // Subtile Scheinwerferkegel nach vorne
    g->fillTriangle(x - 10, y - 21, x - 20, y - 48, x - 2, y - 48, 0x39E0);
    g->fillTriangle(x + 10, y - 21, x + 2,  y - 48, x + 20, y - 48, 0x39E0);

    // Schatten unter dem Auto
    g->fillRoundRect(x - 16, y - 19, 32, 44, 12, 0x1082);

    // 4 schwarze Reifen (vorne & hinten)
    g->fillRoundRect(x - 17, y - 16, 6, 11, 2, C_BLACK);
    g->fillRoundRect(x + 11, y - 16, 6, 11, 2, C_BLACK);
    g->fillRoundRect(x - 17, y + 8,  6, 11, 2, C_BLACK);
    g->fillRoundRect(x + 11, y + 8,  6, 11, 2, C_BLACK);

    // Chrom-Stoßstangen vorne & hinten
    g->fillRoundRect(x - 12, y - 23, 24, 3, 1, C_WHITE);
    g->fillRoundRect(x - 12, y + 23, 24, 3, 1, C_WHITE);

    // Runde Käfer-Kotflügel & Karosserie (Rot!)
    g->fillEllipse(x - 11, y - 11, 5, 8, C_RED_DARK);
    g->fillEllipse(x + 11, y - 11, 5, 8, C_RED_DARK);
    g->fillEllipse(x - 11, y + 12, 5, 8, C_RED_DARK);
    g->fillEllipse(x + 11, y + 12, 5, 8, C_RED_DARK);
    g->fillRoundRect(x - 13, y - 21, 26, 44, 11, C_RED);
    g->drawRoundRect(x - 13, y - 21, 26, 44, 11, C_RED_DARK);

    // Warme runde Käfer-Scheinwerfer vorne
    g->fillCircle(x - 9, y - 19, 3, C_YELLOW);
    g->fillCircle(x + 9, y - 19, 3, C_YELLOW);
    g->drawPixel(x - 9, y - 19, C_WHITE);
    g->drawPixel(x + 9, y - 19, C_WHITE);

    // Rücklichter hinten
    g->fillRect(x - 11, y + 20, 4, 2, C_ORANGE);
    g->fillRect(x + 7,  y + 20, 4, 2, C_ORANGE);

    // Motorhauben-Linie + Windschutzscheibe & Heckscheibe
    g->drawFastVLine(x, y - 20, 8, C_RED_DARK);
    g->fillRoundRect(x - 9, y - 11, 18, 6, 2, C_ICE);   // Frontscheibe
    g->fillRoundRect(x - 8, y + 10, 16, 5, 2, C_ICE);   // Heckscheibe

    // Dach (helleres Rot)
    g->fillRoundRect(x - 10, y - 5, 20, 15, 6, 0xF9A6);

    // Spanngurte auf dem Dach
    g->drawLine(x - 10, y + 1, x + 10, y + 1, C_BROWN_DARK);
    g->drawLine(x - 10, y + 5, x + 10, y + 5, C_GOLD);

    // Weihnachtsbaum auf dem Käfer-Dach (schwingt leicht beim Lenken!)
    int16_t sway = (int16_t)constrain(tilt * 0.9f, -2.0f, 2.0f);
    // Baumstamm zeigt hinten raus
    g->fillRect(x - 2, y + 11, 4, 6, C_BROWN);
    // 3 Tannenschichten
    g->fillTriangle(x + sway, y - 13, x - 9, y + 3,  x + 9, y + 3,  C_GREEN);
    g->fillTriangle(x + sway, y - 6,  x - 10, y + 9, x + 10, y + 9, C_GREEN_DARK);
    g->fillTriangle(x + sway, y,      x - 11, y + 12, x + 11, y + 12, C_GREEN);

    // Kleine funkelnde Kugeln & goldene Spitze
    bool blink = ((now / 280) % 2) == 0;
    g->fillCircle(x - 4 + sway / 2, y + 2, 1, blink ? C_RED : C_GOLD);
    g->fillCircle(x + 4 + sway / 2, y + 6, 1, blink ? C_GOLD : C_CYAN);
    g->fillCircle(x - 5, y + 9, 1, blink ? C_CYAN : C_RED);
    g->fillCircle(x + 5, y + 9, 1, blink ? C_RED : C_GOLD);
    g->fillCircle(x + sway, y - 13, 2, C_GOLD); // Stern oben
  }

private:
  void spawnWave() {
    uint8_t lane = (uint8_t)random(0, 3);
    if (lane == lastSpawnLane && random(0, 100) < 60) {
      lane = (lane + 1 + random(0, 2)) % 3;
    }
    lastSpawnLane = lane;

    // Stelle sicher, dass nicht schon ein Hindernis direkt oben klebt
    for (int i = 0; i < MAX_OBS; i++) {
      if (obs[i].active && obs[i].y < 76.0f) return;
    }

    int slot = findFreeSlot();
    if (slot < 0) return;

    int r = random(0, 100);
    ObsKind k = OBS_SNOWMAN;
    if (r < 24)      k = OBS_SNOWMAN;
    else if (r < 44) k = OBS_ICE;
    else if (r < 64) k = OBS_LOG;
    else if (r < 82) k = OBS_CONE;
    else             k = OBS_STAR;

    obs[slot] = { true, lane, 20.0f, k };

    // Gelegentlich zweites Hindernis in anderer Spur (lässt immer mind. 1 Spur frei!)
    if (score > 120 && k != OBS_STAR && random(0, 100) < 35) {
      int slot2 = findFreeSlot();
      if (slot2 >= 0) {
        uint8_t lane2 = (lane + 1 + random(0, 2)) % 3;
        ObsKind k2 = (random(0, 100) < 30) ? OBS_STAR : (ObsKind)random(0, 4);
        obs[slot2] = { true, lane2, 16.0f, k2 };
      }
    }
  }

  int findFreeSlot() {
    for (int i = 0; i < MAX_OBS; i++) {
      if (!obs[i].active) return i;
    }
    return -1;
  }

  void drawGameOver(BoardHW &hw, Arduino_GFX *g) {
    g->fillRoundRect(12, 74, LCD_W - 24, 134, 10, C_NAVY);
    g->drawRoundRect(12, 74, LCD_W - 24, 134, 10, C_GOLD);
    hw.drawCenteredText("BAUM VERLOREN!", 90, 1, C_ORANGE);
    hw.drawCenteredText("UNFALL!", 108, 2, C_WHITE);

    char b1[24], b2[24];
    snprintf(b1, sizeof(b1), "Strecke: %dm", score);
    snprintf(b2, sizeof(b2), "Rekord:  %dm", highScore);
    hw.drawCenteredText(b1, 142, 1, C_GOLD);
    hw.drawCenteredText(b2, 158, 1, C_ICE);

    g->fillRoundRect(22, 178, 128, 30, 7, C_GREEN_DARK);
    g->drawRoundRect(22, 178, 128, 30, 7, C_GOLD);
    hw.drawCenteredText("NOCHMAL FAHREN", 189, 1, C_WHITE);
  }
};

const int16_t AppKaeferRallye::LANE_CX[3] = { 45, 86, 127 };
