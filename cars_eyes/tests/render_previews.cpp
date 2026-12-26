#include <cstdio>
#include <cstdlib>
#include <string>

#include "../cars_logic.h"

using namespace cars_logic;

static void writePPM(const char *path, const uint16_t *fb) {
  FILE *f = std::fopen(path, "wb");
  if (!f) {
    std::perror("fopen");
    std::exit(1);
  }
  std::fprintf(f, "P6\n%d %d\n255\n", LANDSCAPE_W, LANDSCAPE_H);
  for (int i = 0; i < PIXEL_COUNT; i++) {
    uint8_t rgb[3] = { r565(fb[i]), g565(fb[i]), b565(fb[i]) };
    std::fwrite(rgb, 1, 3, f);
  }
  std::fclose(f);
}

int main(int argc, char **argv) {
  std::string outDir = (argc > 1) ? argv[1] : ".";
  static uint16_t fb[PIXEL_COUNT];

  // 1. Normal resting (Lightning Blue / Racing Red)
  {
    EyePose p;
    p.browTilt = 0.14f;
    renderCarsEyes(fb, p);
    writePPM((outDir + "/01_normal.ppm").c_str(), fb);
  }

  // 2. Steering right (IMU tilt look right)
  {
    EyePose p;
    p.gazeX = 24.0f;
    p.gazeY = -3.0f;
    p.browTilt = 0.22f;
    p.reflShift = 12.0f;
    renderCarsEyes(fb, p);
    writePPM((outDir + "/02_look_right.ppm").c_str(), fb);
  }

  // 3. Determined Turbo Squint
  {
    EyePose p;
    p.leftUpper = 0.34f;
    p.rightUpper = 0.34f;
    p.leftLower = 0.24f;
    p.rightLower = 0.24f;
    p.browTilt = 0.92f;
    p.pupilScale = 0.80f;
    p.turboGlint = 1.0f;
    p.spiralPhase = 2.0f;
    renderCarsEyes(fb, p);
    writePPM((outDir + "/03_turbo_squint.ppm").c_str(), fb);
  }

  // 4. Dizzy spiral eyes (bump/crash/rollover)
  {
    EyePose p;
    p.leftUpper = -0.10f;
    p.rightUpper = -0.10f;
    p.leftLower = 0.06f;
    p.rightLower = 0.06f;
    p.browTilt = -0.25f;
    p.dizzyBlend = 1.0f;
    p.spiralPhase = 1.4f;
    p.impactFlash = 0.85f;
    p.gazeX = 4.0f;
    p.gazeY = -3.0f;
    renderCarsEyes(fb, p);
    writePPM((outDir + "/04_dizzy_spiral.ppm").c_str(), fb);
  }

  // 5. Cheeky left wink
  {
    EyePose p;
    p.leftUpper = 1.0f;
    p.leftLower = 0.45f;
    p.rightUpper = -0.08f;
    p.browTilt = 0.14f;
    p.gazeX = -6.0f;
    renderCarsEyes(fb, p);
    writePPM((outDir + "/05_wink.ppm").c_str(), fb);
  }

  // 6. Happy smiling eyes
  {
    EyePose p;
    p.leftUpper = 0.06f;
    p.rightUpper = 0.06f;
    p.leftLower = 0.34f;
    p.rightLower = 0.34f;
    p.browTilt = -0.05f;
    p.pupilScale = 1.06f;
    p.happyCurve = 1.0f;
    renderCarsEyes(fb, p);
    writePPM((outDir + "/06_happy.ppm").c_str(), fb);
  }

  // 7. Sleepy
  {
    EyePose p;
    p.leftUpper = 0.52f;
    p.rightUpper = 0.52f;
    p.leftLower = 0.08f;
    p.rightLower = 0.08f;
    p.gazeY = 6.0f;
    p.pupilScale = 0.90f;
    renderCarsEyes(fb, p);
    writePPM((outDir + "/07_sleepy.ppm").c_str(), fb);
  }

  // 8. Surprised / startled
  {
    EyePose p;
    p.leftUpper = -0.22f;
    p.rightUpper = -0.22f;
    p.browTilt = -0.55f;
    p.pupilScale = 1.28f;
    renderCarsEyes(fb, p);
    writePPM((outDir + "/08_surprised.ppm").c_str(), fb);
  }

  // 9. Blink closed peak
  {
    EyePose p;
    p.leftUpper = 1.0f;
    p.rightUpper = 1.0f;
    p.leftLower = 0.35f;
    p.rightLower = 0.35f;
    renderCarsEyes(fb, p);
    writePPM((outDir + "/09_blink.ppm").c_str(), fb);
  }

  // 10. Color / OSD showcase (Piston Yellow body + Emerald Green iris + OSD pill)
  {
    EyePose p;
    p.eyeColor = 1;
    p.bodyColor = 1;
    p.browTilt = 0.24f;
    std::snprintf(p.osdText, sizeof(p.osdText), "AUGE: GRUEN");
    p.osdAlpha = 255;
    renderCarsEyes(fb, p);
    writePPM((outDir + "/10_color_osd.ppm").c_str(), fb);
  }

  std::printf("Rendered 10 preview PPM frames to %s\n", outDir.c_str());
  return 0;
}
