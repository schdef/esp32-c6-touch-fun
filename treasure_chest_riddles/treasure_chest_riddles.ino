/*
 * Treasure Chest Riddles (Schatztruhe) — 5-in-1 Gyroscope + Touch Puzzle Box
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (320x172 landscape, JD9853 + AXS5106L + QMI8658)
 *
 * Included Riddles (solve all 5 seals to unlock the Grand Treasure Vault!):
 *   1. Tresor-Schloss       — Brass Roman-numeral safe dial (gyro yaw + keyhole tap)
 *   2. Kompass-Siegel       — 3-ring rune astrolabe (steady gyro aim + emerald hold)
 *   3. Zahnrad-Labyrinth    — Clockwork gear maze (tilt/gyro roll + pause/reverse levers)
 *   4. Runen-Cipher         — 4x2 temple tile circuit (tap to rotate + gyro hologram clues)
 *   5. Alchemisten-Waage    — Balance beam & 3 potion flasks (valve hold + tilt to pour)
 *
 * Controls:
 *   - Top-left "<" or short BOOT press  -> back to Vault Launcher
 *   - Long BOOT press (>= 1.5 s)        -> re-zero gyro/tilt baseline (or reset vault on Launcher)
 *   - All solved seals persist automatically in NVS across reboots.
 */

#include <Preferences.h>
#include "board_hw_landscape.h"
#include "chest_logic.h"

ChestBoard board;
chest_logic::ChestSuite suite;
chest_logic::ChestInput input;
Preferences prefs;

static uint32_t lastFrameMs = 0;

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== Treasure Chest Riddles (ESP32-C6-Touch-LCD-1.47) ===");

  board.begin();

  // Initialize suite & restore solved seals from NVS
  uint32_t now = millis();
  suite.rotation = LCD_ROTATION;
  suite.resetAll(now);
  suite.progressDirty = false;

  prefs.begin("chest_riddle", true);
  uint8_t mask = prefs.getUChar("solved", 0);
  prefs.end();
  for (uint8_t i = 0; i < chest_logic::GAME_COUNT; i++) {
    suite.solvedFlags[i] = ((mask >> i) & 1) != 0;
  }

  // Calibrate resting angle immediately on boot
  board.pollInput(input);
  if (input.imuOk) {
    suite.calibrateNow(input.ax, input.ay, input.az, input.nowMs, false);
  }

  if (board.fb) {
    suite.render(board.fb, input.nowMs);
    board.flush();
  }
  lastFrameMs = millis();

  Serial.printf("[READY] rot=%d touch=%s imu=%s solved=%u/5\n",
                LCD_ROTATION, board.touchOk ? "OK" : "ERR", board.imuOk ? "OK" : "ERR",
                suite.solvedCount());
}

void loop() {
  uint32_t startMs = millis();
  board.pollInput(input);

  // When user long-presses BOOT inside a puzzle, refresh gyro bias too
  if (input.bootLong && suite.screen != chest_logic::SCREEN_LAUNCHER && input.imuOk) {
    board.recalibrateGyroBias();
  }

  suite.update(input, lastFrameMs);
  lastFrameMs = input.nowMs;

  if (suite.progressDirty) {
    uint8_t mask = 0;
    for (uint8_t i = 0; i < chest_logic::GAME_COUNT; i++) {
      if (suite.solvedFlags[i]) mask |= (1u << i);
    }
    prefs.begin("chest_riddle", false);
    prefs.putUChar("solved", mask);
    prefs.end();
    suite.progressDirty = false;
    Serial.printf("[PREF] Saved solved mask=0x%02X (%u/5)\n", mask, suite.solvedCount());
  }

  if (board.fb) {
    suite.render(board.fb, input.nowMs);
    board.flush();
  }

  // Target ~38-40 FPS for silky dials, gears, and particles
  uint32_t elapsed = millis() - startMs;
  if (elapsed < 24) {
    delay(24 - elapsed);
  }
}
