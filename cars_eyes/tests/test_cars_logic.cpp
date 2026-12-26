#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../cars_logic.h"

using namespace cars_logic;

static void stepFrames(CarsEyesController &ctrl, SensorInput &in, int frames, uint32_t dtMs = 25) {
  for (int i = 0; i < frames; i++) {
    in.nowMs += dtMs;
    ctrl.update(in);
    in.wasTap = false;
    in.longPress = false;
    in.swipeLeft = false;
    in.swipeRight = false;
    in.swipeUp = false;
    in.swipeDown = false;
    in.bootShort = false;
    in.bootLong = false;
  }
}

static void testTouchMappingAndValidation() {
  int16_t tx = 0, ty = 0;

  assert(isRawTouchValid(0, 0));
  assert(isRawTouchValid(171, 319));
  assert(!isRawTouchValid(0x0FFF, 0x0FFF));
  assert(!isRawTouchValid(300, 100));
  assert(!isRawTouchValid(100, 500));

  // rotation=1 (USB-C right): tx = ry, ty = rx
  mapTouchToLandscape(50, 200, 1, tx, ty);
  assert(tx == 200 && ty == 50);

  // rotation=3 (USB-C left): tx = 319 - ry, ty = 171 - rx
  mapTouchToLandscape(50, 200, 3, tx, ty);
  assert(tx == 119 && ty == 121);

  // Clamping at boundaries
  mapTouchToLandscape(200, 350, 1, tx, ty);
  assert(tx == 319 && ty == 171);

  std::printf("[PASS] testTouchMappingAndValidation\n");
}

static void testImuCalibrationAndSteering() {
  CarsEyesController ctrl;
  ctrl.rotation = 1;
  ctrl.reset(0);

  // Simulate windshield mounted tilted back ~45 deg inside LEGO car
  SensorInput in;
  in.nowMs = 100;
  in.imuOk = true;
  in.ax = 0.707f;
  in.ay = 0.0f;
  in.az = 0.707f;
  ctrl.update(in);
  assert(ctrl.calibrated);

  // Resting at baseline angle should keep gaze centered
  stepFrames(ctrl, in, 20);
  assert(std::fabs(ctrl.pose.gazeX) < 1.5f);

  // Tilt right edge down (rotation=1: +lx down -> ay < 0 -> gazeX > 0)
  in.ay = -0.45f;
  stepFrames(ctrl, in, 25);
  assert(ctrl.pose.gazeX > 12.0f);

  // Tilt left edge down -> gazeX < 0
  in.ay = 0.45f;
  stepFrames(ctrl, in, 40);
  assert(ctrl.pose.gazeX < -12.0f);

  // rotation=3 flips steering sign
  ctrl.rotation = 3;
  in.ay = -0.45f;
  stepFrames(ctrl, in, 40);
  assert(ctrl.pose.gazeX < -12.0f);

  // Short BOOT press re-zeros baseline
  in.ax = 0.0f; in.ay = 0.25f; in.az = 0.968f;
  in.bootShort = true;
  stepFrames(ctrl, in, 1);
  assert(std::strcmp(ctrl.pose.osdText, "IMU GENULLT") == 0);
  assert(std::fabs(ctrl.baseAy - 0.25f) < 0.02f);

  std::printf("[PASS] testImuCalibrationAndSteering\n");
}

static void testTurboBumpAndRollover() {
  CarsEyesController ctrl;
  ctrl.rotation = 1;
  ctrl.reset(0);

  SensorInput in;
  in.nowMs = 100;
  in.imuOk = true;
  in.ax = 0.0f; in.ay = 0.0f; in.az = 1.0f;
  ctrl.update(in);

  // Sustained strong forward/lateral acceleration (~0.55g offset, total < 1.85g) -> turbo squint!
  in.ax = 0.55f; in.ay = 0.0f; in.az = 1.05f;
  stepFrames(ctrl, in, 25);
  assert(ctrl.pose.browTilt > 0.65f);
  assert(ctrl.pose.leftUpper > 0.20f);
  assert(ctrl.pose.pupilScale < 0.90f);

  // Sudden bump/crash spike (> 1.85g) -> dizzy spirals + impact flash!
  in.ax = 1.2f; in.ay = 1.4f; in.az = 1.2f;
  stepFrames(ctrl, in, 4);
  in.ax = 0.0f; in.ay = 0.0f; in.az = 1.0f;
  stepFrames(ctrl, in, 12);
  assert(ctrl.pose.dizzyBlend > 0.70f);
  assert(ctrl.pose.impactFlash > 0.1f);

  // Tapping center bridge wakes early from dizzy
  in.wasTap = true;
  in.tx = 160; in.ty = 86;
  stepFrames(ctrl, in, 25);
  assert(ctrl.pose.dizzyBlend < 0.15f);

  // Rollover (car upside down: dot(a, base) < -0.35 for >= 200ms)
  in.ax = 0.0f; in.ay = 0.0f; in.az = -1.0f;
  stepFrames(ctrl, in, 20);
  assert(ctrl.isRolledOver);
  assert(ctrl.pose.dizzyBlend > 0.5f);

  // Flip upright -> recovers
  in.ax = 0.0f; in.ay = 0.0f; in.az = 1.0f;
  stepFrames(ctrl, in, 2);
  assert(!ctrl.isRolledOver);

  std::printf("[PASS] testTurboBumpAndRollover\n");
}

static void testTouchWinkBlinkColorsAndMoods() {
  CarsEyesController ctrl;
  ctrl.reset(0);

  SensorInput in;
  in.nowMs = 100;
  in.imuOk = false;
  ctrl.update(in);

  // Left eye tap -> left wink (left lid closes while right stays open)
  in.wasTap = true;
  in.tx = 60; in.ty = 90;
  stepFrames(ctrl, in, 10);
  assert(ctrl.pose.leftUpper > 0.65f);
  assert(ctrl.pose.rightUpper < 0.15f);

  // Wait for wink to finish
  stepFrames(ctrl, in, 25);
  assert(ctrl.pose.leftUpper < 0.15f);

  // Right eye tap -> right wink
  in.wasTap = true;
  in.tx = 260; in.ty = 90;
  stepFrames(ctrl, in, 10);
  assert(ctrl.pose.rightUpper > 0.65f);
  assert(ctrl.pose.leftUpper < 0.15f);

  // Swipe right cycles eye color
  uint8_t c0 = ctrl.eyeColor;
  in.swipeRight = true;
  stepFrames(ctrl, in, 1);
  assert(ctrl.eyeColor == (c0 + 1) % EYE_COLOR_COUNT);
  assert(std::strncmp(ctrl.pose.osdText, "AUGE:", 5) == 0);
  assert(ctrl.pose.osdAlpha > 200);

  // Swipe left wraps back
  in.swipeLeft = true;
  stepFrames(ctrl, in, 1);
  assert(ctrl.eyeColor == c0);

  // Long press also cycles eye color
  in.longPress = true;
  stepFrames(ctrl, in, 1);
  assert(ctrl.eyeColor == (c0 + 1) % EYE_COLOR_COUNT);

  // Swipe up/down cycles mood
  in.swipeUp = true;
  stepFrames(ctrl, in, 1);
  assert(ctrl.mood == MOOD_TURBO);
  assert(std::strncmp(ctrl.pose.osdText, "MODUS:", 6) == 0);

  in.swipeDown = true;
  stepFrames(ctrl, in, 1);
  assert(ctrl.mood == MOOD_AUTO);

  // Long BOOT press cycles car body color
  uint8_t b0 = ctrl.bodyColor;
  in.bootLong = true;
  stepFrames(ctrl, in, 1);
  assert(ctrl.bodyColor == (b0 + 1) % BODY_COLOR_COUNT);
  assert(std::strncmp(ctrl.pose.osdText, "LACK:", 5) == 0);

  // OSD fades completely after timeout
  stepFrames(ctrl, in, 80);
  assert(ctrl.pose.osdAlpha == 0);

  std::printf("[PASS] testTouchWinkBlinkColorsAndMoods\n");
}

static void testRendererAndHelpers() {
  // Fast integer math sanity
  assert(isqrt32(0) == 0);
  assert(isqrt32(1) == 1);
  assert(isqrt32(900) == 30);
  assert(isqrt32(961) == 31);
  assert(fastAtan2_256(0, 10) < 4 || fastAtan2_256(0, 10) > 252);
  uint8_t a90 = fastAtan2_256(10, 0);
  assert(a90 >= 60 && a90 <= 68);

  // Render every mood & confirm non-empty pixel output with distinct frames
  static uint16_t fbA[PIXEL_COUNT];
  static uint16_t fbB[PIXEL_COUNT];

  EyePose p;
  p.eyeColor = 0;
  p.bodyColor = 0;
  renderCarsEyes(fbA, p);

  // Corners must be dark gasket, center sclera must be bright white-ish
  assert(fbA[0] == rgb565(0x14, 0x15, 0x1A));
  assert(r565(fbA[95 * LANDSCAPE_W + 160]) > 180);

  // Dizzy frame must differ markedly from normal frame
  p.dizzyBlend = 1.0f;
  p.spiralPhase = 1.2f;
  renderCarsEyes(fbB, p);
  int diffPixels = 0;
  for (int i = 0; i < PIXEL_COUNT; i++) {
    if (fbA[i] != fbB[i]) diffPixels++;
  }
  assert(diffPixels > 2500);

  // Safe with null buffer
  renderCarsEyes(nullptr, p);

  std::printf("[PASS] testRendererAndHelpers (dizzy diff=%d px)\n", diffPixels);
}

int main() {
  testTouchMappingAndValidation();
  testImuCalibrationAndSteering();
  testTurboBumpAndRollover();
  testTouchWinkBlinkColorsAndMoods();
  testRendererAndHelpers();
  std::printf("ALL cars_eyes unit tests PASSED!\n");
  return 0;
}
