/*
 * Cars Eyes — Pixar Cars-style Animated Windshield Eyes (Landscape 320x172)
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (JD9853 + AXS5106L + QMI8658)
 * Issue: https://github.com/schdef/esp32-c6-touch-fun/issues/2
 *
 * Features:
 *   - Full-bleed 320x172 animated cartoon windshield eyes with painted eyelids
 *     and glossy diagonal windshield reflection streak
 *   - QMI8658 IMU steering: pupils look smoothly into turns (auto-calibrated
 *     to mounting angle on boot; press BOOT briefly to re-zero)
 *   - Determined "turbo squint" expression during fast acceleration / hard turns
 *   - Dizzy / startled spinning spiral eyes on bumps, crashes, or rollovers
 *   - Touch controls:
 *       * Tap left eye / right eye  -> wink that eye
 *       * Tap center bridge         -> blink (or wake from dizzy early)
 *       * Swipe left / right        -> switch eye color (6 colors)
 *       * Long press (>= 650 ms)    -> cycle eye color
 *       * Swipe up / down           -> switch mood (Auto / Turbo / Happy / Sleepy / Surprised / Dizzy)
 *   - Hardware BOOT button (GPIO 9):
 *       * Short press               -> re-zero IMU neutral tilt angle
 *       * Long press (>= 1.8 s)     -> cycle car body/eyelid paint color (6 colors)
 */

#include <Preferences.h>
#include "board_hw_landscape.h"
#include "cars_logic.h"

CarsBoard board;
cars_logic::CarsEyesController eyes;
cars_logic::SensorInput input;
Preferences prefs;

static uint8_t lastSavedEyeColor  = 0;
static uint8_t lastSavedBodyColor = 0;

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== Cars Eyes Windshield (ESP32-C6-Touch-LCD-1.47) ===");

  board.begin();

  // Restore saved eye & car body paint colors from NVS
  prefs.begin("cars_eyes", true);
  uint8_t savedEye  = prefs.getUChar("eye", 0);
  uint8_t savedBody = prefs.getUChar("body", 0);
  prefs.end();

  eyes.rotation = LCD_ROTATION;
  eyes.reset(millis());
  eyes.eyeColor  = (savedEye < cars_logic::EYE_COLOR_COUNT) ? savedEye : 0;
  eyes.bodyColor = (savedBody < cars_logic::BODY_COLOR_COUNT) ? savedBody : 0;
  lastSavedEyeColor  = eyes.eyeColor;
  lastSavedBodyColor = eyes.bodyColor;

  // Initial IMU reading calibrates resting windshield mount angle automatically
  board.pollInput(input);
  if (input.imuOk) {
    eyes.calibrateNow(input.ax, input.ay, input.az, input.nowMs, false);
    Serial.printf("[IMU] Baseline calibrated: ax=%.2f ay=%.2f az=%.2f\n",
                  eyes.baseAx, eyes.baseAy, eyes.baseAz);
  }

  // Render first frame immediately
  if (board.fb) {
    const auto &pose = eyes.update(input);
    cars_logic::renderCarsEyes(board.fb, pose);
    board.flush();
  }
  Serial.printf("[READY] rotation=%d touch=%s imu=%s eye=%u body=%u\n",
                LCD_ROTATION, board.touchOk ? "OK" : "ERR", board.imuOk ? "OK" : "ERR",
                eyes.eyeColor, eyes.bodyColor);
}

void loop() {
  uint32_t frameStart = millis();

  board.pollInput(input);
  const auto &pose = eyes.update(input);

  // Persist color customizations only when changed
  if (eyes.eyeColor != lastSavedEyeColor || eyes.bodyColor != lastSavedBodyColor) {
    prefs.begin("cars_eyes", false);
    prefs.putUChar("eye", eyes.eyeColor);
    prefs.putUChar("body", eyes.bodyColor);
    prefs.end();
    lastSavedEyeColor  = eyes.eyeColor;
    lastSavedBodyColor = eyes.bodyColor;
    Serial.printf("[PREF] Saved eye=%s body=%s\n",
                  cars_logic::EYE_PALETTES[eyes.eyeColor].name,
                  cars_logic::BODY_PALETTES[eyes.bodyColor].name);
  }

  if (board.fb) {
    cars_logic::renderCarsEyes(board.fb, pose);
    board.flush();
  }

  // Target ~40 FPS (25 ms frame budget) to keep animation silky without busy-waiting
  uint32_t elapsed = millis() - frameStart;
  if (elapsed < 22) {
    delay(22 - elapsed);
  }
}
