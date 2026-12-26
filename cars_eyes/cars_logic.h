#pragma once

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace cars_logic {

static constexpr int16_t LANDSCAPE_W = 320;
static constexpr int16_t LANDSCAPE_H = 172;
static constexpr int32_t PIXEL_COUNT = (int32_t)LANDSCAPE_W * LANDSCAPE_H;

// ─── RGB565 & Blending Helpers ──────────────────────────────────────────────
static inline constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

static inline uint8_t r565(uint16_t c) {
  uint8_t r = (uint8_t)((c >> 11) & 0x1F);
  return (uint8_t)((r << 3) | (r >> 2));
}

static inline uint8_t g565(uint16_t c) {
  uint8_t g = (uint8_t)((c >> 5) & 0x3F);
  return (uint8_t)((g << 2) | (g >> 4));
}

static inline uint8_t b565(uint16_t c) {
  uint8_t b = (uint8_t)(c & 0x1F);
  return (uint8_t)((b << 3) | (b >> 2));
}

// Fast integer blend: alpha in [0, 255], returns dst*(255-a) + src*a
static inline uint16_t blend565(uint16_t dst, uint16_t src, uint8_t alpha) {
  if (alpha == 0) return dst;
  if (alpha >= 255) return src;
  uint32_t inv = 256 - alpha;
  uint32_t a   = alpha;
  uint32_t dr = (dst >> 11) & 0x1F, dg = (dst >> 5) & 0x3F, db = dst & 0x1F;
  uint32_t sr = (src >> 11) & 0x1F, sg = (src >> 5) & 0x3F, sb = src & 0x1F;
  uint32_t r = (dr * inv + sr * a) >> 8;
  uint32_t g = (dg * inv + sg * a) >> 8;
  uint32_t b = (db * inv + sb * a) >> 8;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline uint16_t scale565(uint16_t c, uint8_t mul255) {
  uint32_t m = mul255;
  uint32_t r = (((c >> 11) & 0x1F) * m) >> 8;
  uint32_t g = (((c >> 5) & 0x3F) * m) >> 8;
  uint32_t b = ((c & 0x1F) * m) >> 8;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline uint16_t brighten565(uint16_t c, uint8_t amt) {
  return blend565(c, 0xFFFF, amt);
}

static inline float clampF(float v, float lo, float hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

static inline int16_t clampInt16(int32_t v, int16_t lo, int16_t hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return (int16_t)v;
}

static inline int32_t clampI32(int32_t v, int32_t lo, int32_t hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

// Fast integer square root (no FPU needed on ESP32-C6)
static inline uint32_t isqrt32(uint32_t n) {
  uint32_t res = 0;
  uint32_t bit = 1u << 14; // sufficient for n <= ~2^16 (dx^2 + dy^2 in iris box)
  while (bit > n) bit >>= 2;
  while (bit != 0) {
    if (n >= res + bit) {
      n -= res + bit;
      res = (res >> 1) + bit;
    } else {
      res >>= 1;
    }
    bit >>= 2;
  }
  return res;
}

// Fast integer angle [0..255] mapping full 2*PI (max error < ~2 deg, zero float)
static inline uint8_t fastAtan2_256(int32_t y, int32_t x) {
  if (x == 0 && y == 0) return 0;
  int32_t absY = (y < 0) ? -y : y;
  int32_t angle; // 0..128 for 0..PI
  if (x >= 0) {
    int32_t denom = x + absY;
    angle = 32 - (32 * (x - absY)) / (denom ? denom : 1);
  } else {
    int32_t denom = absY - x;
    angle = 96 - (32 * (x + absY)) / (denom ? denom : 1);
  }
  if (y < 0) angle = 256 - angle;
  return (uint8_t)(angle & 0xFF);
}

// ─── Palettes (Eye Iris & Car Body Eyelids) ─────────────────────────────────
struct EyePalette {
  const char *name;
  uint16_t outerRing; // dark limbal ring
  uint16_t midIris;   // main vivid color
  uint16_t innerGlow; // bright inner ring / lower bounce
  uint16_t spiralCol; // dizzy spiral accent
};

static constexpr uint8_t EYE_COLOR_COUNT = 6;
static const EyePalette EYE_PALETTES[EYE_COLOR_COUNT] = {
  { "BLAU",   rgb565(0x0B, 0x3D, 0x8F), rgb565(0x16, 0x8C, 0xE8), rgb565(0x52, 0xC8, 0xFF), rgb565(0x0D, 0x4A, 0x9E) },
  { "GRUEN",  rgb565(0x09, 0x4A, 0x26), rgb565(0x1A, 0xAD, 0x52), rgb565(0x6D, 0xF0, 0x88), rgb565(0x0B, 0x5E, 0x2E) },
  { "AMBER",  rgb565(0x7A, 0x3A, 0x05), rgb565(0xE8, 0x8C, 0x10), rgb565(0xFF, 0xD2, 0x4C), rgb565(0x94, 0x47, 0x08) },
  { "ROT",    rgb565(0x6E, 0x0C, 0x0C), rgb565(0xDC, 0x26, 0x26), rgb565(0xFF, 0x7A, 0x59), rgb565(0x88, 0x12, 0x12) },
  { "VIOLETT",rgb565(0x3B, 0x0E, 0x75), rgb565(0x8B, 0x3D, 0xF5), rgb565(0xC7, 0x96, 0xFF), rgb565(0x4C, 0x15, 0x96) },
  { "CYAN",   rgb565(0x06, 0x4E, 0x5E), rgb565(0x0E, 0xB8, 0xC8), rgb565(0x7D, 0xF4, 0xFF), rgb565(0x0A, 0x62, 0x78) },
};

struct BodyPalette {
  const char *name;
  uint16_t base;      // main painted eyelid/frame color
  uint16_t highlight; // glossy upper sheen
  uint16_t shadow;    // lower crease / edge shadow
  uint16_t lipEdge;   // crisp dark lip right at the eyelid opening
};

static constexpr uint8_t BODY_COLOR_COUNT = 6;
static const BodyPalette BODY_PALETTES[BODY_COLOR_COUNT] = {
  { "ROT",     rgb565(0xD9, 0x21, 0x18), rgb565(0xF5, 0x51, 0x42), rgb565(0x9A, 0x12, 0x0D), rgb565(0x5A, 0x09, 0x07) },
  { "GELB",    rgb565(0xE8, 0xAE, 0x0C), rgb565(0xFF, 0xDC, 0x5C), rgb565(0xA6, 0x73, 0x06), rgb565(0x5E, 0x3F, 0x03) },
  { "BLAU",    rgb565(0x0E, 0x62, 0xCC), rgb565(0x3D, 0x9B, 0xFF), rgb565(0x08, 0x3D, 0x87), rgb565(0x04, 0x20, 0x4A) },
  { "GRUEN",   rgb565(0x16, 0x7A, 0x3A), rgb565(0x34, 0xB0, 0x5E), rgb565(0x0C, 0x4F, 0x24), rgb565(0x06, 0x2B, 0x14) },
  { "SCHWARZ", rgb565(0x2B, 0x31, 0x3A), rgb565(0x54, 0x5D, 0x6B), rgb565(0x16, 0x19, 0x1E), rgb565(0x0A, 0x0C, 0x0F) },
  { "WEISS",   rgb565(0xE6, 0xEA, 0xF0), rgb565(0xFF, 0xFF, 0xFF), rgb565(0xB4, 0xBE, 0xCC), rgb565(0x6D, 0x77, 0x87) },
};

// ─── Moods & Expression Enum ────────────────────────────────────────────────
enum Mood : uint8_t {
  MOOD_AUTO = 0,  // natural idle + IMU turbo/dizzy/rollover reactions
  MOOD_TURBO,     // locked determined turbo squint
  MOOD_HAPPY,     // smiling lower cheeks
  MOOD_SLEEPY,    // heavy relaxed lids
  MOOD_SURPRISED, // wide startled eyes & big pupils
  MOOD_DIZZY,     // spinning spiral eyes
  MOOD_COUNT
};

static inline const char *moodLabel(Mood m) {
  switch (m) {
    case MOOD_AUTO:      return "AUTO";
    case MOOD_TURBO:     return "TURBO";
    case MOOD_HAPPY:     return "FROH";
    case MOOD_SLEEPY:    return "MUEDE";
    case MOOD_SURPRISED: return "STAUNEN";
    case MOOD_DIZZY:     return "SCHWINDEL";
    default:             return "AUTO";
  }
}

// ─── Verified Landscape Touch Mapping (Waveshare ESP32-C6-Touch-LCD-1.47) ───
// Verified portrait (rotation=0): px = 171 - rx, py = ry (USB-C at bottom)
// rotation=1 (MX|MV): USB-C exits RIGHT -> tx = ry,       ty = rx
// rotation=3 (MY|MV): USB-C exits LEFT  -> tx = 319 - ry, ty = 171 - rx
static inline void mapTouchToLandscape(uint16_t rx, uint16_t ry, uint8_t rotation, int16_t &tx, int16_t &ty) {
  if (rotation == 3) {
    tx = clampInt16((int32_t)(LANDSCAPE_W - 1) - (int32_t)ry, 0, LANDSCAPE_W - 1);
    ty = clampInt16((int32_t)(LANDSCAPE_H - 1) - (int32_t)rx, 0, LANDSCAPE_H - 1);
  } else {
    tx = clampInt16((int32_t)ry, 0, LANDSCAPE_W - 1);
    ty = clampInt16((int32_t)rx, 0, LANDSCAPE_H - 1);
  }
}

static inline bool isRawTouchValid(uint16_t rx, uint16_t ry) {
  return rx <= 240 && ry <= 400;
}

// ─── Touch / IMU Input Frame ────────────────────────────────────────────────
struct SensorInput {
  uint32_t nowMs = 0;

  // Touch events
  bool touching     = false;
  bool wasTap       = false;
  bool longPress    = false;
  bool swipeLeft    = false;
  bool swipeRight   = false;
  bool swipeUp      = false;
  bool swipeDown    = false;
  int16_t tx        = 160;
  int16_t ty        = 86;

  // QMI8658 IMU (raw accel in g, +Z out of screen when resting flat)
  bool imuOk        = false;
  float ax          = 0.0f;
  float ay          = 0.0f;
  float az          = 1.0f;

  // Physical BOOT button
  bool bootShort    = false;
  bool bootLong     = false;
};

// ─── Render Pose Snapshot (Passed Directly to Renderer) ─────────────────────
struct EyePose {
  float gazeX        = 0.0f; // [-32 .. +32] px
  float gazeY        = 0.0f; // [-20 .. +20] px
  float leftUpper    = 0.0f; // -0.25 (wide) .. 1.0 (closed)
  float rightUpper   = 0.0f;
  float leftLower    = 0.0f; // 0.0 (open) .. 1.0 (closed)
  float rightLower   = 0.0f;
  float browTilt     = 0.0f; // +1.0 = fierce inward V (turbo), -1.0 = worried/surprised
  float pupilScale   = 1.0f; // 0.72..1.35
  float dizzyBlend   = 0.0f; // 0.0 = normal iris, 1.0 = spinning spirals
  float spiralPhase  = 0.0f; // radians-ish continuous phase
  float reflShift    = 0.0f; // subtle reflection shimmer offset (px)
  float shakeX       = 0.0f; // bump/startled shake offset
  float shakeY       = 0.0f;
  float impactFlash  = 0.0f; // 0..1 corner sparkle intensity
  float turboGlint   = 0.0f; // 0..1 speed glint highlight
  float happyCurve   = 0.0f; // 0..1 upward smile curve on lower lid
  uint8_t eyeColor   = 0;
  uint8_t bodyColor  = 0;
  char osdText[24]   = {0};
  uint8_t osdAlpha   = 0;    // 0..255
};

// ─── Main Simulation & State Machine ────────────────────────────────────────
class CarsEyesController {
public:
  // Configurable board rotation (1 = USB-C right, 3 = USB-C left)
  uint8_t rotation = 1;
  bool invertSteerX = false;
  bool invertSteerY = false;

  // Persistent visual selections
  Mood mood = MOOD_AUTO;
  uint8_t eyeColor = 0;
  uint8_t bodyColor = 0;

  // IMU calibration baseline (neutral windshield angle)
  bool calibrated = false;
  float baseAx = 0.0f;
  float baseAy = 0.0f;
  float baseAz = 1.0f;
  float smoothAx = 0.0f;
  float smoothAy = 0.0f;
  float smoothAz = 1.0f;

  // Current animated pose (smoothed every tick)
  EyePose pose;

  // Active reaction timers
  uint32_t blinkStartMs = 0;
  uint32_t blinkDurMs = 0;
  bool blinkActive = false;
  bool doubleBlinkPending = false;
  uint32_t nextBlinkMs = 2400;

  uint32_t winkStartMs = 0;
  uint32_t winkDurMs = 460;
  int8_t winkSide = 0; // -1 = left eye, +1 = right eye, 0 = none

  uint32_t dizzyUntilMs = 0;
  uint32_t startledUntilMs = 0;
  uint32_t turboUntilMs = 0;
  uint32_t lastImpactMs = 0;
  uint32_t rolloverStartMs = 0;
  bool isRolledOver = false;
  float surgeAccum = 0.0f;

  // Idle look-around saccade target (used when car/board is still)
  float idleTargetX = 0.0f;
  float idleTargetY = 0.0f;
  uint32_t nextSaccadeMs = 1500;
  uint32_t rngState = 0xC0A5E1E5u;

  // Fading OSD notification badge
  char osdMsg[24] = {0};
  uint32_t osdUntilMs = 0;

  // Internal frame bookkeeping
  uint32_t lastUpdateMs = 0;
  bool hasLastUpdate = false;
  float spiralPhase = 0.0f;
  float impactFlash = 0.0f;
  float shakeTime = 0.0f;

  void reset(uint32_t nowMs = 0) {
    calibrated = false;
    baseAx = 0.0f; baseAy = 0.0f; baseAz = 1.0f;
    smoothAx = 0.0f; smoothAy = 0.0f; smoothAz = 1.0f;
    mood = MOOD_AUTO;
    blinkActive = false;
    doubleBlinkPending = false;
    winkSide = 0;
    dizzyUntilMs = 0;
    startledUntilMs = 0;
    turboUntilMs = 0;
    lastImpactMs = 0;
    rolloverStartMs = 0;
    isRolledOver = false;
    surgeAccum = 0.0f;
    idleTargetX = 0.0f;
    idleTargetY = 0.0f;
    nextBlinkMs = nowMs + 2200;
    nextSaccadeMs = nowMs + 1600;
    lastUpdateMs = nowMs;
    hasLastUpdate = true;
    osdMsg[0] = '\0';
    osdUntilMs = 0;
    pose = EyePose{};
  }

  void calibrateNow(float ax, float ay, float az, uint32_t nowMs, bool showMsg = true) {
    float mag = sqrtf(ax * ax + ay * ay + az * az);
    if (mag < 0.25f) {
      baseAx = 0.0f; baseAy = 0.0f; baseAz = 1.0f;
    } else {
      baseAx = ax / mag;
      baseAy = ay / mag;
      baseAz = az / mag;
    }
    smoothAx = ax;
    smoothAy = ay;
    smoothAz = az;
    calibrated = true;
    if (showMsg) showOsd("IMU GENULLT", nowMs, 1500);
  }

  void triggerBlink(uint32_t nowMs, bool dbl = false) {
    blinkActive = true;
    blinkStartMs = nowMs;
    blinkDurMs = 210;
    doubleBlinkPending = dbl;
    nextBlinkMs = nowMs + 2800 + (nextRand() % 2600);
  }

  void triggerWink(int8_t side, uint32_t nowMs) {
    winkSide = (side < 0) ? -1 : 1;
    winkStartMs = nowMs;
    winkDurMs = 520;
    nextBlinkMs = nowMs + 2000;
  }

  void triggerDizzy(uint32_t nowMs, uint32_t durationMs = 2600) {
    dizzyUntilMs = nowMs + durationMs;
    startledUntilMs = nowMs + 420;
    impactFlash = 1.0f;
    shakeTime = 0.45f;
    lastImpactMs = nowMs;
  }

  void cycleEyeColor(int dir, uint32_t nowMs) {
    int idx = (int)eyeColor + dir;
    while (idx < 0) idx += EYE_COLOR_COUNT;
    eyeColor = (uint8_t)(idx % EYE_COLOR_COUNT);
    char buf[24];
    snprintf(buf, sizeof(buf), "AUGE: %s", EYE_PALETTES[eyeColor].name);
    showOsd(buf, nowMs, 1600);
  }

  void cycleBodyColor(uint32_t nowMs) {
    bodyColor = (uint8_t)((bodyColor + 1) % BODY_COLOR_COUNT);
    char buf[24];
    snprintf(buf, sizeof(buf), "LACK: %s", BODY_PALETTES[bodyColor].name);
    showOsd(buf, nowMs, 1600);
  }

  void cycleMood(int dir, uint32_t nowMs) {
    int idx = (int)mood + dir;
    while (idx < 0) idx += MOOD_COUNT;
    mood = (Mood)(idx % MOOD_COUNT);
    char buf[24];
    snprintf(buf, sizeof(buf), "MODUS: %s", moodLabel(mood));
    showOsd(buf, nowMs, 1600);
  }

  void showOsd(const char *msg, uint32_t nowMs, uint32_t durationMs = 1500) {
    if (!msg) return;
    size_t n = strlen(msg);
    if (n >= sizeof(osdMsg)) n = sizeof(osdMsg) - 1;
    memcpy(osdMsg, msg, n);
    osdMsg[n] = '\0';
    osdUntilMs = nowMs + durationMs;
  }

  const EyePose &update(const SensorInput &in) {
    uint32_t now = in.nowMs;
    float dt = 0.025f;
    if (hasLastUpdate) {
      uint32_t diff = now - lastUpdateMs;
      dt = clampF(diff * 0.001f, 0.001f, 0.12f);
    }
    lastUpdateMs = now;
    hasLastUpdate = true;

    // 1. Hardware BOOT button
    if (in.bootShort) {
      if (in.imuOk) calibrateNow(in.ax, in.ay, in.az, now, true);
      else showOsd("KEIN IMU", now, 1200);
    }
    if (in.bootLong) {
      cycleBodyColor(now);
    }

    // 2. Touch interactions (wink / blink / color / mood)
    if (in.swipeRight) {
      cycleEyeColor(1, now);
    } else if (in.swipeLeft) {
      cycleEyeColor(-1, now);
    } else if (in.swipeUp) {
      cycleMood(1, now);
    } else if (in.swipeDown) {
      cycleMood(-1, now);
    } else if (in.longPress) {
      cycleEyeColor(1, now);
    } else if (in.wasTap) {
      if (in.tx < 118) {
        triggerWink(-1, now);
      } else if (in.tx > 202) {
        triggerWink(1, now);
      } else {
        // Center bridge tap: blink (or wake from dizzy early!)
        if (now < dizzyUntilMs) {
          dizzyUntilMs = 0;
          triggerBlink(now, true);
        } else {
          triggerBlink(now, (nextRand() % 3) == 0);
        }
      }
    }

    // 3. IMU filtering, steering, turbo squint, bump/crash & rollover
    float steerX = 0.0f;
    float steerY = 0.0f;
    float rawTiltX = 0.0f;
    bool imuSteerActive = false;

    if (in.imuOk) {
      if (!calibrated) {
        calibrateNow(in.ax, in.ay, in.az, now, false);
      }

      // Exponential smoothing for pupil tracking
      float alpha = clampF(dt * 12.0f, 0.08f, 0.55f);
      smoothAx += (in.ax - smoothAx) * alpha;
      smoothAy += (in.ay - smoothAy) * alpha;
      smoothAz += (in.az - smoothAz) * alpha;

      // Delta relative to neutral mounting angle
      float dAx = smoothAx - baseAx;
      float dAy = smoothAy - baseAy;
      float dAz = smoothAz - baseAz;

      // Verified Waveshare ESP32-C6-Touch-LCD-1.47 landscape mapping:
      // rotation=1 (USB-C right): +lx = +py (ay), +ly = -px (-ax)
      //   tilting right (+lx down) makes ay < 0 -> steerX = -dAy
      //   tilting bottom (+ly down) makes ax > 0 -> steerY = +dAx
      // rotation=3 (USB-C left): opposite signs
      float rotSign = (rotation == 3) ? -1.0f : 1.0f;
      float sx = -dAy * rotSign;
      float sy =  dAx * rotSign;
      if (invertSteerX) sx = -sx;
      if (invertSteerY) sy = -sy;

      rawTiltX = sx;
      // Deadband prevents jitter while parked
      if (fabsf(sx) > 0.05f || fabsf(sy) > 0.05f) {
        imuSteerActive = true;
      }
      steerX = clampF(sx * 48.0f, -30.0f, 30.0f);
      steerY = clampF(sy * 32.0f, -19.0f, 19.0f);

      // Instant magnitude for bump/crash/rollover detection
      float mag = sqrtf(in.ax * in.ax + in.ay * in.ay + in.az * in.az);
      float linMag = sqrtf(dAx * dAx + dAy * dAy + dAz * dAz);

      // Rollover detection: car flipped upside down relative to baseline gravity
      float dotBase = (in.ax * baseAx + in.ay * baseAy + in.az * baseAz);
      float magSafe = (mag > 0.01f) ? mag : 1.0f;
      float cosTilt = dotBase / magSafe;
      if (cosTilt < -0.35f) {
        if (rolloverStartMs == 0) rolloverStartMs = now;
        if (now - rolloverStartMs >= 200) {
          isRolledOver = true;
          dizzyUntilMs = now + 1800;
          impactFlash = clampF(impactFlash + dt * 3.0f, 0.0f, 1.0f);
        }
      } else {
        rolloverStartMs = 0;
        isRolledOver = false;
      }

      // Bump / crash impact detection (spike above ~1.85g or drop free-fall < 0.35g)
      if ((mag > 1.85f || mag < 0.35f) && (now - lastImpactMs > 650)) {
        triggerDizzy(now, 2400);
      } else if (linMag > 0.32f && mag <= 1.85f && !isRolledOver) {
        // Sustained strong acceleration or hard cornering -> turbo squint!
        surgeAccum = clampF(surgeAccum + dt * 2.5f, 0.0f, 1.0f);
        if (surgeAccum > 0.38f) {
          turboUntilMs = now + 1100;
        }
      } else {
        surgeAccum = clampF(surgeAccum - dt * 1.4f, 0.0f, 1.0f);
      }
    }

    // 4. Natural idle glances (saccades) when stationary
    if (!imuSteerActive) {
      if (now >= nextSaccadeMs) {
        uint32_t r = nextRand();
        if ((r % 5) == 0) {
          // Return straight ahead frequently
          idleTargetX = 0.0f;
          idleTargetY = 0.0f;
        } else {
          idleTargetX = (float)((int)(r % 41) - 20);        // [-20..20]
          idleTargetY = (float)((int)((r >> 8) % 19) - 9);  // [-9..9]
        }
        nextSaccadeMs = now + 1400 + ((r >> 16) % 2400);
      }
    }

    // 5. Auto blinking (disabled while dizzy/sleeping closed)
    if (mood != MOOD_DIZZY && !isRolledOver && !blinkActive && winkSide == 0 && now >= nextBlinkMs) {
      bool dbl = (nextRand() % 5) == 0;
      triggerBlink(now, dbl);
    }

    float blinkAmount = 0.0f;
    if (blinkActive) {
      uint32_t elapsed = now - blinkStartMs;
      if (elapsed >= blinkDurMs) {
        blinkActive = false;
        if (doubleBlinkPending) {
          doubleBlinkPending = false;
          blinkActive = true;
          blinkStartMs = now + 70; // brief pause before 2nd blink
          blinkDurMs = 190;
        }
      } else if (now >= blinkStartMs) {
        float t = (float)elapsed / (float)blinkDurMs;
        // Fast close (0..0.38), short hold (0.38..0.52), smooth open (0.52..1.0)
        if (t < 0.38f)      blinkAmount = t / 0.38f;
        else if (t < 0.52f) blinkAmount = 1.0f;
        else                blinkAmount = 1.0f - (t - 0.52f) / 0.48f;
        blinkAmount = blinkAmount * blinkAmount * (3.0f - 2.0f * blinkAmount); // smoothstep
      }
    }

    // 6. Wink envelope
    float winkL = 0.0f, winkR = 0.0f;
    if (winkSide != 0) {
      uint32_t elapsed = now - winkStartMs;
      if (elapsed >= winkDurMs) {
        winkSide = 0;
      } else {
        float t = (float)elapsed / (float)winkDurMs;
        float w = 0.0f;
        if (t < 0.20f)      w = t / 0.20f;
        else if (t < 0.68f) w = 1.0f;
        else                w = 1.0f - (t - 0.68f) / 0.32f;
        w = w * w * (3.0f - 2.0f * w);
        if (winkSide < 0) winkL = w;
        else              winkR = w;
      }
    }

    // 7. Resolve active expression targets
    bool activeDizzy = (mood == MOOD_DIZZY) || isRolledOver || (now < dizzyUntilMs);
    bool activeStartled = !activeDizzy && (mood == MOOD_SURPRISED || now < startledUntilMs);
    bool activeTurbo = !activeDizzy && !activeStartled &&
                       (mood == MOOD_TURBO || (mood == MOOD_AUTO && now < turboUntilMs));
    bool activeHappy = !activeDizzy && (mood == MOOD_HAPPY);
    bool activeSleepy = !activeDizzy && (mood == MOOD_SLEEPY);

    float tgtGazeX = imuSteerActive ? steerX : idleTargetX;
    float tgtGazeY = imuSteerActive ? steerY : idleTargetY;
    float tgtUpper = 0.0f;
    float tgtLower = 0.0f;
    float tgtBrow  = 0.14f; // subtle charismatic Cars brow angle even in normal state
    float tgtPupil = 1.0f;
    float tgtDizzy = 0.0f;
    float tgtHappy = 0.0f;
    float tgtTurboGlint = 0.0f;

    if (activeDizzy) {
      tgtUpper = -0.10f;
      tgtLower = 0.06f;
      tgtBrow  = -0.25f;
      tgtDizzy = 1.0f;
      // Gentle swirling wobble on gaze while dizzy
      tgtGazeX = sinf(spiralPhase * 0.7f) * 8.0f;
      tgtGazeY = cosf(spiralPhase * 0.9f) * 5.0f;
    } else if (activeStartled) {
      tgtUpper = -0.22f;
      tgtLower = 0.0f;
      tgtBrow  = -0.55f;
      tgtPupil = 1.28f;
    } else if (activeTurbo) {
      tgtUpper = 0.34f;
      tgtLower = 0.24f;
      tgtBrow  = 0.92f;
      tgtPupil = 0.80f;
      tgtTurboGlint = 1.0f;
    } else if (activeHappy) {
      tgtUpper = 0.06f;
      tgtLower = 0.34f;
      tgtBrow  = -0.05f;
      tgtPupil = 1.06f;
      tgtHappy = 1.0f;
    } else if (activeSleepy) {
      tgtUpper = 0.50f + sinf(now * 0.002f) * 0.04f;
      tgtLower = 0.08f;
      tgtBrow  = 0.0f;
      tgtPupil = 0.90f;
      tgtGazeY += 6.0f;
    }

    // Smooth interpolation (snappy gaze, velvety eyelids)
    float kGaze  = clampF(dt * 11.0f, 0.05f, 0.6f);
    float kLid   = clampF(dt * 10.0f, 0.05f, 0.6f);
    float kDizzy = clampF(dt * 8.0f,  0.05f, 0.5f);

    pose.gazeX += (tgtGazeX - pose.gazeX) * kGaze;
    pose.gazeY += (tgtGazeY - pose.gazeY) * kGaze;
    pose.browTilt += (tgtBrow - pose.browTilt) * kLid;
    pose.pupilScale += (tgtPupil - pose.pupilScale) * kLid;
    pose.dizzyBlend += (tgtDizzy - pose.dizzyBlend) * kDizzy;
    pose.happyCurve += (tgtHappy - pose.happyCurve) * kLid;
    pose.turboGlint += (tgtTurboGlint - pose.turboGlint) * kLid;

    // Combine base expression lid with instant blink/wink overlays
    float baseU = pose.leftUpper;
    (void)baseU;
    float tgtUL = tgtUpper;
    float tgtUR = tgtUpper;
    float tgtLL = tgtLower;
    float tgtLR = tgtLower;

    // Cheeky subtle raise on opposite eye during wink
    if (winkL > 0.01f) {
      tgtUL = clampF(tgtUL + (1.0f - tgtUL) * winkL, -0.25f, 1.0f);
      tgtLL = clampF(tgtLL + 0.45f * winkL, 0.0f, 0.8f);
      tgtUR -= 0.08f * winkL;
    }
    if (winkR > 0.01f) {
      tgtUR = clampF(tgtUR + (1.0f - tgtUR) * winkR, -0.25f, 1.0f);
      tgtLR = clampF(tgtLR + 0.45f * winkR, 0.0f, 0.8f);
      tgtUL -= 0.08f * winkR;
    }

    // Track smoothed base lids separately from rapid blink override
    smoothUpperL_ += (tgtUL - smoothUpperL_) * kLid;
    smoothUpperR_ += (tgtUR - smoothUpperR_) * kLid;
    smoothLowerL_ += (tgtLL - smoothLowerL_) * kLid;
    smoothLowerR_ += (tgtLR - smoothLowerR_) * kLid;

    pose.leftUpper  = clampF(smoothUpperL_ + (1.0f - smoothUpperL_) * blinkAmount, -0.25f, 1.0f);
    pose.rightUpper = clampF(smoothUpperR_ + (1.0f - smoothUpperR_) * blinkAmount, -0.25f, 1.0f);
    pose.leftLower  = clampF(smoothLowerL_ + (0.28f - smoothLowerL_) * blinkAmount * 0.6f, 0.0f, 1.0f);
    pose.rightLower = clampF(smoothLowerR_ + (0.28f - smoothLowerR_) * blinkAmount * 0.6f, 0.0f, 1.0f);

    // 8. Continuous spiral & impact shake animations
    spiralPhase += dt * (activeDizzy ? 9.5f : 3.5f);
    if (spiralPhase > 628.318f) spiralPhase -= 628.318f;
    pose.spiralPhase = spiralPhase;

    if (impactFlash > 0.0f) {
      impactFlash = clampF(impactFlash - dt * 1.8f, 0.0f, 1.0f);
    }
    pose.impactFlash = impactFlash;

    if (shakeTime > 0.0f) {
      shakeTime = clampF(shakeTime - dt, 0.0f, 1.0f);
      float amp = shakeTime * 9.0f;
      pose.shakeX = sinf(now * 0.065f) * amp;
      pose.shakeY = cosf(now * 0.082f) * amp * 0.6f;
    } else if (activeStartled) {
      pose.shakeX = sinf(now * 0.09f) * 1.5f;
      pose.shakeY = cosf(now * 0.11f) * 1.0f;
    } else {
      pose.shakeX = 0.0f;
      pose.shakeY = 0.0f;
    }

    // Subtle glass reflection drift follows tilt + gentle breathing shimmer
    pose.reflShift = clampF(rawTiltX * 26.0f, -24.0f, 24.0f) + sinf(now * 0.0008f) * 4.0f;
    pose.eyeColor = eyeColor;
    pose.bodyColor = bodyColor;

    // 9. OSD pill fade
    if (now < osdUntilMs && osdMsg[0] != '\0') {
      uint32_t rem = osdUntilMs - now;
      pose.osdAlpha = (rem < 350) ? (uint8_t)((rem * 255) / 350) : 255;
      memcpy(pose.osdText, osdMsg, sizeof(pose.osdText));
    } else {
      pose.osdAlpha = 0;
      pose.osdText[0] = '\0';
    }

    return pose;
  }

private:
  float smoothUpperL_ = 0.0f;
  float smoothUpperR_ = 0.0f;
  float smoothLowerL_ = 0.0f;
  float smoothLowerR_ = 0.0f;

  uint32_t nextRand() {
    rngState ^= rngState << 13;
    rngState ^= rngState >> 17;
    rngState ^= rngState << 5;
    return rngState;
  }
};

// ─── Minimal Crisp 5x7 Uppercase Font for Fading OSD Pill ───────────────────
static inline void getGlyph5x7(char c, uint8_t out[7]) {
  static const uint8_t blank[7] = {0,0,0,0,0,0,0};
  if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
  switch (c) {
    case 'A': { const uint8_t g[7]={0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; memcpy(out,g,7); return; }
    case 'B': { const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; memcpy(out,g,7); return; }
    case 'C': { const uint8_t g[7]={0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}; memcpy(out,g,7); return; }
    case 'D': { const uint8_t g[7]={0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}; memcpy(out,g,7); return; }
    case 'E': { const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; memcpy(out,g,7); return; }
    case 'F': { const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; memcpy(out,g,7); return; }
    case 'G': { const uint8_t g[7]={0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}; memcpy(out,g,7); return; }
    case 'H': { const uint8_t g[7]={0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; memcpy(out,g,7); return; }
    case 'I': { const uint8_t g[7]={0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; memcpy(out,g,7); return; }
    case 'K': { const uint8_t g[7]={0x11,0x12,0x14,0x18,0x14,0x12,0x11}; memcpy(out,g,7); return; }
    case 'L': { const uint8_t g[7]={0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; memcpy(out,g,7); return; }
    case 'M': { const uint8_t g[7]={0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; memcpy(out,g,7); return; }
    case 'N': { const uint8_t g[7]={0x11,0x19,0x15,0x13,0x11,0x11,0x11}; memcpy(out,g,7); return; }
    case 'O': { const uint8_t g[7]={0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; memcpy(out,g,7); return; }
    case 'R': { const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; memcpy(out,g,7); return; }
    case 'S': { const uint8_t g[7]={0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; memcpy(out,g,7); return; }
    case 'T': { const uint8_t g[7]={0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; memcpy(out,g,7); return; }
    case 'U': { const uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; memcpy(out,g,7); return; }
    case 'V': { const uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x0A,0x04}; memcpy(out,g,7); return; }
    case 'W': { const uint8_t g[7]={0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; memcpy(out,g,7); return; }
    case 'Y': { const uint8_t g[7]={0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; memcpy(out,g,7); return; }
    case 'Z': { const uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; memcpy(out,g,7); return; }
    case ':': { const uint8_t g[7]={0x00,0x04,0x04,0x00,0x04,0x04,0x00}; memcpy(out,g,7); return; }
    case '-': { const uint8_t g[7]={0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; memcpy(out,g,7); return; }
    default:  memcpy(out, blank, 7); return;
  }
}

// ─── Hardware-Independent Pixar Cars RGB565 Framebuffer Renderer ────────────
// Renders directly into a 320x172 uint16_t RGB565 buffer (zero heap allocations).
static inline void renderCarsEyes(uint16_t *fb, const EyePose &pose) {
  if (!fb) return;

  const EyePalette &ep  = EYE_PALETTES[pose.eyeColor % EYE_COLOR_COUNT];
  const BodyPalette &bp = BODY_PALETTES[pose.bodyColor % BODY_COLOR_COUNT];

  const uint16_t C_GASKET  = rgb565(0x14, 0x15, 0x1A);
  const uint16_t C_SCLERA  = rgb565(0xFB, 0xFC, 0xFF);
  const uint16_t C_SC_SHAD = rgb565(0xB8, 0xC6, 0xD8); // soft inner shadow under lids/gasket
  const uint16_t C_SC_MID  = rgb565(0xD8, 0xE2, 0xEE);
  const uint16_t C_PUPIL   = rgb565(0x0A, 0x0C, 0x12);
  const uint16_t C_WHITE   = 0xFFFF;
  const uint16_t C_SPARK   = rgb565(0xFF, 0xEC, 0x5C);

  const int16_t shakeX = (int16_t)lrintf(pose.shakeX);
  const int16_t shakeY = (int16_t)lrintf(pose.shakeY);

  // Precompute windshield opening & animated upper/lower eyelid curves per column
  // Using fixed-point Q4 (1/16 px) for smooth anti-aliased eyelid borders!
  int16_t winTop[LANDSCAPE_W];
  int16_t winBot[LANDSCAPE_W];
  int16_t lidTopQ4[LANDSCAPE_W];
  int16_t lidBotQ4[LANDSCAPE_W];
  bool    colClosed[LANDSCAPE_W];

  for (int x = 0; x < LANDSCAPE_W; x++) {
    // Distance from center (0 at x=160, 1.0 at screen edges)
    float u = ((float)x - 159.5f) / 159.5f;
    float absU = fabsf(u);

    // Classic Cars brow: arches high over each eye (~x=88, x=232), dips gently at center
    float eyeArch = expf(-((absU - 0.44f) * (absU - 0.44f)) / 0.14f);
    float centerDip = expf(-(absU * absU) / 0.045f);
    float outerSlope = absU * absU * absU * 26.0f;

    // Base windshield glass bounds (leaving painted red brow & slim lower lip)
    float topBase = 27.0f - eyeArch * 10.0f + centerDip * 20.0f + outerSlope;
    // Gently curve bottom edge upward toward center nose bridge + rounded outer corners
    float botBase = 153.0f + 5.0f * (1.0f - absU * absU) - centerDip * 12.0f - absU * absU * absU * 14.0f;

    winTop[x] = (int16_t)clampF(topBase, 10.0f, 70.0f);
    winBot[x] = (int16_t)clampF(botBase, 120.0f, 165.0f);

    // Smoothly blend left/right eyelid values across the center bridge (eliminates hard seam on wink!)
    float tR = clampF(((float)x - 130.0f) / 60.0f, 0.0f, 1.0f);
    float sR = tR * tR * (3.0f - 2.0f * tR);
    float uClose = pose.leftUpper * (1.0f - sR) + pose.rightUpper * sR;
    float lClose = pose.leftLower * (1.0f - sR) + pose.rightLower * sR;

    // Symmetric local coordinate across eye [1 near center bridge, 0 at outer corner]
    float localIn = 1.0f - clampF(absU / 0.96f, 0.0f, 1.0f);

    // Angled brow tilt: positive = fierce inward V (turbo squint), negative = worried/startled
    float browShape = (localIn * 1.15f - 0.25f) * pose.browTilt * 22.0f;
    if (pose.browTilt > 0.0f) {
      browShape += centerDip * pose.browTilt * 10.0f;
    }

    float openSpan = (float)(winBot[x] - winTop[x]);
    if (openSpan < 20.0f) openSpan = 20.0f;

    // Smooth arch across each eye when closing
    float lidCurve = sinf(clampF(absU, 0.0f, 1.0f) * 3.14159f);
    float upperY = topBase + uClose * (openSpan * 0.88f) + browShape + (uClose * 6.0f * (1.0f - lidCurve));

    // Happy curve pushes center of each lower lid upward into a warm crescent smile
    float eyeDist = (absU - 0.44f) / 0.42f;
    float eyeBell = clampF(1.0f - eyeDist * eyeDist, 0.0f, 1.0f);
    float happyLift = pose.happyCurve * eyeBell * 18.0f;
    float lowerY = botBase - lClose * (openSpan * 0.50f) - happyLift;

    // Snap closed when the vertical gap is tiny (prevents white/blue slivers during blink & wink)
    float gap = lowerY - upperY;
    if (gap <= 3.0f) {
      float mid = (upperY + lowerY) * 0.5f;
      upperY = mid;
      lowerY = mid;
      colClosed[x] = true;
    } else {
      colClosed[x] = false;
    }

    lidTopQ4[x] = (int16_t)lrintf(clampF(upperY, 2.0f, (float)LANDSCAPE_H - 2.0f) * 16.0f);
    lidBotQ4[x] = (int16_t)lrintf(clampF(lowerY, 2.0f, (float)LANDSCAPE_H - 2.0f) * 16.0f);
  }

  // Eye centers (symmetric on 320x172 landscape windshield)
  const int16_t leftEyeX  = 104 + (int16_t)lrintf(pose.gazeX) + shakeX;
  const int16_t leftEyeY  = 101 + (int16_t)lrintf(pose.gazeY) + shakeY;
  const int16_t rightEyeX = 216 + (int16_t)lrintf(pose.gazeX) + shakeX;
  const int16_t rightEyeY = 101 + (int16_t)lrintf(pose.gazeY) + shakeY;

  const int32_t irisR = 31;
  const int32_t irisR2 = (irisR + 2) * (irisR + 2);
  const int32_t pupilR = clampI32((int32_t)lrintf(13.0f * pose.pupilScale), 8, 19);
  const int32_t spiralPhase256 = (int32_t)(pose.spiralPhase * (256.0f / 6.2831853f));
  const int32_t reflShift = (int32_t)lrintf(pose.reflShift);
  const uint8_t dizzyA = (uint8_t)clampI32((int32_t)lrintf(pose.dizzyBlend * 255.0f), 0, 255);
  const bool drawNormalIris = (dizzyA < 250);
  const bool drawSpiral     = (dizzyA > 4);

  // Subtle top-left specular dot & bottom-right secondary dot relative to iris center
  const int32_t spec1X = -9, spec1Y = -9, spec1R2 = 36;  // ~6.0px radius
  const int32_t spec2X =  8, spec2Y =  9, spec2R2 = 8;   // ~2.8px radius

  const int32_t turboSweepX = (int32_t)lrintf((sinf(pose.spiralPhase * 0.9f) * 0.5f + 0.5f) * 280.0f) + 20;

  for (int y = 0; y < LANDSCAPE_H; y++) {
    uint16_t *row = fb + y * LANDSCAPE_W;
    const int32_t yQ4 = y * 16;

    // Smooth vertical car-paint sheen on eyelids (no abrupt horizontal band)
    uint8_t topSheen = (y < 46) ? (uint8_t)(((46 - y) * 90) / 46) : 0;
    uint16_t bodyTopCol = (y < 20)
      ? blend565(brighten565(bp.base, topSheen), bp.highlight, (uint8_t)(((20 - y) * 110) / 20))
      : brighten565(bp.base, topSheen);
    uint8_t botShade = (y > 142) ? (uint8_t)(255 - ((y - 142) * 55) / 30) : 255;
    uint16_t bodyBotCol = scale565(bp.base, botShade);

    // Outer side gasket thickness (wider near corners for curved windshield look)
    int32_t gasketX = 6;
    if (y < 26) gasketX += (26 - y) / 3;
    if (y > 148) gasketX += (y - 148) / 4;

    for (int x = 0; x < LANDSCAPE_W; x++) {
      // 1. Outer black rubber windshield bezel
      if (x < gasketX || x >= LANDSCAPE_W - gasketX || y < 3 || y >= LANDSCAPE_H - 3) {
        row[x] = C_GASKET;
        continue;
      }

      int sx = clampI32(x - shakeX, 0, LANDSCAPE_W - 1);
      int32_t tQ4 = lidTopQ4[sx] + shakeY * 16;
      int32_t bQ4 = lidBotQ4[sx] + shakeY * 16;
      bool isClosed = colClosed[sx];

      // Closed eyelid seam (crisp curved lash line during full blink or wink!)
      if (isClosed) {
        int32_t distMidQ4 = abs(yQ4 - tQ4);
        int32_t distMidPx = distMidQ4 >> 4;
        uint16_t col = (yQ4 <= tQ4) ? bodyTopCol : bodyBotCol;
        if (distMidPx <= 1) {
          col = bp.lipEdge;
        } else if (distMidPx <= 4) {
          col = bp.shadow;
        }
        int32_t diag = x + (y * 5) / 4 - reflShift;
        if (diag > 236 && diag < 294) col = brighten565(col, 26);
        row[x] = col;
        continue;
      }

      // Upper eyelid painted car panel
      if (yQ4 < tQ4 - 16) {
        int32_t distPx = (tQ4 - yQ4) >> 4;
        uint16_t col = bodyTopCol;
        if (distPx <= 2) {
          col = bp.lipEdge;
        } else if (distPx <= 5) {
          col = bp.shadow;
        }
        int32_t diag = x + (y * 5) / 4 - reflShift;
        if (diag > 236 && diag < 294) col = brighten565(col, 30);
        row[x] = col;
        continue;
      }

      // Lower eyelid / hood lip painted car panel
      if (yQ4 > bQ4 + 16) {
        int32_t distPx = (yQ4 - bQ4) >> 4;
        uint16_t col = bodyBotCol;
        if (distPx <= 2) {
          col = bp.lipEdge;
        } else if (distPx <= 5) {
          col = bp.shadow;
        }
        int32_t diag = x + (y * 5) / 4 - reflShift;
        if (diag > 236 && diag < 294) col = brighten565(col, 22);
        row[x] = col;
        continue;
      }

      // 2. Inside the glossy white eye sclera!
      uint16_t col = C_SCLERA;

      // Soft ambient occlusion shadow right beneath upper eyelid (3D curved depth!)
      int32_t dTop = (yQ4 - tQ4) >> 4;
      int32_t dBot = (bQ4 - yQ4) >> 4;
      if (dTop < 14) {
        uint8_t sh = (uint8_t)((14 - dTop) * 14);
        col = blend565(col, C_SC_SHAD, sh);
      } else if (dBot < 10) {
        uint8_t sh = (uint8_t)((10 - dBot) * 10);
        col = blend565(col, C_SC_MID, sh);
      }

      // Subtle rounded shadow along left/right gasket edges
      int32_t dSide = (x < LANDSCAPE_W / 2) ? (x - gasketX) : (LANDSCAPE_W - 1 - gasketX - x);
      if (dSide < 12) {
        uint8_t sh = (uint8_t)((12 - dSide) * 10);
        col = blend565(col, C_SC_SHAD, sh);
      }

      // 3. Draw Left or Right Iris (or Spinning Dizzy Spiral!)
      for (int e = 0; e < 2; e++) {
        int32_t ecx = (e == 0) ? leftEyeX : rightEyeX;
        int32_t ecy = (e == 0) ? leftEyeY : rightEyeY;
        int32_t dx = x - ecx;
        int32_t dy = y - ecy;
        int32_t d2 = dx * dx + dy * dy;
        if (d2 > irisR2) continue;

        uint32_t dist = isqrt32((uint32_t)d2);
        uint16_t irisCol = col;

        if (drawNormalIris) {
          if ((int32_t)dist <= pupilR) {
            irisCol = C_PUPIL;
          } else if ((int32_t)dist <= irisR) {
            // Layered Pixar iris: dark limbal edge -> vivid color -> bright inner bounce glow
            if ((int32_t)dist >= irisR - 5) {
              uint8_t t = (uint8_t)((irisR - (int32_t)dist) * 51);
              irisCol = blend565(ep.outerRing, ep.midIris, t);
            } else if ((int32_t)dist <= pupilR + 6) {
              uint8_t t = (uint8_t)(((int32_t)dist - pupilR) * 42);
              irisCol = blend565(ep.innerGlow, ep.midIris, t);
            } else {
              irisCol = (dy > 4) ? blend565(ep.midIris, ep.innerGlow, (uint8_t)clampI32(dy * 5, 0, 140))
                                 : ep.midIris;
            }
            if (dy < -10) {
              irisCol = blend565(irisCol, ep.outerRing, (uint8_t)clampI32((-dy - 10) * 10, 0, 150));
            }
          } else {
            uint8_t edgeA = (dist == (uint32_t)(irisR + 1)) ? 115 : 35;
            irisCol = blend565(col, ep.outerRing, edgeA);
          }

          // Glossy specular eye highlights (primary upper-left + secondary lower-right)
          int32_t s1dx = dx - spec1X, s1dy = dy - spec1Y;
          int32_t s1d2 = s1dx * s1dx + s1dy * s1dy;
          if (s1d2 <= spec1R2) {
            uint8_t sa = (s1d2 <= spec1R2 - 12) ? 255 : (uint8_t)((spec1R2 - s1d2) * 21);
            irisCol = blend565(irisCol, C_WHITE, sa);
          }
          int32_t s2dx = dx - spec2X, s2dy = dy - spec2Y;
          int32_t s2d2 = s2dx * s2dx + s2dy * s2dy;
          if (s2d2 <= spec2R2) {
            irisCol = blend565(irisCol, C_WHITE, 230);
          }
        }

        if (drawSpiral) {
          uint16_t spCol = col;
          if ((int32_t)dist <= irisR) {
            uint8_t ang = fastAtan2_256(dy, dx);
            int32_t spin = (e == 0) ? spiralPhase256 : -spiralPhase256;
            int32_t val = ((int32_t)ang * 2 + (int32_t)dist * 24 - spin) & 0xFF;
            if (val < 116) {
              spCol = (dist > (uint32_t)(irisR - 5)) ? ep.spiralCol : C_PUPIL;
            } else if (val < 140) {
              spCol = blend565(C_PUPIL, C_WHITE, (uint8_t)((val - 116) * 10));
            } else {
              spCol = C_WHITE;
            }
          } else {
            spCol = blend565(col, ep.spiralCol, 120);
          }
          irisCol = (dizzyA >= 250) ? spCol : blend565(irisCol, spCol, dizzyA);
        }

        col = irisCol;
        break;
      }

      // 4. Anti-aliased eyelid border seam (smooth 1px blend between sclera & lip)
      if (yQ4 <= tQ4) {
        uint8_t cov = (uint8_t)clampI32((tQ4 - yQ4) * 16, 0, 255);
        col = blend565(col, bp.lipEdge, cov);
      } else if (yQ4 >= bQ4) {
        uint8_t cov = (uint8_t)clampI32((yQ4 - bQ4) * 16, 0, 255);
        col = blend565(col, bp.lipEdge, cov);
      }

      // 5. Glossy diagonal windshield reflection streak (signature Cars mockup look!)
      int32_t diag = x + (y * 5) / 4 - reflShift;
      if (diag > 236 && diag < 294) {
        int32_t centerDist = abs(diag - 265);
        uint8_t reflA = (uint8_t)clampI32(78 - centerDist * 2, 0, 78);
        col = blend565(col, C_WHITE, reflA);
      } else if (diag > 208 && diag < 224) {
        uint8_t reflA = (uint8_t)clampI32(42 - abs(diag - 216) * 5, 0, 42);
        col = blend565(col, C_WHITE, reflA);
      }

      // Optional subtle turbo speed glint sweeping along upper glass
      if (pose.turboGlint > 0.05f && y < 78) {
        int32_t sd = abs(x - turboSweepX);
        if (sd < 34) {
          uint8_t ga = (uint8_t)((34 - sd) * pose.turboGlint * 1.8f);
          col = blend565(col, ep.innerGlow, ga);
        }
      }

      row[x] = col;
    }
  }

  // 6. Crisp cartoon impact sparkles on bumps/crashes (bold amber/gold stars with white core)
  if (pose.impactFlash > 0.08f) {
    uint8_t sa = (uint8_t)clampI32((int32_t)(pose.impactFlash * 255.0f), 0, 255);
    static const int16_t stars[4][2] = { {38, 56}, {282, 54}, {44, 134}, {276, 128} };
    const uint16_t C_STAR_EDGE = rgb565(0xF5, 0x9E, 0x0B);
    for (int s = 0; s < 4; s++) {
      int cx = stars[s][0];
      int cy = stars[s][1];
      int arm = 7 + (int)(pose.impactFlash * 8.0f);
      for (int dy = -arm; dy <= arm; dy++) {
        int sy = cy + dy;
        if (sy < 0 || sy >= LANDSCAPE_H) continue;
        for (int dx = -arm; dx <= arm; dx++) {
          int sx = cx + dx;
          if (sx < 0 || sx >= LANDSCAPE_W) continue;
          int adx = abs(dx), ady = abs(dy);
          bool onCross = (adx <= 1 && ady <= arm) || (ady <= 1 && adx <= arm);
          bool onDiag  = (adx == ady && adx <= (arm * 2) / 3);
          bool onCore  = (adx + ady <= 3);
          if (!onCross && !onDiag && !onCore) continue;
          uint16_t sc = onCore ? C_SPARK : (onCross ? C_STAR_EDGE : C_SPARK);
          uint16_t &p = fb[sy * LANDSCAPE_W + sx];
          p = blend565(p, sc, sa);
        }
      }
    }
  }

  // 7. Fading compact OSD pill at bottom-center when user changes color/mood/IMU
  if (pose.osdAlpha > 4 && pose.osdText[0] != '\0') {
    size_t len = strlen(pose.osdText);
    if (len > 22) len = 22;
    int16_t textW = (int16_t)(len * 6 - 1);
    int16_t padX = 8;
    int16_t pillW = textW + padX * 2;
    int16_t pillH = 17;
    int16_t px = (LANDSCAPE_W - pillW) / 2;
    int16_t py = LANDSCAPE_H - 25;

    uint16_t pillBg = rgb565(0x0E, 0x13, 0x20);
    uint8_t bgA = (uint8_t)((pose.osdAlpha * 210) >> 8);
    for (int yy = 0; yy < pillH; yy++) {
      int sy = py + yy;
      if (sy < 0 || sy >= LANDSCAPE_H) continue;
      int corner = (yy == 0 || yy == pillH - 1) ? 3 : ((yy == 1 || yy == pillH - 2) ? 1 : 0);
      for (int xx = corner; xx < pillW - corner; xx++) {
        int sx = px + xx;
        if (sx < 0 || sx >= LANDSCAPE_W) continue;
        uint16_t &dst = fb[sy * LANDSCAPE_W + sx];
        bool isBorder = (yy == 0 || yy == pillH - 1 || xx == corner || xx == pillW - corner - 1);
        dst = blend565(dst, isBorder ? ep.innerGlow : pillBg, bgA);
      }
    }

    int16_t tx = px + padX;
    int16_t ty = py + 5;
    for (size_t i = 0; i < len; i++) {
      uint8_t glyph[7];
      getGlyph5x7(pose.osdText[i], glyph);
      for (int gy = 0; gy < 7; gy++) {
        int sy = ty + gy;
        if (sy < 0 || sy >= LANDSCAPE_H) continue;
        uint8_t bits = glyph[gy];
        for (int gx = 0; gx < 5; gx++) {
          if (bits & (0x10 >> gx)) {
            int sx = tx + (int16_t)i * 6 + gx;
            if (sx >= 0 && sx < LANDSCAPE_W) {
              uint16_t &dst = fb[sy * LANDSCAPE_W + sx];
              dst = blend565(dst, C_WHITE, pose.osdAlpha);
            }
          }
        }
      }
    }
  }
}

} // namespace cars_logic
