#pragma once

#include "chest_render.h"

namespace chest_logic {

using namespace chest_render;

// ─── Verified Landscape Touch Mapping (Waveshare ESP32-C6-Touch-LCD-1.47) ───
static inline void mapTouchToLandscape(uint16_t rx, uint16_t ry, uint8_t rotation, int16_t &tx, int16_t &ty) {
  if (rotation == 3) {
    tx = clampI16((int32_t)(W - 1) - (int32_t)ry, 0, W - 1);
    ty = clampI16((int32_t)(H - 1) - (int32_t)rx, 0, H - 1);
  } else {
    tx = clampI16((int32_t)ry, 0, W - 1);
    ty = clampI16((int32_t)rx, 0, H - 1);
  }
}

static inline bool isRawTouchValid(uint16_t rx, uint16_t ry) {
  return rx <= 240 && ry <= 400;
}

// ─── Screen / Game IDs ──────────────────────────────────────────────────────
enum ScreenId : uint8_t {
  SCREEN_LAUNCHER = 0,
  GAME_SAFE_DIAL,
  GAME_COMPASS_RUNE,
  GAME_GEAR_MAZE,
  GAME_RUNE_CIPHER,
  GAME_ALCHEMY_SCALE,
  SCREEN_VAULT_UNLOCKED,
  GAME_COUNT = 5
};

static inline const char *gameShortName(uint8_t idx) {
  switch (idx) {
    case 0: return "TRESOR";
    case 1: return "KOMPASS";
    case 2: return "ZAHNRAD";
    case 3: return "RUNEN";
    case 4: return "WAAGE";
    default: return "SCHATZ";
  }
}

// ─── Unified 6-DOF Sensor + Touch Input Frame ───────────────────────────────
struct ChestInput {
  uint32_t nowMs     = 0;

  bool touching      = false;
  bool justPressed   = false;
  bool justReleased  = false;
  bool wasTap        = false;
  int16_t tx         = 160;
  int16_t ty         = 86;
  int16_t dragDx     = 0;
  int16_t dragDy     = 0;

  bool imuOk         = false;
  float ax           = 0.0f; // g
  float ay           = 0.0f;
  float az           = 1.0f;
  float gx           = 0.0f; // dps (bias-subtracted)
  float gy           = 0.0f;
  float gz           = 0.0f;

  bool bootShort     = false;
  bool bootLong      = false;
};

// ─── Persistent Launcher Tile Layout (3 top + 2 bottom, symmetric) ──────────
struct TileRect { int16_t x, y, w, h; uint8_t gameIdx; };
static constexpr TileRect LAUNCHER_TILES[GAME_COUNT] = {
  {  14,  44, 92, 54, 0 }, // Tresor-Schloss
  { 114,  44, 92, 54, 1 }, // Kompass-Siegel
  { 214,  44, 92, 54, 2 }, // Zahnrad-Labyrinth
  {  56, 106, 98, 54, 3 }, // Runen-Cipher
  { 166, 106, 98, 54, 4 }, // Alchemisten-Waage
};

// ─── Game 1: Brass Safe-Cracker Dial Lock (Tresor-Schloss) ──────────────────
struct SafeDialState {
  static constexpr uint8_t STAGES = 3;
  uint8_t targets[STAGES] = { 3, 9, 6 };   // Roman indices 0..11 (12 -> 0)
  int8_t  dirs[STAGES]    = { 1, -1, 1 };  // +1 = R/CW, -1 = L/CCW
  uint8_t stage           = 0;
  float   dialDeg         = 0.0f;          // 0..360 deg
  int8_t  lastTick        = 0;
  bool    passedDir       = false;         // user turned at least a little in required dir
  bool    onTarget        = false;
  float   sparkPulse      = 0.0f;
  float   recoil          = 0.0f;
  float   wrongFlash      = 0.0f;
  float   unlockAnim      = 0.0f;
  bool    solved          = false;

  void reset() {
    stage = 0;
    dialDeg = 0.0f;
    lastTick = 0;
    passedDir = false;
    onTarget = false;
    sparkPulse = 0.0f;
    recoil = 0.0f;
    wrongFlash = 0.0f;
    unlockAnim = 0.0f;
    solved = false;
  }

  uint8_t currentNum() const {
    int n = ((int)lrintf(wrapDeg(dialDeg) / 30.0f)) % 12;
    return (uint8_t)n;
  }

  void update(const ChestInput &in, float dt, float gyroZ) {
    sparkPulse = clampF(sparkPulse - dt * 2.5f, 0.0f, 1.0f);
    recoil     = clampF(recoil - dt * 5.0f, 0.0f, 1.0f);
    wrongFlash = clampF(wrongFlash - dt * 3.0f, 0.0f, 1.0f);

    if (solved) {
      unlockAnim = clampF(unlockAnim + dt * 1.4f, 0.0f, 1.0f);
      return;
    }

    // Gyroscope yaw twists dial smoothly (plus touch drag fallback around dial center)
    float deltaDeg = 0.0f;
    if (in.imuOk && fabsf(gyroZ) > 1.8f) {
      deltaDeg += gyroZ * dt * 1.45f;
    }
    if (in.touching && in.tx < 235 && in.ty > 22 && in.ty < 140) {
      deltaDeg += (float)in.dragDx * 1.1f;
    }

    if (fabsf(deltaDeg) > 0.05f) {
      dialDeg = wrapDeg(dialDeg + deltaDeg);
      if ((deltaDeg > 0 && dirs[stage] > 0) || (deltaDeg < 0 && dirs[stage] < 0)) {
        passedDir = true;
      }
    }

    int8_t num = (int8_t)currentNum();
    if (num != lastTick) {
      lastTick = num;
      recoil = 0.35f;
      if (num == targets[stage]) {
        sparkPulse = 1.0f;
        recoil = 1.0f;
      }
    }
    onTarget = (num == targets[stage]);

    // Golden keyhole submit button at bottom-right (cx=282, cy=146, r=20)
    if (in.wasTap && in.tx >= 248 && in.ty >= 120) {
      if (onTarget) {
        sparkPulse = 1.0f;
        recoil = 1.0f;
        passedDir = false;
        stage++;
        if (stage >= STAGES) {
          solved = true;
        }
      } else {
        wrongFlash = 1.0f;
        recoil = 0.8f;
      }
    }
  }
};

// ─── Game 2: Compass Rune Seal (Kompass-Siegel) ─────────────────────────────
struct CompassRuneState {
  static constexpr uint8_t STAGES = 3;
  uint8_t targetRunes[STAGES] = { 2, 0, 3 }; // Star, Sun, Anchor
  uint8_t stage               = 0;
  float   needleDeg           = 15.0f;       // 0 = top (North)
  float   ringOuterDeg        = 0.0f;
  float   ringInnerDeg        = 0.0f;
  float   charge              = 0.0f;        // 0..1 while holding emerald gem
  float   scrambleFlash       = 0.0f;
  bool    aligned             = false;
  bool    solved              = false;
  float   unlockAnim          = 0.0f;

  void reset() {
    stage = 0;
    needleDeg = 20.0f;
    ringOuterDeg = 0.0f;
    ringInnerDeg = 0.0f;
    charge = 0.0f;
    scrambleFlash = 0.0f;
    aligned = false;
    solved = false;
    unlockAnim = 0.0f;
  }

  float targetDeg() const {
    return (float)(targetRunes[stage] % 6) * 60.0f;
  }

  void update(const ChestInput &in, float dt, float gyroZ, float tiltX, float accelMag, float gyroMag) {
    scrambleFlash = clampF(scrambleFlash - dt * 2.4f, 0.0f, 1.0f);
    if (solved) {
      unlockAnim = clampF(unlockAnim + dt * 1.3f, 0.0f, 1.0f);
      ringOuterDeg = wrapDeg(ringOuterDeg + dt * 95.0f);
      ringInnerDeg = wrapDeg(ringInnerDeg - dt * 130.0f);
      return;
    }

    // Slow ambient astrolabe counter-rotation
    ringOuterDeg = wrapDeg(ringOuterDeg + dt * 8.0f);
    ringInnerDeg = wrapDeg(ringInnerDeg - dt * 14.0f);

    // Steady-hand check: sharp jolt scrambles charge briefly
    if (in.imuOk && (gyroMag > 260.0f || fabsf(accelMag - 1.0f) > 0.78f)) {
      scrambleFlash = 1.0f;
      charge = clampF(charge - dt * 1.8f, 0.0f, 1.0f);
      needleDeg = wrapDeg(needleDeg + 35.0f);
    } else {
      float delta = 0.0f;
      if (in.imuOk) {
        if (fabsf(gyroZ) > 1.8f) delta += gyroZ * dt * 1.35f;
        delta += tiltX * dt * 55.0f;
      }
      if (in.touching && in.tx < 210 && in.ty > 24) {
        delta += (float)in.dragDx * 1.2f;
      }
      needleDeg = wrapDeg(needleDeg + delta);
    }

    float err = fabsf(angleDiffDeg(needleDeg, targetDeg()));
    aligned = (err <= 16.0f);

    // Hold emerald seal gem (right panel, cx=266, cy=124)
    bool holdingGem = in.touching && in.tx >= 218 && in.ty >= 82;
    if (holdingGem && aligned) {
      charge = clampF(charge + dt * 1.05f, 0.0f, 1.0f);
      if (charge >= 1.0f) {
        charge = 0.0f;
        stage++;
        if (stage >= STAGES) solved = true;
      }
    } else {
      charge = clampF(charge - dt * 0.9f, 0.0f, 1.0f);
    }
  }
};

// ─── Game 3: Clockwork Gear & Keyhole Maze (Zahnrad-Labyrinth) ──────────────
struct GearMazeState {
  static constexpr uint8_t PINS = 3;
  uint8_t pinsDropped = 0;
  float   outerDeg    = 180.0f;
  float   innerDeg    = 40.0f;
  float   ballX       = -60.0f; // relative to maze center (160, 92)
  float   ballY       = 0.0f;
  float   ballVx      = 0.0f;
  float   ballVy      = 0.0f;
  bool    freezeOuter = false;
  bool    revInner    = false;
  float   pinFlash    = 0.0f;
  float   unlockAnim  = 0.0f;
  bool    solved      = false;

  void reset() {
    pinsDropped = 0;
    outerDeg = 180.0f;
    innerDeg = 40.0f;
    spawnBall();
    freezeOuter = false;
    revInner = false;
    pinFlash = 0.0f;
    unlockAnim = 0.0f;
    solved = false;
  }

  void spawnBall() {
    float a = (float)(pinsDropped * 115 + 35) * (PI_F / 180.0f);
    ballX = cosf(a) * 56.0f;
    ballY = sinf(a) * 56.0f;
    ballVx = 0.0f;
    ballVy = 0.0f;
  }

  void update(const ChestInput &in, float dt, float tiltX, float tiltY, float gyroZ) {
    pinFlash = clampF(pinFlash - dt * 2.2f, 0.0f, 1.0f);
    if (solved) {
      unlockAnim = clampF(unlockAnim + dt * 1.4f, 0.0f, 1.0f);
      outerDeg = wrapDeg(outerDeg + dt * 180.0f);
      innerDeg = wrapDeg(innerDeg - dt * 240.0f);
      return;
    }

    // Left copper lever freezes outer ring; right lever reverses inner ring
    freezeOuter = (in.touching && in.tx < 64 && in.ty > 42 && in.ty < 142);
    revInner    = (in.touching && in.tx > 256 && in.ty > 42 && in.ty < 142);

    float spdMul = 1.0f + pinsDropped * 0.28f;
    if (!freezeOuter) outerDeg = wrapDeg(outerDeg + dt * 42.0f * spdMul);
    innerDeg = wrapDeg(innerDeg + dt * (revInner ? -64.0f : 56.0f) * spdMul);

    // Steering acceleration: tilt + slight gyro kick + touch fallback nudge
    float ax = 0.0f, ay = 0.0f;
    if (in.imuOk) {
      ax = tiltX * 260.0f + clampF(gyroZ * 0.6f, -60.0f, 60.0f);
      ay = tiltY * 260.0f;
    }
    if (in.touching && in.tx >= 64 && in.tx <= 256) {
      float dx = (float)(in.tx - 160) - ballX;
      float dy = (float)(in.ty - 92) - ballY;
      ax += clampF(dx * 2.2f, -150.0f, 150.0f);
      ay += clampF(dy * 2.2f, -150.0f, 150.0f);
    }

    ballVx = (ballVx + ax * dt) * powf(0.28f, dt);
    ballVy = (ballVy + ay * dt) * powf(0.28f, dt);

    float nx = ballX + ballVx * dt;
    float ny = ballY + ballVy * dt;
    float oldR = sqrtf(ballX * ballX + ballY * ballY);
    float newR = sqrtf(nx * nx + ny * ny);
    float angDeg = wrapDeg(atan2f(ny, nx) * (180.0f / PI_F));

    // Keep inside outer maze housing (r <= 62)
    if (newR > 62.0f) {
      float s = 62.0f / newR;
      nx *= s; ny *= s;
      ballVx *= -0.35f; ballVy *= -0.35f;
      newR = 62.0f;
    }

    // Check concentric gear walls with cutaway gaps (+/- 26 deg wide)
    auto crossesWall = [&](float wallR, float gapDeg) {
      bool crosses = (oldR >= wallR && newR < wallR) || (oldR < wallR && newR >= wallR);
      if (!crosses) return false;
      return fabsf(angleDiffDeg(angDeg, gapDeg)) > 26.0f;
    };

    if (crossesWall(46.0f, outerDeg)) {
      float push = (oldR >= 46.0f) ? 47.0f : 44.5f;
      float s = push / ((newR > 0.01f) ? newR : 1.0f);
      nx *= s; ny *= s;
      ballVx *= -0.4f; ballVy *= -0.4f;
      newR = push;
    }
    if (crossesWall(30.0f, innerDeg)) {
      float push = (oldR >= 30.0f) ? 31.0f : 28.5f;
      float s = push / ((newR > 0.01f) ? newR : 1.0f);
      nx *= s; ny *= s;
      ballVx *= -0.4f; ballVy *= -0.4f;
      newR = push;
    }

    ballX = nx;
    ballY = ny;

    // Reached central keyhole!
    if (newR < 15.0f) {
      pinsDropped++;
      pinFlash = 1.0f;
      if (pinsDropped >= PINS) {
        solved = true;
      } else {
        spawnBall();
      }
    }
  }
};

// ─── Game 4: Arcane Rune-Tile Cipher (Runen-Cipher) ─────────────────────────
struct RuneCipherState {
  static constexpr int COLS = 4;
  static constexpr int ROWS = 2;
  // Bitmask of pipe openings at rot=0: 1=N, 2=E, 4=S, 8=W
  uint8_t baseMask[ROWS * COLS] = {
    0x06, 0x0A, 0x0A, 0x0C,  // Row 0: SE, EW, EW, SW
    0x03, 0x0A, 0x0A, 0x09   // Row 1: NE, EW, EW, NW
  };
  // Solution rotations (0..3 CW 90-deg turns)
  // Valid winding path: Sun(W) -> (0,0) E->(1,0) E->(2,0) E->(3,0) S->(3,1) E -> Seal!
  // Let's use unambiguous tiles forming a cool zigzag path!
  uint8_t solRot[ROWS * COLS] = { 0, 0, 0, 0, 0, 0, 0, 0 };
  uint8_t curRot[ROWS * COLS] = { 1, 1, 2, 1, 2, 0, 1, 2 };
  bool    powered[ROWS * COLS] = { false };
  float   shimmerX            = 0.0f; // driven by gyro tilt (reveals hidden clues!)
  float   holoReveal          = 0.0f; // 0..1 visibility of holographic solution marks
  float   unlockAnim          = 0.0f;
  bool    solved              = false;

  void reset() {
    // Define a crisp zigzag solution path from (row0,col0 West) to (row1,col3 East)
    // (0,0): W+E (0x0A) | (0,1): W+S (0x0C) | (0,2): E+S (0x06) | (0,3): W+S (0x0C)
    // (1,0): N+E (0x03) | (1,1): N+E (0x03) | (1,2): N+W (0x09) | (1,3): N+E (0x03)
    // Wait, trace it! Sun->(0,0)[W,E]->(0,1)[W,S]->(1,1)[N,E]->(1,2)[W,N]->(0,2)[S,E]->(0,3)[W,S]->(1,3)[N,E]->Seal!
    static const uint8_t targetBase[8] = {
      0x0A, 0x0C, 0x06, 0x0C,
      0x03, 0x03, 0x09, 0x03
    };
    static const uint8_t startScramble[8] = { 1, 2, 1, 3, 2, 1, 2, 1 };
    for (int i = 0; i < 8; i++) {
      baseMask[i] = targetBase[i];
      solRot[i]   = 0;
      curRot[i]   = startScramble[i];
    }
    shimmerX = 160.0f;
    holoReveal = 0.0f;
    unlockAnim = 0.0f;
    solved = false;
    recomputePower();
  }

  static uint8_t rotateMask(uint8_t mask, uint8_t rot) {
    rot &= 3;
    for (uint8_t r = 0; r < rot; r++) {
      uint8_t nm = 0;
      if (mask & 1) nm |= 2; // N -> E
      if (mask & 2) nm |= 4; // E -> S
      if (mask & 4) nm |= 8; // S -> W
      if (mask & 8) nm |= 1; // W -> N
      mask = nm;
    }
    return mask;
  }

  uint8_t tileMask(int idx) const {
    return rotateMask(baseMask[idx], curRot[idx]);
  }

  bool recomputePower() {
    for (int i = 0; i < 8; i++) powered[i] = false;
    int queue[8];
    int qh = 0, qt = 0;

    // Entry: Sun gem connects into West side of (row 0, col 0)
    if (tileMask(0) & 8) {
      powered[0] = true;
      queue[qt++] = 0;
    }

    while (qh < qt) {
      int idx = queue[qh++];
      int r = idx / COLS;
      int c = idx % COLS;
      uint8_t m = tileMask(idx);

      auto tryN = [&](int nr, int nc, uint8_t outBit, uint8_t inBit) {
        if (nr < 0 || nr >= ROWS || nc < 0 || nc >= COLS) return;
        int nidx = nr * COLS + nc;
        if (powered[nidx]) return;
        if ((m & outBit) && (tileMask(nidx) & inBit)) {
          powered[nidx] = true;
          queue[qt++] = nidx;
        }
      };
      tryN(r - 1, c, 1, 4); // N
      tryN(r, c + 1, 2, 8); // E
      tryN(r + 1, c, 4, 1); // S
      tryN(r, c - 1, 8, 2); // W
    }

    // Exit: Chest Seal connects to East side of (row 1, col 3)
    return powered[7] && ((tileMask(7) & 2) != 0);
  }

  void update(const ChestInput &in, float dt, float tiltX, float gyroZ) {
    if (solved) {
      unlockAnim = clampF(unlockAnim + dt * 1.4f, 0.0f, 1.0f);
      holoReveal = 1.0f;
      return;
    }

    // Gyro hologram light sweep reveals hidden clue dots when tilting/angling chest!
    float motion = fabsf(tiltX) * 1.6f + fabsf(gyroZ) * 0.015f;
    float tgtHolo = clampF((motion - 0.14f) * 1.8f, 0.0f, 1.0f);
    holoReveal += (tgtHolo - holoReveal) * clampF(dt * 8.0f, 0.05f, 0.5f);
    shimmerX = 160.0f + clampF(tiltX * 190.0f + gyroZ * 0.6f, -145.0f, 145.0f);

    // Tile grid geometry: x0=64, y0=40, tile=48px (4x2 = 192x96)
    if (in.wasTap) {
      int gx = (in.tx - 64) / 48;
      int gy = (in.ty - 40) / 48;
      if (in.tx >= 64 && in.ty >= 40 && gx >= 0 && gx < COLS && gy >= 0 && gy < ROWS) {
        int idx = gy * COLS + gx;
        curRot[idx] = (uint8_t)((curRot[idx] + 1) & 3);
        if (recomputePower()) {
          solved = true;
        }
      }
    }
  }
};

// ─── Game 5: Alchemist's Balance Scale & Potion Seal (Alchemisten-Waage) ────
struct AlchemyScaleState {
  // Levels in [0.0 .. 1.0]; riddle: Left(Ruby) == Right(Sapphire) AND Middle(Emerald) in [0.40..0.60]
  float levels[3]     = { 0.82f, 0.22f, 0.46f }; // sum = 1.50 -> balanced target is (0.50, 0.50, 0.50)!
  int8_t activeValve  = -1; // -1 none, 0/1/2 flask cap being held
  float  beamDeg      = 0.0f;
  float  holdBalanced = 0.0f; // needs 1.5s inside green zone
  float  pourAnim     = 0.0f;
  int8_t pourFrom     = -1;
  int8_t pourTo       = -1;
  bool   solved       = false;
  float  unlockAnim   = 0.0f;

  void reset() {
    levels[0] = 0.82f;
    levels[1] = 0.22f;
    levels[2] = 0.46f;
    activeValve = -1;
    beamDeg = 0.0f;
    holdBalanced = 0.0f;
    pourAnim = 0.0f;
    pourFrom = -1;
    pourTo = -1;
    solved = false;
    unlockAnim = 0.0f;
  }

  bool isBalanced() const {
    float lrDiff = fabsf(levels[0] - levels[2]);
    bool midOk = (levels[1] >= 0.40f && levels[1] <= 0.60f);
    return (lrDiff <= 0.07f) && midOk;
  }

  void update(const ChestInput &in, float dt, float tiltX, float gyroZ) {
    if (solved) {
      unlockAnim = clampF(unlockAnim + dt * 1.3f, 0.0f, 1.0f);
      beamDeg *= 0.85f;
      return;
    }

    // Active valve selection while touching one of 3 flask columns
    activeValve = -1;
    if (in.touching && in.ty >= 76) {
      if (in.tx >= 28 && in.tx < 114)       activeValve = 0;
      else if (in.tx >= 114 && in.tx < 206) activeValve = 1;
      else if (in.tx >= 206 && in.tx < 292) activeValve = 2;
    }

    pourFrom = -1;
    pourTo   = -1;
    float tipForce = 0.0f;
    if (in.imuOk) tipForce = tiltX + clampF(gyroZ * 0.008f, -0.5f, 0.5f);
    if (in.touching && fabsf(tipForce) < 0.10f) {
      tipForce = clampF((float)in.dragDx * 0.045f, -0.8f, 0.8f);
    }

    if (activeValve >= 0 && fabsf(tipForce) > 0.14f) {
      int dir = (tipForce > 0.0f) ? 1 : -1;
      int dst = activeValve + dir;
      if (dst >= 0 && dst <= 2) {
        float flow = clampF(fabsf(tipForce) * 0.52f * dt, 0.0f, 0.08f);
        float avail = levels[activeValve] - 0.05f;
        float room  = 0.96f - levels[dst];
        float moved = clampF(flow, 0.0f, (avail < room) ? avail : room);
        if (moved > 0.0005f) {
          levels[activeValve] -= moved;
          levels[dst] += moved;
          pourFrom = activeValve;
          pourTo = (int8_t)dst;
          pourAnim += dt * 10.0f;
        }
      }
    }

    // Scale beam reacts to Left (Ruby) vs Right (Sapphire) weight
    float tgtBeam = clampF((levels[2] - levels[0]) * 38.0f, -22.0f, 22.0f);
    beamDeg += (tgtBeam - beamDeg) * clampF(dt * 9.0f, 0.08f, 0.55f);

    if (isBalanced()) {
      holdBalanced = clampF(holdBalanced + dt / 1.5f, 0.0f, 1.0f);
      if (holdBalanced >= 1.0f) solved = true;
    } else {
      holdBalanced = clampF(holdBalanced - dt * 0.8f, 0.0f, 1.0f);
    }
  }
};

// ─── Unified Suite Controller ───────────────────────────────────────────────
class ChestSuite {
public:
  ScreenId screen = SCREEN_LAUNCHER;
  bool     solvedFlags[GAME_COUNT] = { false, false, false, false, false };

  SafeDialState     safe;
  CompassRuneState  compass;
  GearMazeState     gears;
  RuneCipherState   cipher;
  AlchemyScaleState alchemy;

  // Calibration neutral gravity baseline
  bool  calibrated = false;
  float baseAx = 0.0f, baseAy = 0.0f, baseAz = 1.0f;
  float smoothTiltX = 0.0f, smoothTiltY = 0.0f;
  uint8_t rotation = 1;

  // Timers & feedback
  uint32_t sessionStartMs = 0;
  uint32_t finalTimeSec   = 0;
  uint32_t solvedBannerMs = 0;
  uint32_t osdUntilMs     = 0;
  char     osdText[24]    = {0};
  float    animTime       = 0.0f;
  bool     progressDirty  = false;

  void resetAll(uint32_t nowMs = 0) {
    screen = SCREEN_LAUNCHER;
    for (int i = 0; i < GAME_COUNT; i++) solvedFlags[i] = false;
    safe.reset();
    compass.reset();
    gears.reset();
    cipher.reset();
    alchemy.reset();
    calibrated = false;
    sessionStartMs = nowMs;
    finalTimeSec = 0;
    solvedBannerMs = 0;
    osdUntilMs = 0;
    osdText[0] = '\0';
    progressDirty = true;
  }

  void calibrateNow(float ax, float ay, float az, uint32_t nowMs, bool showMsg = true) {
    float mag = sqrtf(ax * ax + ay * ay + az * az);
    if (mag < 0.25f) {
      baseAx = 0.0f; baseAy = 0.0f; baseAz = 1.0f;
    } else {
      baseAx = ax / mag; baseAy = ay / mag; baseAz = az / mag;
    }
    smoothTiltX = 0.0f;
    smoothTiltY = 0.0f;
    calibrated = true;
    if (showMsg) showOsd("GYRO GENULLT", nowMs, 1400);
  }

  void openScreen(ScreenId s, uint32_t nowMs) {
    screen = s;
    solvedBannerMs = 0;
    switch (s) {
      case GAME_SAFE_DIAL:     safe.reset();    break;
      case GAME_COMPASS_RUNE:  compass.reset(); break;
      case GAME_GEAR_MAZE:     gears.reset();   break;
      case GAME_RUNE_CIPHER:   cipher.reset();  break;
      case GAME_ALCHEMY_SCALE: alchemy.reset(); break;
      default: break;
    }
    (void)nowMs;
  }

  void showOsd(const char *msg, uint32_t nowMs, uint32_t durMs = 1500) {
    if (!msg) return;
    size_t n = strlen(msg);
    if (n >= sizeof(osdText)) n = sizeof(osdText) - 1;
    memcpy(osdText, msg, n);
    osdText[n] = '\0';
    osdUntilMs = nowMs + durMs;
  }

  uint8_t solvedCount() const {
    uint8_t c = 0;
    for (int i = 0; i < GAME_COUNT; i++) if (solvedFlags[i]) c++;
    return c;
  }

  void markGameSolved(uint8_t idx, uint32_t nowMs) {
    if (idx >= GAME_COUNT) return;
    if (!solvedFlags[idx]) {
      solvedFlags[idx] = true;
      progressDirty = true;
    }
    solvedBannerMs = nowMs + 1500;
    showOsd("SIEGEL OFFEN!", nowMs, 1500);
  }

  void update(const ChestInput &in, uint32_t prevMs) {
    uint32_t now = in.nowMs;
    float dt = clampF((float)(now - prevMs) * 0.001f, 0.004f, 0.08f);
    animTime += dt;

    // 1. IMU calibration & verified Waveshare landscape axis mapping
    float tiltX = 0.0f, tiltY = 0.0f, gyroZ = 0.0f;
    float accelMag = 1.0f, gyroMag = 0.0f;
    if (in.imuOk) {
      if (!calibrated) calibrateNow(in.ax, in.ay, in.az, now, false);
      float rotSign = (rotation == 3) ? -1.0f : 1.0f;
      float rawX = -(in.ay - baseAy) * rotSign;
      float rawY =  (in.ax - baseAx) * rotSign;
      smoothTiltX += (rawX - smoothTiltX) * clampF(dt * 12.0f, 0.1f, 0.55f);
      smoothTiltY += (rawY - smoothTiltY) * clampF(dt * 12.0f, 0.1f, 0.55f);
      tiltX = clampF(smoothTiltX, -1.0f, 1.0f);
      tiltY = clampF(smoothTiltY, -1.0f, 1.0f);
      gyroZ = in.gz * rotSign;
      accelMag = sqrtf(in.ax * in.ax + in.ay * in.ay + in.az * in.az);
      gyroMag  = sqrtf(in.gx * in.gx + in.gy * in.gy + in.gz * in.gz);
    }

    // 2. Global BOOT button
    if (in.bootShort && screen != SCREEN_LAUNCHER) {
      screen = SCREEN_LAUNCHER;
      solvedBannerMs = 0;
      return;
    }
    if (in.bootLong) {
      if (screen == SCREEN_LAUNCHER) {
        resetAll(now);
        showOsd("TRUHE GESPERRT", now, 1500);
      } else if (in.imuOk) {
        calibrateNow(in.ax, in.ay, in.az, now, true);
      }
      return;
    }

    // 3. Global top-left Back pill inside games
    if (screen != SCREEN_LAUNCHER && screen != SCREEN_VAULT_UNLOCKED && in.wasTap && isBackHit(in.tx, in.ty)) {
      screen = SCREEN_LAUNCHER;
      solvedBannerMs = 0;
      return;
    }

    // 4. Route to active screen
    switch (screen) {
      case SCREEN_LAUNCHER: {
        if (in.wasTap) {
          for (int i = 0; i < GAME_COUNT; i++) {
            const TileRect &t = LAUNCHER_TILES[i];
            if (in.tx >= t.x && in.tx < t.x + t.w && in.ty >= t.y && in.ty < t.y + t.h) {
              openScreen((ScreenId)(GAME_SAFE_DIAL + i), now);
              return;
            }
          }
          // Tap top-right jewel cluster when all 5 solved to open vault finale
          if (solvedCount() == GAME_COUNT && in.ty < 36) {
            screen = SCREEN_VAULT_UNLOCKED;
          }
        }
        break;
      }

      case GAME_SAFE_DIAL: {
        bool wasSolved = safe.solved;
        safe.update(in, dt, gyroZ);
        if (!wasSolved && safe.solved) markGameSolved(0, now);
        break;
      }

      case GAME_COMPASS_RUNE: {
        bool wasSolved = compass.solved;
        compass.update(in, dt, gyroZ, tiltX, accelMag, gyroMag);
        if (!wasSolved && compass.solved) markGameSolved(1, now);
        break;
      }

      case GAME_GEAR_MAZE: {
        bool wasSolved = gears.solved;
        gears.update(in, dt, tiltX, tiltY, gyroZ);
        if (!wasSolved && gears.solved) markGameSolved(2, now);
        break;
      }

      case GAME_RUNE_CIPHER: {
        bool wasSolved = cipher.solved;
        cipher.update(in, dt, tiltX, gyroZ);
        if (!wasSolved && cipher.solved) markGameSolved(3, now);
        break;
      }

      case GAME_ALCHEMY_SCALE: {
        bool wasSolved = alchemy.solved;
        alchemy.update(in, dt, tiltX, gyroZ);
        if (!wasSolved && alchemy.solved) markGameSolved(4, now);
        break;
      }

      case SCREEN_VAULT_UNLOCKED: {
        if (in.wasTap && in.ty >= 126) {
          resetAll(now);
        }
        break;
      }
    }

    // 5. After brief celebration banner, return to Launcher or trigger Grand Vault Finale!
    if (solvedBannerMs > 0 && now >= solvedBannerMs) {
      solvedBannerMs = 0;
      if (solvedCount() == GAME_COUNT) {
        finalTimeSec = (now >= sessionStartMs) ? ((now - sessionStartMs) / 1000) : 0;
        screen = SCREEN_VAULT_UNLOCKED;
      } else {
        screen = SCREEN_LAUNCHER;
      }
    }
  }

  // ─── Renderers (Pixel-Exact 320x172 RGB565) ────────────────────────────────
  void render(uint16_t *fb, uint32_t nowMs) const {
    if (!fb) return;

    switch (screen) {
      case SCREEN_LAUNCHER:       renderLauncher(fb); break;
      case GAME_SAFE_DIAL:        renderSafeDial(fb); break;
      case GAME_COMPASS_RUNE:     renderCompassRune(fb); break;
      case GAME_GEAR_MAZE:        renderGearMaze(fb); break;
      case GAME_RUNE_CIPHER:      renderRuneCipher(fb); break;
      case GAME_ALCHEMY_SCALE:    renderAlchemyScale(fb); break;
      case SCREEN_VAULT_UNLOCKED: renderVaultUnlocked(fb); break;
    }

    if (nowMs < osdUntilMs && osdText[0]) {
      uint32_t rem = osdUntilMs - nowMs;
      uint8_t a = (rem < 320) ? (uint8_t)((rem * 255) / 320) : 255;
      drawOsdPill(fb, osdText, a, C_GOLD_GLOW);
    }
  }

  void renderLauncher(uint16_t *fb) const {
    drawWoodBg(fb, C_WOOD, C_WOOD_DARK, C_WOOD_HI, true);

    // Ornate header band with 5 chest-seal jewels
    fillRect(fb, 4, 4, W - 8, 30, rgb565(0x1C, 0x11, 0x0B), 215);
    drawHLine(fb, 4, W - 5, 34, C_BRASS);
    drawText(fb, "SCHATZTRUHE", 16, 15, C_GOLD_GLOW, 1);

    for (int i = 0; i < GAME_COUNT; i++) {
      int32_t jx = 186 + i * 24;
      drawJewel(fb, jx, 19, 6, C_EMERALD, C_RUBY_DARK, solvedFlags[i]);
    }

    // 5 lock tiles
    for (int i = 0; i < GAME_COUNT; i++) {
      const TileRect &t = LAUNCHER_TILES[i];
      bool done = solvedFlags[i];
      uint16_t bgCol = done ? rgb565(0x12, 0x2E, 0x1E) : rgb565(0x1A, 0x18, 0x1D);
      fillRoundRect(fb, t.x + 2, t.y + 2, t.w, t.h, 6, C_BLACK, 120);
      fillRoundRect(fb, t.x, t.y, t.w, t.h, 6, bgCol, 235);
      drawRoundRect(fb, t.x, t.y, t.w, t.h, 6, done ? C_EMERALD : C_BRASS, 255);
      drawRoundRect(fb, t.x + 2, t.y + 2, t.w - 4, t.h - 4, 4, done ? C_EMERALD_DARK : C_BRASS_DARK);

      int32_t icx = t.x + t.w / 2;
      int32_t icy = t.y + 21;
      switch (i) {
        case 0: // Mini brass dial
          drawCircle(fb, icx, icy, 12, C_BRASS_HI, 2);
          fillCircle(fb, icx, icy, 4, C_GOLD_GLOW);
          drawLine(fb, icx, icy, icx + 8, icy - 6, C_CYAN);
          break;
        case 1: // Mini compass star
          drawCircle(fb, icx, icy, 12, C_SAPPHIRE, 1);
          drawRune(fb, 2, icx, icy, 9, C_GOLD_GLOW);
          break;
        case 2: // Mini gear
          drawCircle(fb, icx, icy, 10, C_COPPER_HI, 3);
          fillCircle(fb, icx, icy, 3, C_GOLD_GLOW);
          for (int k = 0; k < 6; k++) {
            float a = k * (PI_F / 3.0f);
            fillCircle(fb, icx + (int32_t)(cosf(a) * 12), icy + (int32_t)(sinf(a) * 12), 2, C_COPPER);
          }
          break;
        case 3: // Mini glowing tile
          drawRect(fb, icx - 10, icy - 10, 20, 20, C_BRASS);
          drawHLine(fb, icx - 9, icx, icy, C_CYAN);
          drawVLine(fb, icx, icy, icy + 9, C_CYAN);
          fillCircle(fb, icx, icy, 2, C_WHITE);
          break;
        case 4: // Mini alchemy flask
          fillTriangle(fb, icx, icy - 9, icx - 9, icy + 9, icx + 9, icy + 9, C_EMERALD);
          drawRect(fb, icx - 3, icy - 12, 6, 4, C_BRASS_HI);
          break;
      }

      drawCenteredText(fb, gameShortName(i), icx, t.y + 40, done ? C_EMERALD : C_PARCHMENT, 1);
      if (done) {
        fillCircle(fb, t.x + t.w - 9, t.y + 9, 4, C_EMERALD);
        putPx(fb, t.x + t.w - 10, t.y + 8, C_WHITE);
      }
    }
  }

  void renderSafeDial(uint16_t *fb) const {
    drawWoodBg(fb, C_WOOD, C_WOOD_DARK, C_WOOD_HI, true);
    drawBackPill(fb);

    int32_t cx = 148 + (int32_t)(sinf(animTime * 45.0f) * safe.recoil * 1.5f);
    int32_t cy = 80;

    // Wrong flash tint
    if (safe.wrongFlash > 0.05f) {
      fillRect(fb, 0, 0, W, H, C_RUBY, (uint8_t)(safe.wrongFlash * 70));
    }

    // Sliding iron vault bolts on unlock (kept well clear of jewel column at x=282)
    int32_t boltSlide = (int32_t)(safe.unlockAnim * 36.0f);
    fillRoundRect(fb, 32 - boltSlide, 68, 36, 22, 3, C_IRON);
    drawRoundRect(fb, 32 - boltSlide, 68, 36, 22, 3, C_IRON_HI);
    fillRoundRect(fb, 222 + boltSlide, 68, 36, 22, 3, C_IRON);
    drawRoundRect(fb, 222 + boltSlide, 68, 36, 22, 3, C_IRON_HI);

    // Ornate brass outer bezel
    fillCircle(fb, cx, cy, 56, C_BRASS_DEEP);
    fillCircle(fb, cx, cy, 52, C_BRASS_DARK);
    drawCircle(fb, cx, cy, 52, C_BRASS_HI, 2);
    fillCircle(fb, cx, cy, 43, rgb565(0x30, 0x23, 0x11));

    // Top pointer notch (fixed reference)
    fillTriangle(fb, cx, cy - 61, cx - 6, cy - 50, cx + 6, cy - 50, safe.onTarget ? C_GOLD_GLOW : C_CYAN);

    // Rotating engraved ticks & glowing markers
    for (int i = 0; i < 12; i++) {
      float a = (i * 30.0f - safe.dialDeg - 90.0f) * (PI_F / 180.0f);
      int32_t x0 = cx + (int32_t)lrintf(cosf(a) * 38.0f);
      int32_t y0 = cy + (int32_t)lrintf(sinf(a) * 38.0f);
      int32_t x1 = cx + (int32_t)lrintf(cosf(a) * 48.0f);
      int32_t y1 = cy + (int32_t)lrintf(sinf(a) * 48.0f);
      bool isTarget = (!safe.solved && i == safe.targets[safe.stage]);
      uint16_t tickCol = isTarget ? C_GOLD_GLOW : ((i % 3 == 0) ? C_CYAN : C_BRASS_HI);
      drawThickLine(fb, x0, y0, x1, y1, isTarget ? 2 : 1, tickCol);
    }

    // Center compass-rose brass knob
    fillCircle(fb, cx, cy, 31, C_BRASS);
    drawCircle(fb, cx, cy, 31, C_BRASS_HI, 1);
    drawCircle(fb, cx, cy, 22, C_BRASS_DEEP, 2);
    for (int k = 0; k < 8; k++) {
      float a = (k * 45.0f - safe.dialDeg) * (PI_F / 180.0f);
      int32_t tx = cx + (int32_t)lrintf(cosf(a) * ((k & 1) ? 16.0f : 28.0f));
      int32_t ty = cy + (int32_t)lrintf(sinf(a) * ((k & 1) ? 16.0f : 28.0f));
      drawThickLine(fb, cx, cy, tx, ty, (k & 1) ? 1 : 2, (k & 1) ? C_BRASS_DARK : C_BRASS_HI);
    }
    fillCircle(fb, cx, cy, 9, C_BRASS_HI);
    drawCircle(fb, cx, cy, 9, C_BRASS_DEEP, 1);

    // 3 lock jewels cleanly stacked above the golden keyhole button (no bolt overlap!)
    for (int i = 0; i < 3; i++) {
      drawJewel(fb, 282, 30 + i * 31, 8, C_EMERALD, C_RUBY, i < safe.stage);
    }

    // Parchment clue banner along bottom
    fillRoundRect(fb, 10, 140, 238, 24, 4, C_PARCH_DARK);
    drawRoundRect(fb, 10, 140, 238, 24, 4, C_BRASS);
    static const char *ROMAN[12] = { "XII","I","II","III","IV","V","VI","VII","VIII","IX","X","XI" };
    char clue[32];
    if (safe.solved) {
      snprintf(clue, sizeof(clue), "TRESOR OFFEN!");
    } else {
      snprintf(clue, sizeof(clue), "%s %s   AKTUELL: %s",
               safe.dirs[safe.stage] > 0 ? "R >" : "L <",
               ROMAN[safe.targets[safe.stage]],
               ROMAN[safe.currentNum()]);
    }
    drawCenteredText(fb, clue, 129, 148, safe.onTarget ? C_GOLD_GLOW : C_PARCHMENT, 1);

    // Glowing golden keyhole submit button (bottom-right)
    drawKeyhole(fb, 282, 144, 20, safe.onTarget ? C_EMERALD : C_GOLD_GLOW, safe.onTarget);

    if (safe.sparkPulse > 0.1f) {
      drawSparkle(fb, cx, cy - 52, (int32_t)(safe.sparkPulse * 9), C_GOLD_GLOW, (uint8_t)(safe.sparkPulse * 255));
    }
  }

  void renderCompassRune(uint16_t *fb) const {
    drawSlateBg(fb);
    drawBackPill(fb);

    if (compass.scrambleFlash > 0.05f) {
      fillRect(fb, 0, 0, W, H, C_SAPPHIRE, (uint8_t)(compass.scrambleFlash * 85));
    }

    int32_t cx = 112, cy = 88;
    // Three concentric astrolabe rings
    fillCircle(fb, cx, cy, 70, rgb565(0x16, 0x1A, 0x22));
    drawCircle(fb, cx, cy, 70, C_BRASS_HI, 2);
    drawCircle(fb, cx, cy, 56, C_BRASS, 2);
    drawCircle(fb, cx, cy, 40, compass.aligned ? C_EMERALD : C_SAPPHIRE, 2);

    // Decorative rotating notches on outer ring
    for (int i = 0; i < 12; i++) {
      float a = (i * 30.0f + compass.ringOuterDeg) * (PI_F / 180.0f);
      int32_t x0 = cx + (int32_t)lrintf(cosf(a) * 63);
      int32_t y0 = cy + (int32_t)lrintf(sinf(a) * 63);
      int32_t x1 = cx + (int32_t)lrintf(cosf(a) * 68);
      int32_t y1 = cy + (int32_t)lrintf(sinf(a) * 68);
      drawLine(fb, x0, y0, x1, y1, C_BRASS_DARK);
    }

    // 6 Rune sockets around the compass
    uint8_t tgtRune = compass.solved ? 0 : compass.targetRunes[compass.stage];
    for (int i = 0; i < 6; i++) {
      float a = (i * 60.0f - 90.0f) * (PI_F / 180.0f);
      int32_t rx = cx + (int32_t)lrintf(cosf(a) * 51);
      int32_t ry = cy + (int32_t)lrintf(sinf(a) * 51);
      bool isTgt = (!compass.solved && i == tgtRune);
      fillCircle(fb, rx, ry, 10, isTgt ? rgb565(0x30, 0x25, 0x0A) : rgb565(0x16, 0x1B, 0x24));
      drawCircle(fb, rx, ry, 10, isTgt ? C_GOLD_GLOW : C_BRASS_DARK, 1);
      drawRune(fb, (uint8_t)i, rx, ry, 6, isTgt ? C_GOLD_GLOW : C_CYAN);
    }

    // Luminous golden compass needle
    float na = (compass.needleDeg - 90.0f) * (PI_F / 180.0f);
    int32_t tipX = cx + (int32_t)lrintf(cosf(na) * 38);
    int32_t tipY = cy + (int32_t)lrintf(sinf(na) * 38);
    int32_t tailX = cx - (int32_t)lrintf(cosf(na) * 26);
    int32_t tailY = cy - (int32_t)lrintf(sinf(na) * 26);
    int32_t sideX = (int32_t)lrintf(-sinf(na) * 6);
    int32_t sideY = (int32_t)lrintf(cosf(na) * 6);
    fillTriangle(fb, tipX, tipY, cx + sideX, cy + sideY, cx - sideX, cy - sideY,
                 compass.aligned ? C_EMERALD : C_GOLD_GLOW);
    fillTriangle(fb, tailX, tailY, cx + sideX, cy + sideY, cx - sideX, cy - sideY, C_BRASS_DARK);
    fillCircle(fb, cx, cy, 5, C_BRASS_HI);

    // Right panel: 3 Lock Shards + Target Rune + Emerald Hold Gem
    fillRoundRect(fb, 212, 12, 96, 62, 6, rgb565(0x12, 0x16, 0x1D), 230);
    drawRoundRect(fb, 212, 12, 96, 62, 6, C_BRASS);
    for (int i = 0; i < 3; i++) {
      drawJewel(fb, 232 + i * 28, 28, 7, C_GOLD_GLOW, C_IRON_DARK, i < compass.stage);
    }
    drawText(fb, "ZIEL", 224, 51, C_PARCHMENT, 1);
    fillCircle(fb, 278, 55, 13, rgb565(0x28, 0x20, 0x0C));
    drawCircle(fb, 278, 55, 13, C_GOLD_GLOW, 1);
    drawRune(fb, tgtRune, 278, 55, 8, C_GOLD_GLOW);

    // Emerald touch-hold seal gemstone
    int32_t gx = 260, gy = 122;
    if (compass.charge > 0.02f) {
      drawCircle(fb, gx, gy, 30, C_EMERALD, 3, 210);
    }
    drawJewel(fb, gx, gy, 22, C_EMERALD, C_EMERALD_DARK, compass.aligned || compass.charge > 0.1f);
    // Charge arc ring
    int32_t litSegs = (int32_t)(compass.charge * 16.0f);
    for (int s = 0; s < 16; s++) {
      float a = (s * 22.5f - 90.0f) * (PI_F / 180.0f);
      int32_t px = gx + (int32_t)lrintf(cosf(a) * 32);
      int32_t py = gy + (int32_t)lrintf(sinf(a) * 32);
      fillCircle(fb, px, py, 2, (s < litSegs) ? C_GOLD_GLOW : C_BRASS_DEEP);
    }
    drawCenteredText(fb, compass.aligned ? "HALTEN" : "DREHEN", gx, 157, compass.aligned ? C_EMERALD : C_PARCHMENT, 1);
  }

  void renderGearMaze(uint16_t *fb) const {
    drawSteampunkBg(fb);
    drawBackPill(fb);

    int32_t cx = 160, cy = 92;

    // Top 3 brass pin tumbler indicator
    fillRoundRect(fb, 114, 5, 92, 16, 4, C_IRON_DARK);
    drawRoundRect(fb, 114, 5, 92, 16, 4, C_COPPER);
    for (int i = 0; i < 3; i++) {
      fillRoundRect(fb, 126 + i * 26, 9, 16, 8, 2, i < gears.pinsDropped ? C_EMERALD : C_BRASS_DARK);
    }

    // Outer & inner toothed brass gear rings with cutaway gaps
    auto drawMazeRing = [&](int32_t r, float gapDeg, uint16_t col, uint16_t toothCol, bool frozen) {
      int32_t steps = 72;
      for (int i = 0; i < steps; i++) {
        float deg = i * (360.0f / steps);
        if (fabsf(angleDiffDeg(deg, gapDeg)) <= 26.0f) continue;
        float a = deg * (PI_F / 180.0f);
        int32_t px = cx + (int32_t)lrintf(cosf(a) * r);
        int32_t py = cy + (int32_t)lrintf(sinf(a) * r);
        fillCircle(fb, px, py, 3, frozen ? C_CYAN : col);
        if ((i % 3) == 0) {
          int32_t tx = cx + (int32_t)lrintf(cosf(a) * (r + 5));
          int32_t ty = cy + (int32_t)lrintf(sinf(a) * (r + 5));
          fillCircle(fb, tx, ty, 2, toothCol);
        }
      }
    };

    fillCircle(fb, cx, cy, 67, rgb565(0x18, 0x16, 0x15));
    drawCircle(fb, cx, cy, 67, C_BRASS_DEEP, 2);
    drawMazeRing(46, gears.outerDeg, C_BRASS, C_BRASS_HI, gears.freezeOuter);
    drawMazeRing(30, gears.innerDeg, C_COPPER, C_COPPER_HI, gears.revInner);

    // Central ornate keyhole cylinder
    drawKeyhole(fb, cx, cy, 16, gears.pinFlash > 0.1f ? C_EMERALD : C_GOLD_GLOW, gears.solved || gears.pinFlash > 0.1f);

    // Glowing silver-gold key sphere
    int32_t bx = cx + (int32_t)lrintf(gears.ballX);
    int32_t by = cy + (int32_t)lrintf(gears.ballY);
    fillCircle(fb, bx, by, 7, C_GOLD_GLOW, 65);
    fillCircle(fb, bx, by, 5, rgb565(0xC8, 0xD2, 0xDF));
    fillCircle(fb, bx - 1, by - 1, 2, C_WHITE);

    // Left / Right tactile copper touch levers
    auto drawLever = [&](int32_t x, const char *label, bool active, uint16_t actCol) {
      fillRoundRect(fb, x, 46, 52, 86, 8, active ? actCol : rgb565(0x3B, 0x26, 0x18));
      drawRoundRect(fb, x, 46, 52, 86, 8, active ? C_GOLD_GLOW : C_COPPER_HI);
      fillCircle(fb, x + 26, 78, 12, active ? C_GOLD_GLOW : C_COPPER);
      drawCircle(fb, x + 26, 78, 12, C_COPPER_DARK, 2);
      drawCenteredText(fb, label, x + 26, 108, C_WHITE, 1);
    };
    drawLever(6, "HALT", gears.freezeOuter, C_CYAN_DARK);
    drawLever(262, "RUECK", gears.revInner, C_BRASS_DARK);
  }

  void renderRuneCipher(uint16_t *fb) const {
    drawBasaltBg(fb);
    drawBackPill(fb);

    // Diagonal golden hologram light sweep driven by gyroscope tilt!
    int32_t sx0 = (int32_t)cipher.shimmerX;
    for (int32_t y = 0; y < H; y++) {
      int32_t bandX = sx0 + (y - H / 2) / 2;
      drawHLine(fb, bandX - 24, bandX + 24, y, C_GOLD_GLOW, (uint8_t)(12 + cipher.holoReveal * 28));
    }

    drawCenteredText(fb, cipher.holoReveal > 0.35f ? "RUNEN SICHTBAR!" : "NEIGEN = HINWEIS", 160, 11,
                     cipher.holoReveal > 0.35f ? C_GOLD_GLOW : C_PARCHMENT, 1);

    // Sun Gem (left entry)
    fillCircle(fb, 34, 64, 20, C_AMBER, 70);
    fillCircle(fb, 34, 64, 15, C_GOLD_GLOW);
    drawCircle(fb, 34, 64, 15, C_BRASS_DEEP, 2);
    drawRune(fb, 0, 34, 64, 9, C_WOOD_DARK);
    drawThickLine(fb, 49, 64, 64, 64, 2, C_GOLD_GLOW);

    // Emerald Chest Seal (right exit)
    fillCircle(fb, 286, 112, 20, cipher.solved ? C_EMERALD : C_EMERALD_DARK, 90);
    drawKeyhole(fb, 286, 112, 16, C_EMERALD, cipher.solved);
    drawThickLine(fb, 256, 112, 270, 112, 2, cipher.solved ? C_EMERALD : C_BRASS_DARK);

    // 4x2 Stone-and-Brass Tile Grid (x0=64, y0=40, tile=48)
    for (int r = 0; r < RuneCipherState::ROWS; r++) {
      for (int c = 0; c < RuneCipherState::COLS; c++) {
        int idx = r * RuneCipherState::COLS + c;
        int32_t tx = 64 + c * 48;
        int32_t ty = 40 + r * 48;
        int32_t mcx = tx + 24, mcy = ty + 24;
        bool pwr = cipher.powered[idx];

        fillRoundRect(fb, tx + 2, ty + 2, 44, 44, 5, rgb565(0x16, 0x1A, 0x20));
        drawRoundRect(fb, tx + 2, ty + 2, 44, 44, 5, pwr ? C_CYAN : C_BRASS);

        // Hidden hologram target dots appear softly when tilting chest!
        if (cipher.holoReveal > 0.08f) {
          uint8_t ha = (uint8_t)(cipher.holoReveal * 190.0f);
          uint8_t solM = RuneCipherState::rotateMask(cipher.baseMask[idx], cipher.solRot[idx]);
          if (solM & 1) fillCircle(fb, mcx, ty + 9, 2, C_GOLD_GLOW, ha);
          if (solM & 2) fillCircle(fb, tx + 39, mcy, 2, C_GOLD_GLOW, ha);
          if (solM & 4) fillCircle(fb, mcx, ty + 39, 2, C_GOLD_GLOW, ha);
          if (solM & 8) fillCircle(fb, tx + 9, mcy, 2, C_GOLD_GLOW, ha);
        }

        // Active carved energy channels
        uint8_t m = cipher.tileMask(idx);
        uint16_t lineCol = pwr ? C_CYAN : rgb565(0x3A, 0x4E, 0x5E);
        if (pwr) fillCircle(fb, mcx, mcy, 7, C_CYAN, 75);
        if (m & 1) drawThickLine(fb, mcx, mcy, mcx, ty + 4, 2, lineCol);
        if (m & 2) drawThickLine(fb, mcx, mcy, tx + 44, mcy, 2, lineCol);
        if (m & 4) drawThickLine(fb, mcx, mcy, mcx, ty + 44, 2, lineCol);
        if (m & 8) drawThickLine(fb, mcx, mcy, tx + 4, mcy, 2, lineCol);
        fillCircle(fb, mcx, mcy, 4, pwr ? C_WHITE : C_BRASS);
      }
    }

    drawCenteredText(fb, "TIPPEN = DREHEN", 160, 148, C_PARCHMENT, 1);
  }

  void renderAlchemyScale(uint16_t *fb) const {
    drawWoodBg(fb, rgb565(0x3B, 0x26, 0x16), rgb565(0x1E, 0x12, 0x0A), rgb565(0x52, 0x35, 0x1F), false);
    drawBackPill(fb);

    drawCenteredText(fb, "HALTEN + NEIGEN", 160, 8, C_PARCHMENT, 1);

    // Balance beam scale (pivot well below top label)
    int32_t px = 160, py = 36;
    bool bal = alchemy.isBalanced();
    fillCircle(fb, px, py + 10, 16, bal ? C_EMERALD : C_BRASS_DARK, 45);
    fillRoundRect(fb, 142, 48, 36, 5, 2, C_BRASS_DARK);
    drawVLine(fb, px, 26, 48, C_BRASS_HI);

    float ba = alchemy.beamDeg * (PI_F / 180.0f);
    int32_t lx = px - (int32_t)lrintf(cosf(ba) * 74);
    int32_t ly = py - (int32_t)lrintf(sinf(ba) * 74);
    int32_t rx = px + (int32_t)lrintf(cosf(ba) * 74);
    int32_t ry = py + (int32_t)lrintf(sinf(ba) * 74);
    drawThickLine(fb, lx, ly, rx, ry, 2, bal ? C_EMERALD : C_BRASS_HI);
    fillCircle(fb, px, py, 6, C_GOLD_GLOW);
    fillCircle(fb, lx, ly, 4, C_RUBY);
    fillCircle(fb, rx, ry, 4, C_SAPPHIRE);

    // Center level progress bar (hold balanced 1.5s)
    fillRoundRect(fb, 110, 56, 100, 8, 3, rgb565(0x12, 0x16, 0x1D));
    drawRoundRect(fb, 110, 56, 100, 8, 3, bal ? C_EMERALD : C_BRASS);
    if (alchemy.holdBalanced > 0.01f) {
      fillRoundRect(fb, 112, 58, (int32_t)(alchemy.holdBalanced * 96), 4, 2, C_EMERALD);
    }

    // 3 Glass Potion Flasks (Ruby, Emerald, Sapphire)
    static const int32_t fcx[3] = { 72, 160, 248 };
    static const uint16_t fcol[3] = { C_RUBY, C_EMERALD, C_SAPPHIRE };
    static const uint16_t fdark[3] = { C_RUBY_DARK, C_EMERALD_DARK, C_SAPPH_DARK };
    static const char *fnames[3] = { "RUBIN", "SMARAGD", "SAPHIR" };

    // Pouring stream arc connecting flask nozzles cleanly above caps
    if (alchemy.pourFrom >= 0 && alchemy.pourTo >= 0) {
      int32_t sx = fcx[alchemy.pourFrom], ex = fcx[alchemy.pourTo];
      int32_t midX = (sx + ex) / 2;
      drawThickLine(fb, sx, 76, midX, 68, 2, fcol[alchemy.pourFrom]);
      drawThickLine(fb, midX, 68, ex, 82, 2, fcol[alchemy.pourFrom]);
      drawSparkle(fb, midX, 68, 4, C_WHITE, 220);
    }

    for (int i = 0; i < 3; i++) {
      int32_t fx = fcx[i];
      bool active = (alchemy.activeValve == i);
      // Valve cap (touch & hold target)
      fillRoundRect(fb, fx - 12, 76, 24, 10, 3, active ? C_GOLD_GLOW : C_BRASS);
      drawRoundRect(fb, fx - 12, 76, 24, 10, 3, C_BRASS_DEEP);

      // Flask neck + bulbous glass body
      fillRoundRect(fb, fx - 10, 86, 20, 12, 2, rgb565(0x1E, 0x24, 0x2D));
      drawRoundRect(fb, fx - 10, 86, 20, 12, 2, C_BRASS_HI);

      int32_t by = 123, br = 27;
      fillCircle(fb, fx, by, br, rgb565(0x16, 0x1A, 0x22));
      int32_t fillTop = by + br - (int32_t)(alchemy.levels[i] * (br * 2));
      for (int32_t yy = clampI32(fillTop, by - br + 2, by + br); yy <= by + br - 2; yy++) {
        int32_t dy = yy - by;
        int32_t span = (int32_t)sqrtf((float)(br * br - dy * dy)) - 2;
        if (span > 0) {
          uint16_t lc = (yy < fillTop + 3) ? brighten565(fcol[i], 100) : ((yy > by + 10) ? fdark[i] : fcol[i]);
          drawHLine(fb, fx - span, fx + span, yy, lc);
        }
      }
      // Subtle glowing bubbles inside liquid
      fillCircle(fb, fx - 6, by + 14, 2, brighten565(fcol[i], 120), 170);
      fillCircle(fb, fx + 8, by + 18, 1, C_WHITE, 160);
      // Target 50% marker line on Emerald flask
      if (i == 1) {
        drawHLine(fb, fx - br - 3, fx + br + 3, by, C_GOLD_GLOW);
      }
      drawCircle(fb, fx, by, br, active ? C_GOLD_GLOW : rgb565(0xA8, 0xBC, 0xCF), 2);
      drawLine(fb, fx - 15, by - 14, fx - 9, by - 20, C_WHITE, 190);
      drawCenteredText(fb, fnames[i], fx, 156, active ? C_GOLD_GLOW : C_PARCHMENT, 1);
    }
  }

  void renderVaultUnlocked(uint16_t *fb) const {
    drawWoodBg(fb, C_WOOD_HI, C_WOOD_DARK, C_BRASS, false);

    // Radiant golden sunbeams bursting from open chest
    int32_t cx = 160, cy = 74;
    for (int i = 0; i < 12; i++) {
      float a = i * (PI_F / 6.0f) + animTime * 0.4f;
      int32_t tx = cx + (int32_t)lrintf(cosf(a) * 140);
      int32_t ty = cy + (int32_t)lrintf(sinf(a) * 140);
      drawThickLine(fb, cx, cy, tx, ty, 3, C_GOLD_GLOW, 38);
    }

    // Golden Crown icon in center
    fillRect(fb, cx - 26, 62, 52, 24, C_GOLD_GLOW);
    fillTriangle(fb, cx - 26, 62, cx - 26, 40, cx - 10, 62, C_GOLD_GLOW);
    fillTriangle(fb, cx - 12, 62, cx, 34, cx + 12, 62, C_GOLD_GLOW);
    fillTriangle(fb, cx + 10, 62, cx + 26, 40, cx + 26, 62, C_GOLD_GLOW);
    drawJewel(fb, cx, 74, 6, C_RUBY, C_RUBY_DARK, true);
    drawJewel(fb, cx - 16, 74, 4, C_EMERALD, C_EMERALD_DARK, true);
    drawJewel(fb, cx + 16, 74, 4, C_SAPPHIRE, C_SAPPH_DARK, true);

    drawCenteredText(fb, "SCHATZ OFFEN!", cx, 10, C_GOLD_GLOW, 2);

    // Crisp dark pill behind elapsed solve time so it pops over sunbeams
    char tbuf[24];
    snprintf(tbuf, sizeof(tbuf), "ZEIT: %02u:%02u", (unsigned)(finalTimeSec / 60), (unsigned)(finalTimeSec % 60));
    fillRoundRect(fb, cx - 42, 96, 84, 17, 4, rgb565(0x14, 0x0E, 0x09), 215);
    drawRoundRect(fb, cx - 42, 96, 84, 17, 4, C_BRASS_HI);
    drawCenteredText(fb, tbuf, cx, 101, C_WHITE, 1);

    // Gleaming gold coins flanking the replay button
    fillCircle(fb, 54, 146, 11, C_BRASS); drawCircle(fb, 54, 146, 11, C_GOLD_GLOW, 1);
    fillCircle(fb, 70, 150, 9, C_GOLD_GLOW); drawCircle(fb, 70, 150, 9, C_BRASS_DEEP, 1);
    fillCircle(fb, 266, 146, 11, C_BRASS); drawCircle(fb, 266, 146, 11, C_GOLD_GLOW, 1);
    fillCircle(fb, 250, 150, 9, C_GOLD_GLOW); drawCircle(fb, 250, 150, 9, C_BRASS_DEEP, 1);

    // Sparkles
    drawSparkle(fb, 54, 48, 8, C_GOLD_GLOW, 230);
    drawSparkle(fb, 266, 52, 7, C_EMERALD, 220);
    drawSparkle(fb, 76, 108, 6, C_CYAN, 210);
    drawSparkle(fb, 244, 104, 6, C_GOLD_GLOW, 220);

    // Replay button
    fillRoundRect(fb, 94, 126, 132, 32, 6, C_EMERALD_DARK);
    drawRoundRect(fb, 94, 126, 132, 32, 6, C_GOLD_GLOW);
    drawCenteredText(fb, "NOCHMAL SPIELEN", cx, 139, C_WHITE, 1);
  }
};

} // namespace chest_logic
