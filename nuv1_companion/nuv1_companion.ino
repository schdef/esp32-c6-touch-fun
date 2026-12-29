/*
 * Nuv1 Companion (Issue #1)
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (Portrait 172x320)
 *
 * Procedural glowing floating spirit companion inspired by Nuv1:
 *   - Soft multi-ring glowing halo, bobbing motion, ambient sparkles
 *   - Expressive rounded eyes (blink, saccades, happy squint, dizzy, sleepy)
 *   - QMI8658 IMU tilt gaze tracking, shake-to-dizzy, flip-upside-down reaction
 *   - Touch: pet/swipe to make happy, poke to giggle/bounce, bottom pill = theme
 *   - ESP-NOW peer discovery: greets a second nearby companion & launches 2-screen Pong
 *   - Hold BOOT (GPIO 9) or double-tap top to play solo mini-Pong with your buddy!
 *   - Optional external piezo buzzer chirps on free GPIO 7 (no onboard speaker)
 */

#include "board_hw.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_idf_version.h>

struct Theme {
  const char *name;
  uint16_t core;
  uint16_t glow;
  uint16_t halo;
  uint16_t cheek;
  uint16_t sparkle;
};

static const Theme THEMES[] = {
  { "Cyan-Amber",  rgb565(120, 235, 255), rgb565(40, 175, 225), rgb565(18, 65, 95),  rgb565(255, 190, 110), rgb565(255, 225, 140) },
  { "Smaragd",     rgb565(130, 255, 195), rgb565(40, 195, 125), rgb565(14, 72, 48),  rgb565(255, 210, 120), rgb565(190, 255, 215) },
  { "Sonnenunter", rgb565(255, 185, 130), rgb565(235, 105, 85), rgb565(90, 32, 28),  rgb565(255, 230, 150), rgb565(255, 200, 170) },
  { "Sternlicht",  rgb565(205, 175, 255), rgb565(130, 85, 225), rgb565(50, 28, 92),  rgb565(255, 165, 210), rgb565(235, 220, 255) },
};
static const uint8_t NUM_THEMES = sizeof(THEMES) / sizeof(THEMES[0]);

enum Mood : uint8_t {
  M_IDLE = 0,
  M_HAPPY,
  M_GIGGLE,
  M_DIZZY,
  M_UPSIDE_DOWN,
  M_SLEEPY,
  M_HELLO_PEER,
  M_PONG_SOLO,
  M_PONG_PEER
};

// ─── ESP-NOW Protocol ───────────────────────────────────────────────────────
enum PacketType : uint8_t { PKT_BEACON = 1, PKT_PONG_START = 2, PKT_BALL = 3, PKT_SCORE = 4 };
struct __attribute__((packed)) CompanionPacket {
  uint32_t magic;
  uint8_t  type;
  uint8_t  theme;
  float    ballY;
  float    ballVx;
  float    ballVy;
  uint16_t score;
};
static const uint32_t PKT_MAGIC = 0x4E555631; // "NUV1"
static const uint8_t BROADCAST_MAC[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};

static volatile bool     g_espNowOk = false;
static volatile bool     g_peerSeen = false;
static volatile uint32_t g_lastPeerMs = 0;
static volatile uint8_t  g_peerTheme = 0;
static volatile bool     g_peerBallPending = false;
static volatile bool     g_peerStartPending = false;
static volatile float    g_rxBallY = 160.0f;
static volatile float    g_rxBallVx = 130.0f;
static volatile float    g_rxBallVy = 20.0f;
static volatile uint16_t g_rxPeerScore = 0;

static uint8_t g_peerMac[6] = {0};

static void handleCompanionPacket(const uint8_t *mac, const uint8_t *data, int len) {
  if (len != (int)sizeof(CompanionPacket)) return;
  CompanionPacket pkt;
  memcpy(&pkt, data, sizeof(pkt));
  if (pkt.magic != PKT_MAGIC) return;

  memcpy(g_peerMac, mac, 6);
  g_peerSeen = true;
  g_lastPeerMs = millis();
  g_peerTheme = pkt.theme % NUM_THEMES;

  if (pkt.type == PKT_PONG_START) {
    g_peerStartPending = true;
  } else if (pkt.type == PKT_BALL) {
    g_rxBallY = pkt.ballY;
    g_rxBallVx = pkt.ballVx;
    g_rxBallVy = pkt.ballVy;
    g_peerBallPending = true;
  } else if (pkt.type == PKT_SCORE) {
    g_rxPeerScore = pkt.score;
  }
}

#if ESP_IDF_VERSION_MAJOR >= 5
static void onEspNowRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (!info || !info->src_addr) return;
  handleCompanionPacket(info->src_addr, data, len);
}
#else
static void onEspNowRecv(const uint8_t *mac, const uint8_t *data, int len) {
  if (!mac) return;
  handleCompanionPacket(mac, data, len);
}
#endif

static void sendPacket(uint8_t type, uint8_t theme, float by = 0, float bvx = 0, float bvy = 0, uint16_t score = 0) {
  if (!g_espNowOk) return;
  CompanionPacket pkt;
  pkt.magic = PKT_MAGIC;
  pkt.type = type;
  pkt.theme = theme;
  pkt.ballY = by;
  pkt.ballVx = bvx;
  pkt.ballVy = bvy;
  pkt.score = score;
  esp_now_send(BROADCAST_MAC, (const uint8_t *)&pkt, sizeof(pkt));
}

static void initEspNow() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  if (esp_now_init() != ESP_OK) return;
  esp_now_register_recv_cb(onEspNowRecv);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, BROADCAST_MAC, 6);
  peer.channel = 0;
  peer.encrypt = false;
  if (esp_now_add_peer(&peer) == ESP_OK) {
    g_espNowOk = true;
  }
}

// ─── Optional Piezo Chirp Helper (GPIO 7) ───────────────────────────────────
static bool chirpOn = true;
static void playChirp(uint16_t f0, uint16_t f1, uint16_t ms) {
  if (!chirpOn) return;
  tone(BUZZER_PIN, f0, ms / 2);
  delay(ms / 2);
  tone(BUZZER_PIN, f1, ms / 2);
  delay(ms / 2);
  noTone(BUZZER_PIN);
}

// ─── Ambient Sparkles ───────────────────────────────────────────────────────
struct Sparkle { float x, y, vx, vy, life, maxLife; uint8_t size; };
static const int N_SPARKLES = 18;
static Sparkle sparkles[N_SPARKLES];

static void spawnSparkle(float x, float y, float speed = 28.0f) {
  for (int i = 0; i < N_SPARKLES; i++) {
    if (sparkles[i].life <= 0.0f) {
      float a = random(0, 628) * 0.01f;
      float s = random(15, 100) * 0.01f * speed;
      sparkles[i] = { x, y, cosf(a) * s, sinf(a) * s - 10.0f, 0.7f + random(0, 60) * 0.01f, 1.3f, (uint8_t)random(1, 3) };
      sparkles[i].maxLife = sparkles[i].life;
      return;
    }
  }
}

// ─── State ──────────────────────────────────────────────────────────────────
BoardHW hw;
InputState input;

static uint8_t  themeIdx = 0;
static Mood     mood = M_IDLE;
static uint32_t moodUntilMs = 0;
static uint32_t lastInteractionMs = 0;
static uint32_t lastBeaconMs = 0;
static uint32_t nextBlinkMs = 2000;
static uint32_t nextSaccadeMs = 1800;
static uint32_t lastTopTapMs = 0;
static bool     peerGreeted = false;

static float gazeTargetX = 0.0f, gazeTargetY = 0.0f;
static float gazeX = 0.0f, gazeY = 0.0f;
static float blinkAmt = 0.0f; // 0 = open, 1 = closed
static float bodyBounceY = 0.0f;
static float bodySquash = 1.0f;
static float petGlow = 0.0f;

// Mini-Pong state
static float pongBallX = 86, pongBallY = 140, pongVx = 85, pongVy = 120;
static float playerPaddleX = 86, buddyPaddleX = 86;
static uint16_t myScore = 0, buddyScore = 0;
static bool ballHere = true;

static void startPong(bool peerMode) {
  mood = peerMode ? M_PONG_PEER : M_PONG_SOLO;
  pongBallX = LCD_W * 0.5f;
  pongBallY = LCD_H * 0.45f;
  pongVx = (random(0, 2) ? 1 : -1) * 95.0f;
  pongVy = 125.0f;
  playerPaddleX = LCD_W * 0.5f;
  buddyPaddleX = LCD_W * 0.5f;
  myScore = 0;
  buddyScore = 0;
  ballHere = true;
  if (peerMode) sendPacket(PKT_PONG_START, themeIdx);
  playChirp(620, 980, 90);
}

static void drawCompanion(Arduino_GFX *g, float cx, float cy, float nowSec) {
  const Theme &th = THEMES[themeIdx];
  float breathe = 1.0f + sinf(nowSec * 2.4f) * 0.045f;
  float rBase = 44.0f * breathe;
  float rx = rBase * bodySquash;
  float ry = rBase / bodySquash;

  // Deep radial glow halo on pitch black
  g->fillEllipse((int16_t)cx, (int16_t)cy, (int16_t)(rx + 26 + petGlow * 10), (int16_t)(ry + 26 + petGlow * 10), scaleColor(th.halo, 0.35f + petGlow * 0.25f));
  g->fillEllipse((int16_t)cx, (int16_t)cy, (int16_t)(rx + 15 + petGlow * 6),  (int16_t)(ry + 15 + petGlow * 6),  scaleColor(th.halo, 0.72f));
  g->fillEllipse((int16_t)cx, (int16_t)cy, (int16_t)(rx + 6),                  (int16_t)(ry + 6),                  th.glow);

  // Cute teardrop tuft on top (Nuv1 silhouette)
  g->fillTriangle(
    (int16_t)(cx - 12), (int16_t)(cy - ry + 8),
    (int16_t)(cx + 12), (int16_t)(cy - ry + 8),
    (int16_t)(cx + sinf(nowSec * 3.0f) * 3.0f), (int16_t)(cy - ry - 14),
    th.core
  );

  // Main spirit body
  g->fillEllipse((int16_t)cx, (int16_t)cy, (int16_t)rx, (int16_t)ry, th.core);

  // Little floating nub feet / flippers
  float armWave = (mood == M_HELLO_PEER || mood == M_HAPPY) ? sinf(nowSec * 14.0f) * 10.0f : sinf(nowSec * 2.4f) * 3.0f;
  g->fillCircle((int16_t)(cx - rx - 2), (int16_t)(cy + 10 + armWave), 9, th.glow);
  g->fillCircle((int16_t)(cx + rx + 2), (int16_t)(cy + 10 - armWave), 9, th.glow);
  g->fillCircle((int16_t)(cx - 16), (int16_t)(cy + ry - 2), 9, th.glow);
  g->fillCircle((int16_t)(cx + 16), (int16_t)(cy + ry - 2), 9, th.glow);

  // Soft highlight sheen
  g->fillEllipse((int16_t)(cx - rx * 0.34f), (int16_t)(cy - ry * 0.38f), (int16_t)(rx * 0.28f), (int16_t)(ry * 0.16f), C_WHITE);

  // Rosy warm cheeks
  if (mood != M_SLEEPY) {
    uint16_t cheekCol = lerpColor(th.core, th.cheek, mood == M_HAPPY || mood == M_GIGGLE ? 0.9f : 0.45f);
    g->fillEllipse((int16_t)(cx - 24 + gazeX * 0.4f), (int16_t)(cy + 12 + gazeY * 0.4f), 8, 5, cheekCol);
    g->fillEllipse((int16_t)(cx + 24 + gazeX * 0.4f), (int16_t)(cy + 12 + gazeY * 0.4f), 8, 5, cheekCol);
  }

  // Expressive eyes
  float ey = cy - 4 + gazeY;
  float lx = cx - 17 + gazeX;
  float rxEye = cx + 17 + gazeX;

  if (mood == M_DIZZY) {
    hw.drawSpiral((int16_t)lx, (int16_t)ey, 11.0f, nowSec * 12.0f, rgb565(12, 18, 34), 2);
    hw.drawSpiral((int16_t)rxEye, (int16_t)ey, 11.0f, -nowSec * 12.0f, rgb565(12, 18, 34), 2);
    // Open "o" mouth
    g->fillCircle((int16_t)(cx + gazeX * 0.5f), (int16_t)(ey + 20), 6, rgb565(12, 18, 34));
  } else if (mood == M_SLEEPY || blinkAmt > 0.85f) {
    hw.drawThickLine((int16_t)(lx - 9), (int16_t)ey, (int16_t)(lx + 9), (int16_t)ey, 2, rgb565(12, 18, 34));
    hw.drawThickLine((int16_t)(rxEye - 9), (int16_t)ey, (int16_t)(rxEye + 9), (int16_t)ey, 2, rgb565(12, 18, 34));
    if (mood == M_SLEEPY) {
      int16_t zOff = (int16_t)(fmodf(nowSec * 18.0f, 36.0f));
      hw.drawText("z", (int16_t)(cx + 34), (int16_t)(cy - 28 - zOff), 1, th.sparkle);
      hw.drawText("Z", (int16_t)(cx + 46), (int16_t)(cy - 40 - zOff), 2, th.core);
    }
  } else if (mood == M_HAPPY || mood == M_GIGGLE || mood == M_HELLO_PEER) {
    // Joyful crescent arcs
    hw.drawThickLine((int16_t)(lx - 9), (int16_t)(ey + 4), (int16_t)lx, (int16_t)(ey - 6), 2, rgb565(12, 18, 34));
    hw.drawThickLine((int16_t)lx, (int16_t)(ey - 6), (int16_t)(lx + 9), (int16_t)(ey + 4), 2, rgb565(12, 18, 34));
    hw.drawThickLine((int16_t)(rxEye - 9), (int16_t)(ey + 4), (int16_t)rxEye, (int16_t)(ey - 6), 2, rgb565(12, 18, 34));
    hw.drawThickLine((int16_t)rxEye, (int16_t)(ey - 6), (int16_t)(rxEye + 9), (int16_t)(ey + 4), 2, rgb565(12, 18, 34));
    // Happy open smile
    g->fillEllipse((int16_t)(cx + gazeX * 0.6f), (int16_t)(ey + 18), 10, 7, rgb565(20, 28, 52));
    g->fillRect((int16_t)(cx + gazeX * 0.6f - 10), (int16_t)(ey + 11), 20, 7, th.core);
  } else {
    float eyeH = (mood == M_UPSIDE_DOWN ? 14.0f : 12.0f) * (1.0f - blinkAmt * 0.9f);
    int16_t eh = max((int16_t)2, (int16_t)eyeH);
    g->fillEllipse((int16_t)lx, (int16_t)ey, 10, eh, rgb565(10, 18, 36));
    g->fillEllipse((int16_t)rxEye, (int16_t)ey, 10, eh, rgb565(10, 18, 36));
    if (eh > 4) {
      g->fillCircle((int16_t)(lx - 3), (int16_t)(ey - 3), 3, C_WHITE);
      g->fillCircle((int16_t)(rxEye - 3), (int16_t)(ey - 3), 3, C_WHITE);
      g->fillCircle((int16_t)(lx + 3), (int16_t)(ey + 3), 1, th.sparkle);
      g->fillCircle((int16_t)(rxEye + 3), (int16_t)(ey + 3), 1, th.sparkle);
    }
    if (mood == M_UPSIDE_DOWN) {
      g->fillCircle((int16_t)(cx + gazeX * 0.5f), (int16_t)(ey + 20), 6, rgb565(12, 18, 34));
    } else {
      // Gentle smile
      g->drawLine((int16_t)(cx - 7 + gazeX * 0.6f), (int16_t)(ey + 17), (int16_t)(cx + gazeX * 0.6f), (int16_t)(ey + 21), rgb565(12, 18, 34));
      g->drawLine((int16_t)(cx + gazeX * 0.6f), (int16_t)(ey + 21), (int16_t)(cx + 7 + gazeX * 0.6f), (int16_t)(ey + 17), rgb565(12, 18, 34));
    }
  }
}

static void updateAndDrawPong(Arduino_GFX *g) {
  const Theme &th = THEMES[themeIdx];
  float dt = input.dt;
  bool peerMode = (mood == M_PONG_PEER);

  // Move player paddle with touch or IMU tilt
  if (input.touching && input.ty > 40) {
    playerPaddleX = lerpf(playerPaddleX, (float)input.tx, 0.35f);
  } else if (input.imuOk) {
    playerPaddleX += input.tiltX * 220.0f * dt;
  }
  playerPaddleX = clampf(playerPaddleX, 24.0f, LCD_W - 24.0f);

  // Solo AI buddy paddle
  if (!peerMode) {
    buddyPaddleX = lerpf(buddyPaddleX, pongBallX, 0.09f);
    buddyPaddleX = clampf(buddyPaddleX, 24.0f, LCD_W - 24.0f);
  }

  if (peerMode && g_peerBallPending) {
    g_peerBallPending = false;
    ballHere = true;
    pongBallX = (g_rxBallVx > 0) ? 10.0f : (LCD_W - 10.0f);
    pongBallY = clampf(g_rxBallY, 50.0f, LCD_H - 50.0f);
    pongVx = g_rxBallVx;
    pongVy = g_rxBallVy;
    playChirp(740, 920, 60);
  }

  if (ballHere) {
    pongBallX += pongVx * dt;
    pongBallY += pongVy * dt;

    if (peerMode) {
      if (pongBallY < 38 || pongBallY > LCD_H - 22) pongVy = -pongVy;
      // Right edge hands off ball to peer over ESP-NOW
      if (pongBallX > LCD_W - 6 && pongVx > 0) {
        sendPacket(PKT_BALL, themeIdx, pongBallY, pongVx, pongVy, myScore);
        ballHere = false;
      }
      if (pongBallX < 6 && pongVx < 0) {
        pongVx = -pongVx;
      }
    } else {
      if (pongBallX < 8 || pongBallX > LCD_W - 8) pongVx = -pongVx;
      // Buddy top paddle
      if (pongBallY < 56 && pongVy < 0 && fabsf(pongBallX - buddyPaddleX) < 30) {
        pongVy = fabsf(pongVy) * 1.03f;
        pongVx += (pongBallX - buddyPaddleX) * 2.1f;
        spawnSparkle(pongBallX, 52, 40);
        playChirp(480, 640, 40);
      }
      if (pongBallY < 32) {
        myScore++;
        pongBallX = LCD_W * 0.5f; pongBallY = LCD_H * 0.5f;
        pongVx = (random(0, 2) ? 1 : -1) * 90.0f; pongVy = 120.0f;
        playChirp(700, 1100, 100);
      }
    }

    // Player bottom paddle
    if (pongBallY > 272 && pongVy > 0 && fabsf(pongBallX - playerPaddleX) < 32) {
      pongVy = -fabsf(pongVy) * 1.03f;
      pongVx += (pongBallX - playerPaddleX) * 2.4f;
      pongVx = clampf(pongVx, -170.0f, 170.0f);
      pongVy = clampf(pongVy, -210.0f, 210.0f);
      spawnSparkle(pongBallX, 274, 45);
      playChirp(520, 780, 45);
    }
    if (pongBallY > LCD_H - 10) {
      buddyScore++;
      pongBallX = LCD_W * 0.5f; pongBallY = LCD_H * 0.5f;
      pongVx = (random(0, 2) ? 1 : -1) * 90.0f; pongVy = -115.0f;
      playChirp(320, 200, 110);
    }
  }

  g->fillScreen(C_BLACK);
  // Subtle court grid
  for (int x = 0; x < LCD_W; x += 24) g->drawFastVLine(x, 30, LCD_H - 40, scaleColor(th.halo, 0.25f));
  g->drawFastHLine(0, LCD_H / 2, LCD_W, scaleColor(th.halo, 0.6f));
  g->drawRect(2, 28, LCD_W - 4, LCD_H - 32, th.halo);

  // Header score
  char buf[32];
  snprintf(buf, sizeof(buf), peerMode ? "DU %u : %u FREUND" : "DU %u : %u NUV1", myScore, g_rxPeerScore > 0 && peerMode ? g_rxPeerScore : buddyScore);
  hw.drawCenteredText(buf, 9, 1, th.core);
  hw.drawCenteredText("BOOT = Zurück", 296, 1, scaleColor(th.core, 0.5f));

  if (!peerMode) {
    g->fillRoundRect((int16_t)buddyPaddleX - 24, 46, 48, 8, 4, th.sparkle);
  }
  g->fillRoundRect((int16_t)playerPaddleX - 26, 274, 52, 9, 4, th.core);

  if (ballHere) {
    g->fillCircle((int16_t)pongBallX, (int16_t)pongBallY, 10, th.halo);
    g->fillCircle((int16_t)pongBallX, (int16_t)pongBallY, 6, C_WHITE);
  } else {
    hw.drawCenteredText("Ball beim Freund!", 150, 1, th.sparkle);
  }

  if (input.bootPressed || input.bootLong) {
    mood = M_IDLE;
    lastInteractionMs = input.now;
  }
}

void setup() {
  Serial.begin(115200);
  randomSeed(esp_random());
  hw.begin(240);
  initEspNow();
  lastInteractionMs = millis();
  nextBlinkMs = millis() + 1800;
  for (int i = 0; i < N_SPARKLES; i++) sparkles[i].life = 0.0f;
}

void loop() {
  hw.pollInput(input);
  uint32_t now = input.now;
  float nowSec = now * 0.001f;
  Arduino_GFX *g = hw.gfx;

  // Periodic ESP-NOW discovery beacon
  if (now - lastBeaconMs > 1800) {
    lastBeaconMs = now;
    sendPacket(PKT_BEACON, themeIdx);
  }

  // Expire stale peer after 8 s
  if (g_peerSeen && (now - g_lastPeerMs > 8000)) {
    g_peerSeen = false;
    peerGreeted = false;
  }

  if (g_peerStartPending && mood != M_PONG_PEER) {
    g_peerStartPending = false;
    startPong(true);
  }

  if (mood == M_PONG_SOLO || mood == M_PONG_PEER) {
    updateAndDrawPong(g);
    hw.flush();
    delay(16);
    return;
  }

  // Theme change via BOOT short press or bottom pill tap
  if (input.bootPressed) {
    themeIdx = (themeIdx + 1) % NUM_THEMES;
    mood = M_HAPPY;
    moodUntilMs = now + 900;
    lastInteractionMs = now;
    spawnSparkle(86, 150, 48);
    spawnSparkle(86, 150, 48);
    playChirp(520, 880, 70);
  } else if (input.bootLong) {
    startPong(g_peerSeen);
  }

  if (input.upsideDown) {
    mood = M_UPSIDE_DOWN;
    lastInteractionMs = now;
  } else {
    if (mood == M_UPSIDE_DOWN) {
      mood = M_DIZZY;
      moodUntilMs = now + 1100;
    }

    if (input.shaken) {
      mood = M_DIZZY;
      moodUntilMs = now + 2200;
      lastInteractionMs = now;
      bodySquash = 1.24f;
      for (int i = 0; i < 6; i++) spawnSparkle(86, 150, 62);
      playChirp(340, 190, 100);
    } else if (g_peerSeen && !peerGreeted) {
      peerGreeted = true;
      mood = M_HELLO_PEER;
      moodUntilMs = now + 3200;
      lastInteractionMs = now;
      for (int i = 0; i < 6; i++) spawnSparkle(86, 130, 52);
      playChirp(660, 990, 120);
    } else if (input.swipeLeft || input.swipeRight) {
      // Petting!
      mood = M_HAPPY;
      moodUntilMs = now + 1900;
      lastInteractionMs = now;
      petGlow = 1.0f;
      for (int i = 0; i < 5; i++) spawnSparkle(86 + random(-24, 24), 140, 42);
      playChirp(740, 1080, 90);
    } else if (input.wasTap) {
      lastInteractionMs = now;
      if (input.ty > 266) {
        if (g_peerSeen) {
          startPong(true);
        } else {
          themeIdx = (themeIdx + 1) % NUM_THEMES;
          mood = M_HAPPY;
          moodUntilMs = now + 900;
          playChirp(520, 880, 70);
        }
      } else if (input.ty < 52) {
        if (now - lastTopTapMs < 450) {
          startPong(g_peerSeen);
        }
        lastTopTapMs = now;
      } else {
        mood = M_GIGGLE;
        moodUntilMs = now + 1200;
        bodyBounceY = -18.0f;
        bodySquash = 0.80f;
        for (int i = 0; i < 5; i++) spawnSparkle(input.tx, input.ty, 46);
        playChirp(580, 1180, 75);
      }
    }

    if (mood != M_IDLE && mood != M_SLEEPY && now > moodUntilMs) {
      mood = M_IDLE;
    }
    if (mood == M_IDLE && (now - lastInteractionMs > 15000)) {
      mood = M_SLEEPY;
    }
  }

  // Spring physics back to rest
  bodyBounceY = lerpf(bodyBounceY, 0.0f, 0.14f);
  bodySquash = lerpf(bodySquash, 1.0f, 0.16f);
  petGlow = max(0.0f, petGlow - input.dt * 1.4f);

  // Gaze tracking
  if (input.imuOk) {
    gazeTargetX = clampf(input.tiltX * 14.0f, -11.0f, 11.0f);
    gazeTargetY = clampf(input.tiltY * 10.0f, -8.0f, 8.0f);
  } else if (now > nextSaccadeMs) {
    nextSaccadeMs = now + 1400 + random(0, 2200);
    gazeTargetX = random(-8, 9);
    gazeTargetY = random(-5, 6);
  }
  gazeX = lerpf(gazeX, gazeTargetX, 0.18f);
  gazeY = lerpf(gazeY, gazeTargetY, 0.18f);

  // Smooth blink
  if (now > nextBlinkMs && now < nextBlinkMs + 160) {
    float p = (float)(now - nextBlinkMs) / 160.0f;
    blinkAmt = sinf(p * 3.14159f);
  } else {
    blinkAmt = 0.0f;
    if (now >= nextBlinkMs + 160) {
      nextBlinkMs = now + 2200 + random(0, 3200);
    }
  }

  // Render on pitch-black background
  const Theme &th = THEMES[themeIdx];
  g->fillScreen(C_BLACK);

  // Subtle ambient stars
  if (random(0, 5) == 0) spawnSparkle(random(18, LCD_W - 18), random(60, 240), 10.0f);
  for (int i = 0; i < N_SPARKLES; i++) {
    if (sparkles[i].life > 0.0f) {
      sparkles[i].life -= input.dt;
      sparkles[i].x += sparkles[i].vx * input.dt;
      sparkles[i].y += sparkles[i].vy * input.dt;
      float alpha = clampf(sparkles[i].life / sparkles[i].maxLife, 0.0f, 1.0f);
      uint16_t sc = scaleColor(th.sparkle, alpha);
      g->fillCircle((int16_t)sparkles[i].x, (int16_t)sparkles[i].y, sparkles[i].size, sc);
    }
  }

  // Companion center
  float cx = 86.0f + (mood == M_DIZZY ? random(-3, 4) : 0) + (input.imuOk ? input.tiltX * 14.0f : 0);
  float cy = 152.0f + sinf(nowSec * 2.1f) * 8.0f + bodyBounceY;
  drawCompanion(g, cx, cy, nowSec);

  // Status text
  if (mood == M_HELLO_PEER) {
    hw.drawCenteredText("HALLO FREUND!", 28, 2, th.sparkle);
  } else if (g_peerSeen) {
    hw.drawCenteredText("Freund in der Nähe!", 24, 1, th.sparkle);
  } else {
    hw.drawCenteredText("NUV1 BUDDY", 20, 1, scaleColor(th.core, 0.65f));
  }

  // Bottom pill button
  g->fillRoundRect(16, 272, LCD_W - 32, 30, 10, scaleColor(th.halo, 0.7f));
  g->drawRoundRect(16, 272, LCD_W - 32, 30, 10, th.core);
  if (g_peerSeen) {
    hw.drawCenteredText("2P PONG STARTEN", 283, 1, C_WHITE);
  } else {
    hw.drawCenteredText(THEMES[themeIdx].name, 283, 1, C_WHITE);
  }
  hw.drawCenteredText("Tip/Wisch  |  Hold BOOT: Pong", 307, 1, scaleColor(th.core, 0.45f));

  hw.flush();
  delay(16);
}
