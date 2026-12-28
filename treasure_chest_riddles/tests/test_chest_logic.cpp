#include <cassert>
#include <cmath>
#include <cstdio>

#include "../chest_logic.h"

using namespace chest_logic;

static void tick(ChestSuite &s, ChestInput &in, int frames = 1, uint32_t dtMs = 25) {
  for (int i = 0; i < frames; i++) {
    uint32_t prev = in.nowMs;
    in.nowMs += dtMs;
    s.update(in, prev);
    in.wasTap = false;
    in.justPressed = false;
    in.justReleased = false;
    in.dragDx = 0;
    in.dragDy = 0;
    in.bootShort = false;
    in.bootLong = false;
  }
}

static void testTouchAndLauncher() {
  int16_t tx = 0, ty = 0;
  assert(isRawTouchValid(120, 240));
  assert(!isRawTouchValid(0x0FFF, 0x0FFF));
  mapTouchToLandscape(40, 180, 1, tx, ty);
  assert(tx == 180 && ty == 40);
  mapTouchToLandscape(40, 180, 3, tx, ty);
  assert(tx == 139 && ty == 131);

  ChestSuite suite;
  suite.resetAll(100);
  ChestInput in;
  in.nowMs = 100;

  // Tap each of 5 launcher tiles -> enters matching game, BOOT short -> returns
  for (int i = 0; i < GAME_COUNT; i++) {
    const TileRect &t = LAUNCHER_TILES[i];
    in.wasTap = true;
    in.tx = t.x + t.w / 2;
    in.ty = t.y + t.h / 2;
    tick(suite, in, 1);
    assert(suite.screen == (ScreenId)(GAME_SAFE_DIAL + i));

    in.bootShort = true;
    tick(suite, in, 1);
    assert(suite.screen == SCREEN_LAUNCHER);
  }
  std::printf("[PASS] testTouchAndLauncher\n");
}

static void testSafeDial() {
  ChestSuite suite;
  suite.resetAll(100);
  suite.openScreen(GAME_SAFE_DIAL, 100);

  ChestInput in;
  in.nowMs = 100;
  in.imuOk = true;
  in.az = 1.0f;

  // Wrong submit at 0 flashes red, does not advance
  in.wasTap = true; in.tx = 282; in.ty = 146;
  tick(suite, in, 1);
  assert(suite.safe.stage == 0);
  assert(suite.safe.wrongFlash > 0.5f);

  // Spin dial via gyroZ to each target (3 -> 9 -> 6) and submit
  for (int st = 0; st < 3; st++) {
    uint8_t tgt = suite.safe.targets[st];
    for (int guard = 0; guard < 200 && suite.safe.currentNum() != tgt; guard++) {
      in.gz = (suite.safe.dirs[st] > 0) ? 110.0f : -110.0f;
      tick(suite, in, 1, 25);
    }
    assert(suite.safe.currentNum() == tgt);
    in.gz = 0.0f;
    in.wasTap = true; in.tx = 282; in.ty = 146;
    tick(suite, in, 1);
  }
  assert(suite.safe.solved);
  assert(suite.solvedFlags[0]);
  std::printf("[PASS] testSafeDial\n");
}

static void testCompassRune() {
  ChestSuite suite;
  suite.resetAll(100);
  suite.openScreen(GAME_COMPASS_RUNE, 100);

  ChestInput in;
  in.nowMs = 100;
  in.imuOk = true;
  in.az = 1.0f;

  // Align needle to target rune 2 (120 deg) using gyroZ
  suite.compass.needleDeg = 120.0f;
  tick(suite, in, 1);
  assert(suite.compass.aligned);

  // Hold emerald seal gem to charge stage 0
  in.touching = true; in.tx = 260; in.ty = 122;
  tick(suite, in, 15, 30);
  assert(suite.compass.charge > 0.25f);

  // Sharp jolt scrambles charge
  in.gx = 300.0f; in.gy = 100.0f;
  tick(suite, in, 2, 25);
  assert(suite.compass.scrambleFlash > 0.5f);
  in.gx = 0.0f; in.gy = 0.0f;

  // Complete all 3 stages steadily
  for (int st = suite.compass.stage; st < 3; st++) {
    suite.compass.needleDeg = suite.compass.targetDeg();
    in.touching = true; in.tx = 260; in.ty = 122;
    tick(suite, in, 60, 25);
  }
  assert(suite.compass.solved);
  assert(suite.solvedFlags[1]);
  std::printf("[PASS] testCompassRune\n");
}

static void testGearMaze() {
  ChestSuite suite;
  suite.resetAll(100);
  suite.openScreen(GAME_GEAR_MAZE, 100);

  ChestInput in;
  in.nowMs = 100;
  in.imuOk = true;
  in.az = 1.0f;

  // Left lever freezes outer ring
  float o0 = suite.gears.outerDeg;
  in.touching = true; in.tx = 24; in.ty = 90;
  tick(suite, in, 5, 25);
  assert(suite.gears.freezeOuter);
  assert(std::fabs(suite.gears.outerDeg - o0) < 0.01f);

  // Right lever reverses inner ring
  float i0 = suite.gears.innerDeg;
  in.touching = true; in.tx = 290; in.ty = 90;
  tick(suite, in, 5, 25);
  assert(suite.gears.revInner);
  assert(angleDiffDeg(suite.gears.innerDeg, i0) < 0.0f);

  // Drive ball to keyhole center 3 times through aligned gaps
  in.touching = false;
  for (int p = 0; p < 3; p++) {
    suite.gears.ballX = 5.0f;
    suite.gears.ballY = 0.0f;
    tick(suite, in, 2, 25);
  }
  assert(suite.gears.solved);
  assert(suite.solvedFlags[2]);
  std::printf("[PASS] testGearMaze\n");
}

static void testRuneCipher() {
  ChestSuite suite;
  suite.resetAll(100);
  suite.openScreen(GAME_RUNE_CIPHER, 100);

  // Initially scrambled (unsolved)
  assert(!suite.cipher.solved);

  ChestInput in;
  in.nowMs = 100;
  in.imuOk = true;
  in.ay = 0.0f; in.az = 1.0f;
  tick(suite, in, 2);

  // Tilting chest reveals hologram clue!
  in.ay = -0.6f; in.az = 0.8f;
  tick(suite, in, 20, 25);
  assert(suite.cipher.holoReveal > 0.5f);

  // Rotate each tile via taps until curRot == solRot (0)
  for (int r = 0; r < RuneCipherState::ROWS; r++) {
    for (int c = 0; c < RuneCipherState::COLS; c++) {
      int idx = r * RuneCipherState::COLS + c;
      while (suite.cipher.curRot[idx] != 0) {
        in.wasTap = true;
        in.tx = 64 + c * 48 + 24;
        in.ty = 40 + r * 48 + 24;
        tick(suite, in, 1);
      }
    }
  }
  assert(suite.cipher.solved);
  assert(suite.solvedFlags[3]);
  std::printf("[PASS] testRuneCipher\n");
}

static void testAlchemyAndVaultFinale() {
  ChestSuite suite;
  suite.resetAll(100);
  // Pre-solve first 4 so solving alchemy unlocks Grand Vault!
  for (int i = 0; i < 4; i++) suite.solvedFlags[i] = true;
  suite.openScreen(GAME_ALCHEMY_SCALE, 100);

  ChestInput in;
  in.nowMs = 100;
  in.imuOk = true;
  in.az = 1.0f;
  tick(suite, in, 1);

  // Hold left flask (Ruby) and tilt right (rotation=1 -> ay < 0) to pour into Emerald
  in.touching = true; in.tx = 72; in.ty = 110;
  in.ay = -0.65f;
  float r0 = suite.alchemy.levels[0];
  float m0 = suite.alchemy.levels[1];
  tick(suite, in, 25, 25);
  assert(suite.alchemy.levels[0] < r0 - 0.1f);
  assert(suite.alchemy.levels[1] > m0 + 0.1f);

  // Set exact balanced levels (0.50, 0.50, 0.50) and hold steady for 1.6s
  in.touching = false; in.ay = 0.0f;
  suite.alchemy.levels[0] = 0.50f;
  suite.alchemy.levels[1] = 0.50f;
  suite.alchemy.levels[2] = 0.50f;
  tick(suite, in, 75, 25);
  assert(suite.alchemy.solved);
  assert(suite.solvedCount() == 5);

  // Advance past celebration banner -> Vault Unlocked Finale!
  tick(suite, in, 70, 25);
  assert(suite.screen == SCREEN_VAULT_UNLOCKED);

  // Render every single screen to confirm zero crashes / non-empty pixels
  static uint16_t fb[PIXEL_COUNT];
  suite.render(fb, in.nowMs);
  int nonZero = 0;
  for (int i = 0; i < PIXEL_COUNT; i++) if (fb[i] != 0) nonZero++;
  assert(nonZero > 40000);

  // Tap replay button resets vault
  in.wasTap = true; in.tx = 160; in.ty = 140;
  tick(suite, in, 1);
  assert(suite.screen == SCREEN_LAUNCHER);
  assert(suite.solvedCount() == 0);

  std::printf("[PASS] testAlchemyAndVaultFinale\n");
}

int main() {
  testTouchAndLauncher();
  testSafeDial();
  testCompassRune();
  testGearMaze();
  testRuneCipher();
  testAlchemyAndVaultFinale();
  std::printf("ALL treasure_chest_riddles unit tests PASSED!\n");
  return 0;
}
