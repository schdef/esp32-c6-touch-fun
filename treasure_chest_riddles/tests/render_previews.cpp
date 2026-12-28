#include <cstdio>
#include <cstdlib>
#include <string>

#include "../chest_logic.h"

using namespace chest_logic;

static void writePPM(const char *path, const uint16_t *fb) {
  FILE *f = std::fopen(path, "wb");
  if (!f) { std::perror("fopen"); std::exit(1); }
  std::fprintf(f, "P6\n%d %d\n255\n", W, H);
  for (int i = 0; i < PIXEL_COUNT; i++) {
    uint8_t rgb[3] = { r565(fb[i]), g565(fb[i]), b565(fb[i]) };
    std::fwrite(rgb, 1, 3, f);
  }
  std::fclose(f);
}

int main(int argc, char **argv) {
  std::string outDir = (argc > 1) ? argv[1] : ".";
  static uint16_t fb[PIXEL_COUNT];
  ChestSuite suite;
  suite.resetAll(1000);

  // 0. Launcher (with 2 seals already solved for visual richness)
  suite.screen = SCREEN_LAUNCHER;
  suite.solvedFlags[0] = true;
  suite.solvedFlags[3] = true;
  suite.render(fb, 1000);
  writePPM((outDir + "/00_launcher.ppm").c_str(), fb);

  // 1. Safe Dial Lock (1 jewel lit emerald, dial near target!)
  suite.openScreen(GAME_SAFE_DIAL, 1000);
  suite.safe.stage = 1;
  suite.safe.dialDeg = 270.0f; // Roman IX (target for stage 1!)
  suite.safe.onTarget = true;
  suite.safe.sparkPulse = 0.8f;
  suite.render(fb, 1000);
  writePPM((outDir + "/01_safe_dial.ppm").c_str(), fb);

  // 2. Compass Rune Seal (1 shard lit, needle aligned, gem partially charged)
  suite.openScreen(GAME_COMPASS_RUNE, 1000);
  suite.compass.stage = 1;
  suite.compass.needleDeg = 0.0f; // Sun aligned!
  suite.compass.aligned = true;
  suite.compass.charge = 0.68f;
  suite.render(fb, 1000);
  writePPM((outDir + "/02_compass_rune.ppm").c_str(), fb);

  // 3. Clockwork Gear Maze (1 pin dropped, outer gear frozen, glowing sphere mid-maze)
  suite.openScreen(GAME_GEAR_MAZE, 1000);
  suite.gears.pinsDropped = 1;
  suite.gears.outerDeg = 210.0f;
  suite.gears.innerDeg = 325.0f;
  suite.gears.ballX = -38.0f;
  suite.gears.ballY = 14.0f;
  suite.gears.freezeOuter = true;
  suite.render(fb, 1000);
  writePPM((outDir + "/03_gear_maze.ppm").c_str(), fb);

  // 4. Arcane Rune Cipher (partial BFS lit path + golden hologram hint beam visible!)
  suite.openScreen(GAME_RUNE_CIPHER, 1000);
  suite.cipher.curRot[0] = 0; // powered
  suite.cipher.curRot[1] = 0; // powered
  suite.cipher.curRot[5] = 0; // powered
  suite.cipher.recomputePower();
  suite.cipher.holoReveal = 0.85f;
  suite.cipher.shimmerX = 148.0f;
  suite.render(fb, 1000);
  writePPM((outDir + "/04_rune_cipher.ppm").c_str(), fb);

  // 5. Alchemist's Balance Scale (active pouring stream from Ruby -> Emerald!)
  suite.openScreen(GAME_ALCHEMY_SCALE, 1000);
  suite.alchemy.levels[0] = 0.66f;
  suite.alchemy.levels[1] = 0.38f;
  suite.alchemy.levels[2] = 0.46f;
  suite.alchemy.beamDeg = -7.5f;
  suite.alchemy.activeValve = 0;
  suite.alchemy.pourFrom = 0;
  suite.alchemy.pourTo = 1;
  suite.render(fb, 1000);
  writePPM((outDir + "/05_alchemy_scale.ppm").c_str(), fb);

  // 6. Grand Treasure Vault Unlocked Finale
  suite.screen = SCREEN_VAULT_UNLOCKED;
  suite.finalTimeSec = 147;
  suite.animTime = 0.8f;
  suite.render(fb, 1000);
  writePPM((outDir + "/06_vault_unlocked.ppm").c_str(), fb);

  std::printf("Rendered 7 preview PPM frames to %s\n", outDir.c_str());
  return 0;
}
