/*
 * Minecraft LEGO Block — Creeper, Furnace & Mini-Miner (Issue #3)
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (Landscape 320x172)
 *
 * Three swipeable pixel-art modes for a LEGO grass/stone block diorama:
 *   1. Mob Face Mode: Interactive Creeper (hiss/flash -> TNT explosion!),
 *      Enderman (jaw drop & teleport sparks), Axolotl (cute blink & bubbles).
 *      Tap bottom pill to switch Mob; tap face or shake to trigger action.
 *   2. Pixel Furnace & Redstone Timer: Animated flame, smelting progress bar,
 *      hearts, diamonds, and tap-to-cycle desk timer (1m / 5m / 10m).
 *   3. Mini-Miner Game: Tilt cart left/right to catch gems & dodge lava drops;
 *      tap the ore block to mine faster! High score saved in NVS.
 *
 * Swipe Left/Right or press BOOT (GPIO 9) to switch modes.
 */

#define BOARD_LANDSCAPE 1
#include "board_hw.h"
#include <Preferences.h>

enum Mode : uint8_t { MODE_MOBS = 0, MODE_FURNACE = 1, MODE_MINER = 2 };
enum Mob  : uint8_t { MOB_CREEPER = 0, MOB_ENDERMAN = 1, MOB_AXOLOTL = 2 };

struct Debris { float x, y, vx, vy; uint16_t col; float life; int8_t sz; };
static const int N_DEBRIS = 40;
static Debris debris[N_DEBRIS];

struct Drop { float x, y, vy; uint8_t kind; bool active; }; // 0=coal,1=gold,2=diamond,3=lava
static const int N_DROPS = 10;
static Drop drops[N_DROPS];

BoardHW hw;
InputState input;
Preferences prefs;

static Mode mode = MODE_MOBS;
static Mob  mob = MOB_CREEPER;

// Mob state
static uint32_t mobAnimStartMs = 0;
static uint8_t  mobPhase = 0; // 0=idle, 1=hiss/angry/happy, 2=exploded
static uint32_t nextBlinkMs = 2400;

// Furnace / Timer state
static const uint16_t TIMER_PRESETS[] = { 60, 300, 600 };
static uint8_t  timerPresetIdx = 0;
static bool     timerRunning = false;
static uint32_t timerEndMs = 0;
static bool     timerDoneFlash = false;
static uint32_t timerDoneUntilMs = 0;

// Mini-Miner state
static float    cartX = 160.0f;
static uint32_t score = 0;
static uint32_t highScore = 0;
static int8_t   lives = 3;
static uint8_t  oreHp = 4;
static uint8_t  oreType = 0; // 0=stone,1=iron,2=gold,3=diamond
static uint32_t lastDropMs = 0;
static bool     minerGameOver = false;

static void spawnBurst(float x, float y, int count, uint16_t c1, uint16_t c2) {
  int spawned = 0;
  for (int i = 0; i < N_DEBRIS && spawned < count; i++) {
    if (debris[i].life <= 0.0f) {
      float a = random(0, 628) * 0.01f;
      float spd = random(35, 160);
      debris[i] = { x, y, cosf(a) * spd, sinf(a) * spd - 55.0f, (spawned % 2 == 0) ? c1 : c2, 0.7f + random(0, 50) * 0.01f, (int8_t)random(4, 9) };
      spawned++;
    }
  }
}

static void drawHeart(Arduino_GFX *g, int16_t x, int16_t y, int16_t s, uint16_t col) {
  g->fillRect(x + s, y, s, s, col);
  g->fillRect(x + 3 * s, y, s, s, col);
  g->fillRect(x, y + s, 5 * s, s, col);
  g->fillRect(x + s, y + 2 * s, 3 * s, s, col);
  g->fillRect(x + 2 * s, y + 3 * s, s, s, col);
}

static void drawDiamond(Arduino_GFX *g, int16_t cx, int16_t cy, int16_t r) {
  uint16_t dark = rgb565(20, 155, 165);
  uint16_t mid  = rgb565(55, 225, 235);
  uint16_t lite = rgb565(190, 255, 255);
  g->fillTriangle(cx, cy - r, cx + r, cy, cx, cy + r, mid);
  g->fillTriangle(cx, cy - r, cx - r, cy, cx, cy + r, mid);
  g->drawLine(cx, cy - r, cx + r, cy, dark);
  g->drawLine(cx + r, cy, cx, cy + r, dark);
  g->drawLine(cx, cy + r, cx - r, cy, dark);
  g->drawLine(cx - r, cy, cx, cy - r, dark);
  g->fillTriangle(cx - r / 3, cy - r / 2, cx, cy - r + 2, cx + r / 4, cy - r / 4, lite);
}

static void drawStoneFrame(Arduino_GFX *g) {
  // Subtle Minecraft stone border along edges
  uint16_t st1 = rgb565(92, 92, 92);
  uint16_t st2 = rgb565(72, 72, 72);
  uint16_t gr1 = rgb565(82, 168, 52);
  uint16_t gr2 = rgb565(60, 132, 36);
  for (int x = 0; x < LCD_W; x += 16) {
    g->fillRect(x, 0, 16, 10, ((x / 16) % 2) ? gr1 : gr2);
    g->fillRect(x, LCD_H - 12, 16, 12, ((x / 16) % 2) ? st1 : st2);
  }
}

static void drawModeDots(Arduino_GFX *g) {
  for (int i = 0; i < 3; i++) {
    int16_t dx = LCD_W / 2 - 14 + i * 14;
    uint16_t col = (i == (int)mode) ? rgb565(120, 255, 95) : rgb565(130, 130, 130);
    g->fillRect(dx - 3, LCD_H - 8, 6, 5, col);
  }
}

// ─── Mode 1: Interactive Mobs ───────────────────────────────────────────────
static void drawCreeperFace(Arduino_GFX *g, int16_t cx, int16_t cy, int16_t px, bool flashWhite) {
  static const uint16_t greens[] = {
    rgb565(72, 178, 56), rgb565(92, 206, 68), rgb565(56, 148, 42), rgb565(112, 224, 82)
  };
  for (int r = 0; r < 8; r++) {
    for (int c = 0; c < 8; c++) {
      uint16_t col = flashWhite ? C_WHITE : greens[(r * 3 + c * 5 + (r ^ c)) & 3];
      // Creeper eyes & mouth
      bool eye  = (r >= 2 && r <= 3) && ((c >= 1 && c <= 2) || (c >= 5 && c <= 6));
      bool nose = (r >= 4 && r <= 5) && (c >= 3 && c <= 4);
      bool m1   = (r == 5 || r == 6) && (c >= 2 && c <= 5);
      bool m2   = (r == 7) && (c == 2 || c == 5);
      if (eye || nose || m1 || m2) col = flashWhite ? rgb565(220, 255, 220) : C_BLACK;
      g->fillRect(cx - 4 * px + c * px, cy - 4 * px + r * px, px, px, col);
    }
  }
}

static void drawEndermanFace(Arduino_GFX *g, int16_t cx, int16_t cy, int16_t px, bool angry) {
  int16_t jawOff = angry ? px + 4 : 0;
  g->fillRect(cx - 4 * px, cy - 4 * px, 8 * px, 8 * px, rgb565(14, 14, 18));
  if (angry) {
    // Open dark mouth gap
    g->fillRect(cx - 4 * px, cy + px, 8 * px, 3 * px + jawOff, C_BLACK);
    g->fillRect(cx - 4 * px, cy + 3 * px + jawOff, 8 * px, px, rgb565(28, 28, 36));
  }
  uint16_t outE = rgb565(215, 115, 255);
  uint16_t inE  = rgb565(250, 215, 255);
  g->fillRect(cx - 4 * px, cy - px, 3 * px, px, outE);
  g->fillRect(cx - 3 * px, cy - px, px, px, inE);
  g->fillRect(cx + px, cy - px, 3 * px, px, outE);
  g->fillRect(cx + 2 * px, cy - px, px, px, inE);
}

static void drawAxolotlFace(Arduino_GFX *g, int16_t cx, int16_t cy, int16_t px, bool happy) {
  uint16_t pink = rgb565(250, 170, 200);
  uint16_t dark = rgb565(225, 95, 145);
  // Cute gills
  g->fillRect(cx - 6 * px, cy - 2 * px, 2 * px, px, dark);
  g->fillRect(cx - 6 * px, cy,          2 * px, px, dark);
  g->fillRect(cx + 4 * px, cy - 2 * px, 2 * px, px, dark);
  g->fillRect(cx + 4 * px, cy,          2 * px, px, dark);
  // Head
  g->fillRect(cx - 4 * px, cy - 3 * px, 8 * px, 6 * px, pink);
  // Eyes
  if (happy) {
    g->fillRect(cx - 3 * px, cy - px, 2 * px, px / 2 + 2, rgb565(45, 25, 35));
    g->fillRect(cx + px,     cy - px, 2 * px, px / 2 + 2, rgb565(45, 25, 35));
  } else {
    g->fillRect(cx - 3 * px, cy - px, px, px, rgb565(35, 18, 28));
    g->fillRect(cx + 2 * px, cy - px, px, px, rgb565(35, 18, 28));
  }
  // Sweet smile
  g->fillRect(cx - px, cy + px, 2 * px, px / 2 + 1, dark);
}

static void updateMobs(Arduino_GFX *g) {
  uint32_t now = input.now;
  g->fillScreen(rgb565(22, 26, 22));
  drawStoneFrame(g);

  // Switch mob pill top-right
  const char *mobNames[] = { "CREEPER", "ENDERMAN", "AXOLOTL" };
  g->fillRect(228, 18, 82, 24, rgb565(48, 52, 48));
  g->drawRect(228, 18, 82, 24, rgb565(150, 160, 150));
  hw.drawText(mobNames[mob], 238, 26, 1, C_WHITE);

  // Side HUD icons (matches mockup vibe)
  drawDiamond(g, 268, 72, 16);
  drawHeart(g, 242, 108, 6, rgb565(235, 45, 45));
  drawHeart(g, 276, 108, 6, rgb565(235, 45, 45));

  bool trigger = input.shaken || (input.wasTap && input.tx < 220 && input.ty > 12 && input.ty < 156);
  if (input.wasTap && input.tx >= 224 && input.ty <= 48) {
    mob = (Mob)((mob + 1) % 3);
    mobPhase = 0;
  } else if (trigger && mobPhase == 0) {
    mobPhase = 1;
    mobAnimStartMs = now;
  }

  int16_t cx = 116 + (int16_t)(input.tiltX * 14.0f);
  int16_t cy = 84 + (int16_t)(input.tiltY * 8.0f);

  if (mob == MOB_CREEPER) {
    if (mobPhase == 1) {
      uint32_t el = now - mobAnimStartMs;
      bool flash = ((el / 110) % 2) == 0;
      int16_t px = 14 + (int16_t)(el / 240);
      cx += random(-3, 4); cy += random(-2, 3);
      drawCreeperFace(g, cx, cy, px, flash);
      hw.drawText("ZISCH...!", 236, 142, 1, rgb565(255, 220, 60));
      if (el > 1350) {
        mobPhase = 2;
        mobAnimStartMs = now;
        spawnBurst(cx, cy, 34, rgb565(255, 195, 40), rgb565(235, 65, 30));
        spawnBurst(cx, cy, 12, C_WHITE, rgb565(130, 130, 130));
      }
    } else if (mobPhase == 2) {
      hw.drawCenteredText("BOOM!!", 76, 3, rgb565(255, 220, 60));
      if (now - mobAnimStartMs > 1200) mobPhase = 0;
    } else {
      drawCreeperFace(g, cx, cy, 14, false);
    }
  } else if (mob == MOB_ENDERMAN) {
    bool angry = (mobPhase == 1);
    if (angry) {
      cx += random(-3, 4); cy += random(-3, 4);
      if (random(0, 2) == 0) spawnBurst(cx + random(-40, 40), cy + random(-30, 30), 2, rgb565(215, 95, 255), rgb565(120, 40, 180));
      if (now - mobAnimStartMs > 1800) mobPhase = 0;
    }
    drawEndermanFace(g, cx, cy, 13, angry);
  } else {
    bool happy = (mobPhase == 1) || (now > nextBlinkMs && now < nextBlinkMs + 220);
    if (now >= nextBlinkMs + 220) nextBlinkMs = now + 2600 + random(0, 2200);
    if (mobPhase == 1 && now - mobAnimStartMs > 1500) mobPhase = 0;
    drawAxolotlFace(g, cx, cy, 12, happy);
  }

  hw.drawText("Tipp/Schüttel!", 228, 144, 1, rgb565(180, 210, 180));
}

// ─── Mode 2: Pixel Furnace & Redstone Timer ─────────────────────────────────
static void updateFurnace(Arduino_GFX *g) {
  uint32_t now = input.now;
  g->fillScreen(rgb565(26, 22, 24));
  drawStoneFrame(g);

  if (input.wasTap && input.ty > 16 && input.ty < 155) {
    if (input.tx > 180) {
      timerPresetIdx = (timerPresetIdx + 1) % 3;
      timerRunning = false;
      timerDoneFlash = false;
    } else {
      if (timerRunning) {
        timerRunning = false;
      } else {
        timerRunning = true;
        timerDoneFlash = false;
        timerEndMs = now + (uint32_t)TIMER_PRESETS[timerPresetIdx] * 1000UL;
      }
    }
  }

  // Animated roaring pixel furnace flame
  int16_t fx = 52, fy = 60;
  for (int i = 0; i < 6; i++) {
    int16_t h = 22 + (int16_t)(sinf(now * 0.015f + i * 1.4f) * 10.0f) + random(0, 8);
    g->fillRect(fx + i * 10, fy + 46 - h, 8, h, rgb565(245, 110 + i * 18, 20));
    g->fillRect(fx + i * 10 + 2, fy + 46 - h / 2, 4, h / 2, rgb565(255, 235, 95));
  }
  // Redstone glow dot
  bool rsPulse = ((now / 450) % 2) == 0;
  g->fillRect(24, 24, 12, 12, rsPulse ? rgb565(255, 40, 40) : rgb565(120, 12, 12));
  hw.drawText("REDSTONE OFEN", 44, 26, 1, rgb565(255, 180, 120));

  // Progress bar (either smelting loop or live timer)
  float prog = 0.0f;
  char timeBuf[24];
  if (timerRunning) {
    int32_t remMs = (int32_t)(timerEndMs - now);
    if (remMs <= 0) {
      timerRunning = false;
      timerDoneFlash = true;
      timerDoneUntilMs = now + 4000;
      spawnBurst(160, 80, 28, rgb565(65, 245, 255), rgb565(255, 230, 80));
    } else {
      uint32_t remS = (uint32_t)(remMs / 1000);
      prog = 1.0f - ((float)remMs / ((float)TIMER_PRESETS[timerPresetIdx] * 1000.0f));
      snprintf(timeBuf, sizeof(timeBuf), "%u:%02u", (unsigned)(remS / 60), (unsigned)(remS % 60));
    }
  }
  if (!timerRunning) {
    prog = fmodf(now * 0.00018f, 1.0f);
    snprintf(timeBuf, sizeof(timeBuf), "%u:00", (unsigned)(TIMER_PRESETS[timerPresetIdx] / 60));
  }

  g->fillRect(130, 62, 162, 26, rgb565(18, 18, 22));
  g->drawRect(130, 62, 162, 26, rgb565(180, 180, 185));
  g->fillRect(134, 66, (int16_t)(154 * prog), 18, timerDoneFlash ? rgb565(70, 250, 255) : rgb565(255, 175, 45));

  drawDiamond(g, 272, 34, 13);
  hw.drawText(timeBuf, 146, 102, 3, timerDoneFlash ? rgb565(80, 255, 255) : C_WHITE);
  hw.drawText("Links: Start  |  Rechts: Zeit", 68, 144, 1, rgb565(190, 190, 190));

  if (timerDoneFlash && now > timerDoneUntilMs) timerDoneFlash = false;
}

// ─── Mode 3: Mini-Miner Game ────────────────────────────────────────────────
static void resetMiner() {
  score = 0; lives = 3; oreHp = 4; oreType = 0;
  minerGameOver = false;
  cartX = 160.0f;
  for (int i = 0; i < N_DROPS; i++) drops[i].active = false;
}

static void updateMiner(Arduino_GFX *g) {
  uint32_t now = input.now;
  float dt = input.dt;
  g->fillScreen(rgb565(28, 22, 34));
  drawStoneFrame(g);

  if (minerGameOver) {
    hw.drawCenteredText("GAME OVER!", 46, 3, rgb565(255, 85, 65));
    char b[40];
    snprintf(b, sizeof(b), "Punkte: %lu   Rekord: %lu", (unsigned long)score, (unsigned long)highScore);
    hw.drawCenteredText(b, 92, 1, C_WHITE);
    hw.drawCenteredText("Tippen zum Neustart!", 122, 1, rgb565(120, 255, 120));
    if (input.wasTap) resetMiner();
    return;
  }

  // Move minecart with IMU tilt or touch drag
  if (input.touching && input.ty > 105) {
    cartX = lerpf(cartX, (float)input.tx, 0.35f);
  } else if (input.imuOk) {
    cartX += input.tiltX * 260.0f * dt;
  }
  cartX = clampf(cartX, 26.0f, LCD_W - 26.0f);

  // Tap top ore block to crack & spawn gem bonus!
  static const uint16_t oreCols[] = { rgb565(140,140,140), rgb565(215,175,145), rgb565(255,215,45), rgb565(75,245,255) };
  if (input.wasTap && input.ty < 105) {
    oreHp--;
    spawnBurst(160, 44, 6, oreCols[oreType], rgb565(90, 90, 95));
    if (oreHp == 0) {
      score += (oreType + 1) * 10;
      oreType = random(0, 4);
      oreHp = 4;
      spawnBurst(160, 44, 14, oreCols[oreType], C_WHITE);
    }
  }

  // Spawn falling gems & lava
  if (now - lastDropMs > 950) {
    lastDropMs = now;
    for (int i = 0; i < N_DROPS; i++) {
      if (!drops[i].active) {
        drops[i] = { (float)random(26, LCD_W - 26), 18.0f, (float)random(58, 105), (uint8_t)random(0, 4), true };
        break;
      }
    }
  }

  // Draw mineable block at top center
  g->fillRect(142, 24, 36, 36, rgb565(82, 82, 88));
  g->fillRect(148, 30, 8, 8, oreCols[oreType]);
  g->fillRect(162, 42, 9, 8, oreCols[oreType]);
  g->drawRect(142, 24, 36, 36, rgb565(45, 45, 50));
  // Crack lines based on damage
  if (oreHp <= 2) g->drawLine(146, 28, 174, 54, C_BLACK);
  if (oreHp <= 1) g->drawLine(174, 28, 148, 56, C_BLACK);

  // Update drops
  for (int i = 0; i < N_DROPS; i++) {
    if (!drops[i].active) continue;
    drops[i].y += drops[i].vy * dt;
    if (drops[i].kind == 3) {
      g->fillRect((int16_t)drops[i].x - 7, (int16_t)drops[i].y - 7, 14, 14, rgb565(255, 90, 20));
      g->fillRect((int16_t)drops[i].x - 4, (int16_t)drops[i].y - 4, 8, 8, rgb565(255, 220, 60));
    } else if (drops[i].kind == 2) {
      drawDiamond(g, (int16_t)drops[i].x, (int16_t)drops[i].y, 8);
    } else if (drops[i].kind == 1) {
      g->fillRect((int16_t)drops[i].x - 6, (int16_t)drops[i].y - 6, 12, 12, rgb565(255, 215, 45));
    } else {
      g->fillRect((int16_t)drops[i].x - 6, (int16_t)drops[i].y - 6, 12, 12, rgb565(170, 245, 110));
    }

    if (drops[i].y >= 132 && drops[i].y <= 156 && fabsf(drops[i].x - cartX) < 28) {
      drops[i].active = false;
      if (drops[i].kind == 3) {
        lives--;
        spawnBurst(cartX, 138, 12, rgb565(255, 95, 25), rgb565(255, 220, 65));
        if (lives <= 0) {
          minerGameOver = true;
          if (score > highScore) {
            highScore = score;
            prefs.putUInt("hi", highScore);
          }
        }
      } else {
        score += (drops[i].kind == 2) ? 25 : ((drops[i].kind == 1) ? 15 : 5);
        spawnBurst(drops[i].x, 136, 8, oreCols[drops[i].kind], C_WHITE);
      }
    } else if (drops[i].y > LCD_H) {
      drops[i].active = false;
    }
  }

  // Pixel minecart
  g->fillRect((int16_t)cartX - 22, 136, 44, 18, rgb565(120, 126, 135));
  g->fillRect((int16_t)cartX - 18, 139, 36, 10, rgb565(75, 80, 90));
  g->fillCircle((int16_t)cartX - 14, 155, 4, rgb565(35, 35, 40));
  g->fillCircle((int16_t)cartX + 14, 155, 4, rgb565(35, 35, 40));

  // HUD
  char sb[32];
  snprintf(sb, sizeof(sb), "P:%lu  HI:%lu", (unsigned long)score, (unsigned long)highScore);
  hw.drawText(sb, 14, 18, 1, C_WHITE);
  for (int i = 0; i < lives; i++) drawHeart(g, 258 + i * 18, 16, 3, rgb565(235, 45, 45));
}

void setup() {
  Serial.begin(115200);
  randomSeed(esp_random());
  hw.begin(235);
  prefs.begin("mcblock", false);
  highScore = prefs.getUInt("hi", 0);
}

void loop() {
  hw.pollInput(input);
  Arduino_GFX *g = hw.gfx;

  if (input.bootPressed || input.swipeRight) {
    mode = (Mode)((mode + 1) % 3);
  } else if (input.swipeLeft) {
    mode = (Mode)((mode + 2) % 3);
  }

  if (mode == MODE_MOBS)         updateMobs(g);
  else if (mode == MODE_FURNACE) updateFurnace(g);
  else                           updateMiner(g);

  // Update shared pixel debris particles
  for (int i = 0; i < N_DEBRIS; i++) {
    if (debris[i].life > 0.0f) {
      debris[i].life -= input.dt;
      debris[i].vy += 260.0f * input.dt;
      debris[i].x += debris[i].vx * input.dt;
      debris[i].y += debris[i].vy * input.dt;
      g->fillRect((int16_t)debris[i].x, (int16_t)debris[i].y, debris[i].sz, debris[i].sz, debris[i].col);
    }
  }

  drawModeDots(g);
  hw.flush();
  delay(16);
}
