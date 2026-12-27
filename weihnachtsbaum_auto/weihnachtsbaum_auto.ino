/*
 * Weihnachtsbaum, Schnee & Auto — Interaktive Weihnachtsszene
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (172x320, JD9853 + AXS5106L + QMI8658)
 *
 * Features:
 *   - Schöner animierter Weihnachtsbaum mit Stern, Lichterkette & Kugeln
 *   - Sanfter Schneefall, der auf den Ästen liegen bleibt & sich auftürmt
 *   - Schütteln (IMU QMI8658): mehr Schnee (Schneesturm!), Baum wackelt,
 *     und der gesamte Schnee auf den Ästen fällt in Brocken herunter!
 *   - Rotes Retro-Auto (VW Käfer Seitenansicht) fährt vorne über die
 *     verschneite Straße vorbei (mit Scheinwerferkegel, drehenden Rädern
 *     und Auspuff-Wölkchen)
 *   - Tippen (Touch AXS5106L): Auto sofort rufen oder hupen lassen ("TUUUT!")
 *     plus bunte Funken
 */

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>

// ─── Verifizierte Pins Waveshare ESP32-C6-Touch-LCD-1.47 ────────────────────
#define LCD_SCK        1
#define LCD_MOSI       2
#define SD_MISO        3
#define SD_CS          4
#define LCD_CS         14
#define LCD_DC         15
#define LCD_RST        22
#define GFX_BL         23

#define I2C_SDA        18
#define I2C_SCL        19
#define TOUCH_RST      20
#define TOUCH_INT      21

#define LCD_W          172
#define LCD_H          320
#define LCD_COL_OFFSET 34
#define LCD_ROW_OFFSET 0

#define AXS5106L_ADDR  0x63
#define QMI8658_ADDR   0x6B

// ─── Farben (RGB565) ────────────────────────────────────────────────────────
static const uint16_t C_SKY        = 0x0843; // dunkles Mitternachtsblau
static const uint16_t C_SNOW       = 0xFFFF;
static const uint16_t C_SNOW_SHADE = 0xDEFB;
static const uint16_t C_ICE        = 0x9F1F;
static const uint16_t C_TREE_DARK  = 0x0322;
static const uint16_t C_TREE_MID   = 0x04A3;
static const uint16_t C_TREE_LIGHT = 0x15E4;
static const uint16_t C_TRUNK      = 0x6200;
static const uint16_t C_TRUNK_DARK = 0x4100;
static const uint16_t C_GOLD       = 0xFEA0;
static const uint16_t C_YELLOW     = 0xFFE0;
static const uint16_t C_LIGHT_CONE = 0x4A20;
static const uint16_t C_RED        = 0xE884;
static const uint16_t C_RED_BRIGHT = 0xF8A5;
static const uint16_t C_RED_DARK   = 0x9002;
static const uint16_t C_CYAN       = 0x07FF;
static const uint16_t C_MAGENTA    = 0xF81F;
static const uint16_t C_ORANGE     = 0xFC00;
static const uint16_t C_ROAD       = 0x2124;
static const uint16_t C_BLACK      = 0x0000;
static const uint16_t C_GRAY       = 0x7BEF;
static const uint16_t C_GRAY_LIGHT = 0xC618;

// ─── Display-Objekte ────────────────────────────────────────────────────────
Arduino_DataBus *bus   = new Arduino_HWSPI(LCD_DC, LCD_CS, LCD_SCK, LCD_MOSI);
Arduino_GFX     *panel = new Arduino_ST7789(
  bus, LCD_RST, 0, false,
  LCD_W, LCD_H, LCD_COL_OFFSET, LCD_ROW_OFFSET, LCD_COL_OFFSET, LCD_ROW_OFFSET
);
Arduino_Canvas  *canvas = new Arduino_Canvas(LCD_W, LCD_H, panel);
Arduino_GFX     *gfx    = panel;
static bool useCanvas   = false;

static void lcd_reg_init() {
  static const uint8_t init_operations[] = {
    BEGIN_WRITE,
    WRITE_COMMAND_8, 0x11,
    END_WRITE,
    DELAY, 120,
    BEGIN_WRITE,
    WRITE_C8_D16, 0xDF, 0x98, 0x53,
    WRITE_C8_D8,  0xB2, 0x23,
    WRITE_COMMAND_8, 0xB7,
    WRITE_BYTES, 4, 0x00, 0x47, 0x00, 0x6F,
    WRITE_COMMAND_8, 0xBB,
    WRITE_BYTES, 6, 0x1C, 0x1A, 0x55, 0x73, 0x63, 0xF0,
    WRITE_C8_D16, 0xC0, 0x44, 0xA4,
    WRITE_C8_D8,  0xC1, 0x16,
    WRITE_COMMAND_8, 0xC3,
    WRITE_BYTES, 8, 0x7D, 0x07, 0x14, 0x06, 0xCF, 0x71, 0x72, 0x77,
    WRITE_COMMAND_8, 0xC4,
    WRITE_BYTES, 12, 0x00, 0x00, 0xA0, 0x79, 0x0B, 0x0A,
                     0x16, 0x79, 0x0B, 0x0A, 0x16, 0x82,
    WRITE_COMMAND_8, 0xC8,
    WRITE_BYTES, 32,
    0x3F,0x32,0x29,0x29,0x27,0x2B,0x27,0x28,
    0x28,0x26,0x25,0x17,0x12,0x0D,0x04,0x00,
    0x3F,0x32,0x29,0x29,0x27,0x2B,0x27,0x28,
    0x28,0x26,0x25,0x17,0x12,0x0D,0x04,0x00,
    WRITE_COMMAND_8, 0xD0,
    WRITE_BYTES, 5, 0x04, 0x06, 0x6B, 0x0F, 0x00,
    WRITE_C8_D16, 0xD7, 0x00, 0x30,
    WRITE_C8_D8,  0xE6, 0x14,
    WRITE_C8_D8,  0xDE, 0x01,
    WRITE_COMMAND_8, 0xB7,
    WRITE_BYTES, 5, 0x03, 0x13, 0xEF, 0x35, 0x35,
    WRITE_COMMAND_8, 0xC1,
    WRITE_BYTES, 3, 0x14, 0x15, 0xC0,
    WRITE_C8_D16, 0xC2, 0x06, 0x3A,
    WRITE_C8_D16, 0xC4, 0x72, 0x12,
    WRITE_C8_D8,  0xBE, 0x00,
    WRITE_C8_D8,  0xDE, 0x02,
    WRITE_COMMAND_8, 0xE5,
    WRITE_BYTES, 3, 0x00, 0x02, 0x00,
    WRITE_COMMAND_8, 0xE5,
    WRITE_BYTES, 3, 0x01, 0x02, 0x00,
    WRITE_C8_D8,  0xDE, 0x00,
    WRITE_C8_D8,  0x35, 0x00,
    WRITE_C8_D8,  0x3A, 0x05,
    WRITE_COMMAND_8, 0x2A,
    WRITE_BYTES, 4, 0x00, 0x22, 0x00, 0xCD,
    WRITE_COMMAND_8, 0x2B,
    WRITE_BYTES, 4, 0x00, 0x00, 0x01, 0x3F,
    WRITE_C8_D8,  0xDE, 0x02,
    WRITE_COMMAND_8, 0xE5,
    WRITE_BYTES, 3, 0x00, 0x02, 0x00,
    WRITE_C8_D8,  0xDE, 0x00,
    WRITE_C8_D8,  0x36, 0x00,
    WRITE_COMMAND_8, 0x21,
    END_WRITE,
    DELAY, 10,
    BEGIN_WRITE,
    WRITE_COMMAND_8, 0x29,
    END_WRITE
  };
  bus->batchOperation(init_operations, sizeof(init_operations));
}

// ─── UTF-8 -> CP437 für deutsche Umlaute ────────────────────────────────────
static size_t utf8ToCp437(const char *src, char *dst, size_t dstSize) {
  size_t i = 0;
  const uint8_t *p = (const uint8_t *)src;
  while (*p && i + 1 < dstSize) {
    if (p[0] == 0xC3 && p[1] != 0) {
      switch (p[1]) {
        case 0xA4: dst[i++] = (char)0x84; p += 2; continue;
        case 0xB6: dst[i++] = (char)0x94; p += 2; continue;
        case 0xBC: dst[i++] = (char)0x81; p += 2; continue;
        case 0x84: dst[i++] = (char)0x8E; p += 2; continue;
        case 0x96: dst[i++] = (char)0x99; p += 2; continue;
        case 0x9C: dst[i++] = (char)0x9A; p += 2; continue;
        case 0x9F: dst[i++] = (char)0xE1; p += 2; continue;
        default: break;
      }
    }
    dst[i++] = (char)(*p++);
  }
  dst[i] = '\0';
  return i;
}

static void drawCenteredText(const char *txt, int16_t y, uint8_t size, uint16_t color) {
  char buf[64];
  size_t len = utf8ToCp437(txt, buf, sizeof(buf));
  int16_t w = (int16_t)(len * 6 * size);
  int16_t x = (LCD_W - w) / 2;
  if (x < 0) x = 0;
  gfx->setTextSize(size);
  gfx->setTextColor(color);
  gfx->setCursor(x, y);
  gfx->print(buf);
}

// ─── Touch (AXS5106L @ 0x63, STOP nach Register-Write, X gespiegelt) ────────
static bool touchOk = false;

static bool axsReadReg(uint8_t reg, uint8_t *buf, uint8_t len) {
  Wire.beginTransmission(AXS5106L_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(true) != 0) return false;
  uint8_t got = Wire.requestFrom((uint8_t)AXS5106L_ADDR, len);
  if (got < len) return false;
  for (uint8_t i = 0; i < len; i++) buf[i] = Wire.read();
  return true;
}

static void initTouch() {
  pinMode(TOUCH_INT, INPUT_PULLUP);
  pinMode(TOUCH_RST, OUTPUT);
  digitalWrite(TOUCH_RST, HIGH);
  delay(10);
  digitalWrite(TOUCH_RST, LOW);
  delay(200);
  digitalWrite(TOUCH_RST, HIGH);
  delay(300);

  uint8_t id[3] = {0};
  if (axsReadReg(0x08, id, 3) && id[0] != 0) {
    touchOk = true;
    Serial.printf("[TOUCH] AXS5106L OK (ID: %02X %02X %02X)\n", id[0], id[1], id[2]);
  } else {
    Serial.println("[TOUCH] AXS5106L nicht gefunden");
  }
}

static bool readTouch(int16_t &tx, int16_t &ty) {
  if (!touchOk) return false;
  uint8_t data[14] = {0};
  if (!axsReadReg(0x01, data, sizeof(data))) return false;
  if ((data[1] & 0x0F) == 0) return false;
  uint16_t rx = ((data[2] & 0x0F) << 8) | data[3];
  uint16_t ry = ((data[4] & 0x0F) << 8) | data[5];
  tx = constrain((int16_t)(LCD_W - 1 - rx), 0, LCD_W - 1);
  ty = constrain((int16_t)ry, 0, LCD_H - 1);
  return true;
}

// ─── IMU (QMI8658 @ 0x6B, 8192 LSB/g bei +/-8g) ─────────────────────────────
static bool imuOk = false;

static bool qmiWriteReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(QMI8658_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission(true) == 0;
}

static bool qmiReadRegs(uint8_t reg, uint8_t *buf, uint8_t len) {
  Wire.beginTransmission(QMI8658_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(true) != 0) return false;
  uint8_t got = Wire.requestFrom((uint8_t)QMI8658_ADDR, len);
  if (got < len) return false;
  for (uint8_t i = 0; i < len; i++) buf[i] = Wire.read();
  return true;
}

static void initImu() {
  uint8_t who = 0;
  if (qmiReadRegs(0x00, &who, 1) && who == 0x05) {
    qmiWriteReg(0x02, 0x40); // CTRL1: Auto-Increment
    qmiWriteReg(0x03, 0x23); // CTRL2: Accel +/-8g @ 250Hz
    qmiWriteReg(0x08, 0x01); // CTRL7: Accelerometer aktiv
    delay(10);
    imuOk = true;
    Serial.printf("[IMU] QMI8658 OK (WHO_AM_I=0x%02X)\n", who);
  } else {
    Serial.printf("[IMU] QMI8658 nicht gefunden (WHO_AM_I=0x%02X)\n", who);
  }
}

static bool readAccelG(float &ax, float &ay, float &az) {
  if (!imuOk) return false;
  uint8_t raw[6];
  if (!qmiReadRegs(0x35, raw, 6)) return false;
  int16_t rx = (int16_t)(raw[0] | (raw[1] << 8));
  int16_t ry = (int16_t)(raw[2] | (raw[3] << 8));
  int16_t rz = (int16_t)(raw[4] | (raw[5] << 8));
  ax = rx / 8192.0f;
  ay = ry / 8192.0f;
  az = rz / 8192.0f;
  return true;
}

// ─── Schnee, Baum-Schneepolster, fallende Brocken, Funken ───────────────────
struct Flake {
  float x, y, vx, vy;
  uint8_t r;
};

struct TreeSnowSpot {
  int16_t x, y;
  uint8_t maxR;
  float amount; // 0.0 (leer) bis 1.0 (volles Schneepolster)
};

struct FallingClump {
  bool active;
  float x, y, vx, vy;
  uint8_t r;
};

struct Spark {
  float x, y, vx, vy;
  uint16_t color;
  int8_t life;
};

struct ExhaustPuff {
  bool active;
  float x, y, vx, vy;
  float r;
  int8_t life;
};

static const int MAX_FLAKES  = 130;
static const int BASE_FLAKES = 55;
static const int MAX_CLUMPS  = 56;
static const int NUM_SPARKS  = 24;
static const int MAX_PUFFS   = 10;

static Flake        flakes[MAX_FLAKES];
static FallingClump clumps[MAX_CLUMPS];
static Spark        sparks[NUM_SPARKS];
static ExhaustPuff  puffs[MAX_PUFFS];

// 26 Schneepolster entlang der Äste aller 4 Baum-Etagen
static TreeSnowSpot treeSnow[] = {
  // Etage 1 (Spitze y=66..118, halb-Breite 24)
  { 86,  72, 4, 0.55f },
  { 76,  89, 5, 0.55f },
  { 96,  89, 5, 0.55f },
  { 68, 108, 6, 0.55f },
  { 86, 114, 5, 0.55f },
  {104, 108, 6, 0.55f },
  // Etage 2 (y=98..158, halb-Breite 38)
  { 70, 122, 5, 0.55f },
  {102, 122, 5, 0.55f },
  { 58, 142, 6, 0.55f },
  { 86, 152, 6, 0.55f },
  {114, 142, 6, 0.55f },
  { 50, 156, 5, 0.55f },
  {122, 156, 5, 0.55f },
  // Etage 3 (y=134..198, halb-Breite 52)
  { 62, 166, 6, 0.55f },
  {110, 166, 6, 0.55f },
  { 48, 184, 7, 0.55f },
  { 74, 192, 6, 0.55f },
  { 98, 192, 6, 0.55f },
  {124, 184, 7, 0.55f },
  // Etage 4 (y=172..238, halb-Breite 66)
  { 46, 206, 6, 0.55f },
  {126, 206, 6, 0.55f },
  { 30, 226, 7, 0.55f },
  { 58, 232, 7, 0.55f },
  { 86, 234, 6, 0.55f },
  {114, 232, 7, 0.55f },
  {142, 226, 7, 0.55f },
};
static const int NUM_SPOTS = sizeof(treeSnow) / sizeof(treeSnow[0]);

// ─── Auto-Zustand (Seitenansicht roter VW Käfer) ───────────────────────────
static bool     carActive    = false;
static int8_t   carDir       = 1;     // +1 = links->rechts, -1 = rechts->links
static float    carX         = -64.0f;
static float    carSpeed     = 1.9f;
static float    wheelAngle   = 0.0f;
static uint32_t nextCarMs    = 0;
static uint32_t honkUntilMs  = 0;
static uint32_t lastPuffMs   = 0;

// ─── Timer & Sensor-Status ──────────────────────────────────────────────────
static uint32_t blizzardUntilMs  = 0;
static uint32_t shakeAnimUntilMs = 0;
static uint32_t lastShakeMs      = 0;
static uint32_t lastTouchMs      = 0;
static uint32_t lastLogMs        = 0;
static bool     prevTouch        = false;
static float    smoothAx         = 0.0f;
static float    lastMag          = 1.0f;

static void spawnClump(float x, float y, float vx, float vy, uint8_t r) {
  for (int i = 0; i < MAX_CLUMPS; i++) {
    if (!clumps[i].active) {
      clumps[i] = { true, x, y, vx, vy, r };
      return;
    }
  }
}

static void triggerShakeSnowfall(uint32_t now) {
  blizzardUntilMs  = now + 3500;
  shakeAnimUntilMs = now + 380;

  // Jeden Schneehaufen auf dem Baum in fallende Brocken verwandeln!
  int dropped = 0;
  for (int i = 0; i < NUM_SPOTS; i++) {
    TreeSnowSpot &s = treeSnow[i];
    if (s.amount > 0.12f) {
      float side = (s.x < 86) ? -1.0f : (s.x > 86 ? 1.0f : (random(0, 2) ? 1.0f : -1.0f));
      uint8_t r1 = max((int)2, (int)roundf(s.amount * s.maxR));
      spawnClump(
        s.x + random(-2, 3),
        s.y,
        side * (0.8f + random(0, 18) / 10.0f),
        -0.6f + random(-8, 8) / 10.0f,
        r1
      );
      if (s.amount > 0.45f) {
        spawnClump(
          s.x + random(-4, 5),
          s.y + 1,
          side * (0.3f + random(0, 15) / 10.0f),
          random(-4, 10) / 10.0f,
          max((int)2, (int)(r1 - 1))
        );
      }
      s.amount = 0.0f;
      dropped++;
    }
  }

  // Aktive Schneeflocken kräftig aufwirbeln
  for (int i = 0; i < MAX_FLAKES; i++) {
    flakes[i].vx = random(-28, 29) / 10.0f;
    flakes[i].vy = 1.6f + random(0, 24) / 10.0f;
  }

  Serial.printf("[SCHÜTTELN] Schneesturm! %d Baum-Polster abgeschüttelt (mag=%.2fg)\n", dropped, lastMag);
}

static void spawnSparkBurst(int16_t x, int16_t y) {
  static const uint16_t pal[] = { C_GOLD, C_RED_BRIGHT, C_CYAN, C_SNOW, C_MAGENTA };
  for (int i = 0; i < NUM_SPARKS; i++) {
    float a = (random(0, 360) * PI) / 180.0f;
    float spd = 1.0f + random(0, 30) / 10.0f;
    sparks[i] = { (float)x, (float)y, cosf(a) * spd, sinf(a) * spd, pal[i % 5], (int8_t)(12 + random(0, 12)) };
  }
}

static void spawnExhaustPuff(float x, float y, int8_t dir) {
  for (int i = 0; i < MAX_PUFFS; i++) {
    if (!puffs[i].active) {
      puffs[i] = { true, x, y, -dir * (0.5f + random(0, 5) / 10.0f), -0.45f - random(0, 4) / 10.0f, 2.0f, 18 };
      return;
    }
  }
}

static void drawStars(uint32_t now) {
  static const struct { int16_t x, y; } stars[] = {
    {14, 52}, {32, 38}, {148, 44}, {160, 68}, {22, 88},
    {140, 86}, {10, 128}, {162, 122}, {16, 168}, {158, 164},
    {12, 206}, {160, 202}, {48, 56}, {122, 54}, {26, 66},
    {144, 146}, {18, 144}, {152, 186}
  };
  for (size_t i = 0; i < sizeof(stars) / sizeof(stars[0]); i++) {
    bool bright = ((now / 380 + i * 3) % 4) != 0;
    if (bright) {
      gfx->drawPixel(stars[i].x, stars[i].y, (i % 3 == 0) ? C_GOLD : C_SNOW);
    }
  }
}

static void drawTree(int16_t ox, uint32_t now) {
  int16_t cx = 86 + ox;

  // Stamm
  gfx->fillRect(cx - 10, 236, 20, 28, C_TRUNK);
  gfx->fillRect(cx - 10, 236, 5, 28, C_TRUNK_DARK);

  // 4 satte Tannen-Etagen
  gfx->fillTriangle(cx, 172, cx - 66, 238, cx + 66, 238, C_TREE_MID);
  gfx->fillTriangle(cx, 172, cx - 66, 238, cx - 4,  238, C_TREE_DARK);

  gfx->fillTriangle(cx, 134, cx - 52, 198, cx + 52, 198, C_TREE_LIGHT);
  gfx->fillTriangle(cx, 134, cx - 52, 198, cx - 2,  198, C_TREE_DARK);

  gfx->fillTriangle(cx, 98,  cx - 38, 158, cx + 38, 158, C_TREE_MID);
  gfx->fillTriangle(cx, 98,  cx - 38, 158, cx - 2,  158, C_TREE_DARK);

  gfx->fillTriangle(cx, 66,  cx - 24, 118, cx + 24, 118, C_TREE_LIGHT);
  gfx->fillTriangle(cx, 66,  cx - 24, 118, cx - 2,  118, C_TREE_DARK);

  // Warme Lichterketten-Bögen
  uint8_t phase = (now / 360) % 2;
  static const int16_t garlandPts[][2] = {
    {74, 108}, {82, 111}, {90, 111}, {98, 108},
    {62, 146}, {72, 150}, {84, 152}, {96, 150}, {108, 146},
    {50, 184}, {64, 189}, {78, 191}, {94, 191}, {108, 189}, {122, 184},
    {38, 224}, {54, 229}, {70, 232}, {86, 233}, {102, 232}, {118, 229}, {134, 224}
  };
  for (size_t i = 0; i < sizeof(garlandPts) / sizeof(garlandPts[0]); i++) {
    uint16_t lc = ((i + phase) % 2 == 0) ? C_YELLOW : C_ORANGE;
    gfx->fillCircle(garlandPts[i][0] + ox, garlandPts[i][1], 1, lc);
  }

  // 12 bunte funkelnde Weihnachtskugeln
  struct Orn { int16_t x, y; uint16_t c1, c2; };
  static const Orn orns[] = {
    {86,  98, C_RED_BRIGHT, C_GOLD},
    {75, 113, C_CYAN,       C_SNOW},
    {97, 114, C_MAGENTA,    C_GOLD},
    {68, 138, C_GOLD,       C_RED_BRIGHT},
    {90, 132, C_RED_BRIGHT, C_CYAN},
    {106,144, C_MAGENTA,    C_SNOW},
    {58, 174, C_CYAN,       C_GOLD},
    {86, 170, C_RED_BRIGHT, C_MAGENTA},
    {112,176, C_GOLD,       C_CYAN},
    {48, 214, C_MAGENTA,    C_GOLD},
    {78, 212, C_GOLD,       C_RED_BRIGHT},
    {124,216, C_RED_BRIGHT, C_CYAN},
  };
  for (size_t i = 0; i < sizeof(orns) / sizeof(orns[0]); i++) {
    uint16_t oc = ((i + phase) % 2 == 0) ? orns[i].c1 : orns[i].c2;
    gfx->fillCircle(orns[i].x + ox, orns[i].y, 3, oc);
    gfx->drawPixel(orns[i].x + ox - 1, orns[i].y - 1, C_SNOW);
  }

  // Leuchtender goldener Stern auf der Spitze
  uint16_t starCol = (((now / 320) % 2) == 0) ? C_GOLD : C_YELLOW;
  gfx->fillCircle(cx, 58, 9, 0x4200); // sanfter Schein
  gfx->fillTriangle(cx, 48, cx - 7, 62, cx + 7, 62, starCol);
  gfx->fillTriangle(cx, 66, cx - 7, 54, cx + 7, 54, starCol);
  gfx->fillCircle(cx, 57, 2, C_SNOW);

  // Schneepolster, die auf den Ästen liegen geblieben sind!
  for (int i = 0; i < NUM_SPOTS; i++) {
    const TreeSnowSpot &s = treeSnow[i];
    if (s.amount > 0.10f) {
      int16_t r = (int16_t)max(1.0f, s.amount * s.maxR);
      int16_t sx = s.x + ox;
      gfx->fillCircle(sx, s.y + 1, r, C_SNOW_SHADE);
      gfx->fillCircle(sx, s.y, r, C_SNOW);
      if (r >= 4) {
        gfx->fillCircle(sx - r + 2, s.y + 1, max(1, r - 2), C_SNOW);
        gfx->fillCircle(sx + r - 2, s.y + 1, max(1, r - 2), C_SNOW);
      }
    }
  }
}

static void drawRoadAndHill() {
  // Verschneiter Hügel hinter der Straße
  gfx->fillRoundRect(-14, 248, LCD_W + 28, 30, 14, C_SNOW_SHADE);
  gfx->fillRoundRect(-14, 252, LCD_W + 28, 26, 12, C_SNOW);

  // Winterstraße im Vordergrund
  gfx->fillRect(0, 272, LCD_W, 36, C_ROAD);
  gfx->drawFastHLine(0, 272, LCD_W, C_ICE);

  // Weiße Mittelstreifen
  for (int16_t x = 6; x < LCD_W; x += 26) {
    gfx->fillRect(x, 289, 14, 2, C_GRAY_LIGHT);
  }

  // Verschneiter Straßenrand ganz unten
  gfx->fillRect(0, 308, LCD_W, 12, C_SNOW);
}

// Zeichnet das niedliche rote Auto (VW Käfer Seitenansicht)
static void drawRedCar(int16_t x, int16_t roadBaseY, int8_t dir, uint32_t now) {
  // roadBaseY = Boden unter den Reifen (~304)
  // Auto-Karosserie ca. 54px breit (x-27..x+27), 24px hoch
  int16_t bodyY = roadBaseY - 14;

  // Scheinwerferkegel nach vorne auf die Straße
  if (dir > 0) {
    gfx->fillTriangle(x + 25, bodyY + 4, x + 64, roadBaseY - 12, x + 64, roadBaseY + 2, C_LIGHT_CONE);
  } else {
    gfx->fillTriangle(x - 25, bodyY + 4, x - 64, roadBaseY - 12, x - 64, roadBaseY + 2, C_LIGHT_CONE);
  }

  // Schatten unter dem Auto
  gfx->fillRoundRect(x - 26, roadBaseY - 2, 52, 4, 2, C_BLACK);

  // Auspuffrohr hinten
  if (dir > 0) {
    gfx->fillRect(x - 29, bodyY + 8, 5, 3, C_GRAY_LIGHT);
  } else {
    gfx->fillRect(x + 24, bodyY + 8, 5, 3, C_GRAY_LIGHT);
  }

  // Gerundete Käfer-Dachkuppel
  gfx->fillCircle(x, bodyY - 2, 16, C_RED);
  gfx->fillRoundRect(x - 18, bodyY - 6, 36, 12, 6, C_RED);

  // Fenster (vorn & hinten geteilt)
  gfx->fillCircle(x, bodyY - 2, 12, C_ICE);
  gfx->fillRect(x - 14, bodyY - 2, 28, 8, C_RED); // Unterkante Fenster abdecken
  gfx->fillRect(x - 1, bodyY - 14, 3, 12, C_RED_DARK); // B-Säule

  // Unterteil / Kotflügel in sattem Rot
  gfx->fillRoundRect(x - 26, bodyY - 1, 52, 12, 5, C_RED);
  gfx->fillCircle(x - 16, bodyY + 7, 8, C_RED_DARK);
  gfx->fillCircle(x + 16, bodyY + 7, 8, C_RED_DARK);
  // Zierstreifen
  gfx->drawFastHLine(x - 23, bodyY + 3, 46, C_RED_BRIGHT);

  // Chrom-Stoßstangen
  gfx->fillRoundRect(x - 29, bodyY + 7, 6, 3, 1, C_SNOW);
  gfx->fillRoundRect(x + 23, bodyY + 7, 6, 3, 1, C_SNOW);

  // Scheinwerfer vorn & Rücklicht hinten
  if (dir > 0) {
    gfx->fillCircle(x + 24, bodyY + 2, 3, C_YELLOW);
    gfx->drawPixel(x + 25, bodyY + 1, C_SNOW);
    gfx->fillRect(x - 26, bodyY + 2, 3, 4, C_ORANGE);
  } else {
    gfx->fillCircle(x - 24, bodyY + 2, 3, C_YELLOW);
    gfx->drawPixel(x - 25, bodyY + 1, C_SNOW);
    gfx->fillRect(x + 23, bodyY + 2, 3, 4, C_ORANGE);
  }

  // Zwei drehende Räder mit Speichen
  int16_t wx[2] = { (int16_t)(x - 16), (int16_t)(x + 16) };
  for (int i = 0; i < 2; i++) {
    int16_t wy = roadBaseY - 4;
    gfx->fillCircle(wx[i], wy, 7, C_BLACK);
    gfx->fillCircle(wx[i], wy, 4, C_GRAY_LIGHT);
    float spX = cosf(wheelAngle) * 3.2f;
    float spY = sinf(wheelAngle) * 3.2f;
    gfx->drawLine(wx[i] - (int16_t)spX, wy - (int16_t)spY,
                  wx[i] + (int16_t)spX, wy + (int16_t)spY, C_GRAY);
    gfx->fillCircle(wx[i], wy, 1, C_RED_DARK);
  }

  // Niedliche Hup-Sprechblase beim Antippen!
  if (now < honkUntilMs) {
    int16_t bx = constrain(x - 22, 4, LCD_W - 48);
    int16_t by = bodyY - 34;
    gfx->fillRoundRect(bx, by, 44, 15, 5, C_SNOW);
    gfx->drawRoundRect(bx, by, 44, 15, 5, C_RED);
    gfx->setTextSize(1);
    gfx->setTextColor(C_BLACK);
    gfx->setCursor(bx + 5, by + 4);
    gfx->print("TUUUT!");
  }
}

static void startCar() {
  carActive = true;
  carDir    = -carDir; // abwechselnd links->rechts und rechts->links
  carX      = (carDir > 0) ? -42.0f : (LCD_W + 42.0f);
  carSpeed  = 1.6f + random(0, 9) / 10.0f;
}

void setup() {
  Serial.begin(115200);
  delay(600);
  Serial.println("\n=== Weihnachtsbaum, Schnee & Auto startet ===");
  randomSeed(esp_random());

  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);

  SPI.begin(LCD_SCK, SD_MISO, LCD_MOSI, LCD_CS);
  panel->begin();
  lcd_reg_init();

  ledcAttach(GFX_BL, 5000, 8);
  ledcWrite(GFX_BL, 235);

  if (canvas->begin(GFX_SKIP_OUTPUT_BEGIN)) {
    useCanvas = true;
    gfx = canvas;
  }
  Serial.printf("[LCD] Canvas=%d\n", useCanvas ? 1 : 0);

  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(400000);
  initTouch();
  initImu();

  for (int i = 0; i < MAX_FLAKES; i++) {
    flakes[i].x  = random(0, LCD_W);
    flakes[i].y  = random(0, 270);
    flakes[i].vx = 0.0f;
    flakes[i].vy = 0.7f + random(0, 14) / 10.0f;
    flakes[i].r  = (i % 4 == 0) ? 2 : 1;
  }
  for (int i = 0; i < MAX_CLUMPS; i++) clumps[i].active = false;
  for (int i = 0; i < NUM_SPARKS; i++) sparks[i].life = 0;
  for (int i = 0; i < MAX_PUFFS; i++)  puffs[i].active = false;

  // Erstes Auto fährt schon nach 1 Sekunde los!
  carDir    = -1; // startCar() wechselt auf +1 (links->rechts)
  nextCarMs = millis() + 1000;

  Serial.println("[BEREIT] Schütteln für mehr Schnee, Tippen fürs Auto!");
}

void loop() {
  uint32_t now = millis();

  // 1. IMU lesen (Neigung + Schütteln)
  float ax = 0, ay = 0, az = 1.0f;
  if (readAccelG(ax, ay, az)) {
    smoothAx = smoothAx * 0.75f + ax * 0.25f;
    lastMag  = sqrtf(ax * ax + ay * ay + az * az);
    if (lastMag > 1.65f && (now - lastShakeMs > 450)) {
      lastShakeMs = now;
      triggerShakeSnowfall(now);
    }
  }
  bool blizzard = (now < blizzardUntilMs);

  // 2. Touch lesen (Tippen ruft das Auto oder lässt es hupen!)
  int16_t tx = 0, ty = 0;
  bool touching = readTouch(tx, ty);
  if (touching && !prevTouch && (now - lastTouchMs > 180)) {
    lastTouchMs = now;
    spawnSparkBurst(tx, ty);
    if (!carActive) {
      startCar();
      Serial.println("[AUTO] Losgefahren (Touch)!");
    } else {
      honkUntilMs = now + 1100;
      Serial.println("[AUTO] TUUUT!");
    }
  }
  prevTouch = touching;

  // 3. Auto aktualisieren
  if (!carActive && now >= nextCarMs) {
    startCar();
  }
  if (carActive) {
    carX += carDir * carSpeed;
    wheelAngle += carDir * 0.28f;
    if (now - lastPuffMs > 160) {
      lastPuffMs = now;
      float tailX = carX - carDir * 30.0f;
      spawnExhaustPuff(tailX, 298.0f, carDir);
    }
    if ((carDir > 0 && carX > LCD_W + 68) || (carDir < 0 && carX < -68)) {
      carActive = false;
      nextCarMs = now + 2400;
    }
  }

  // 4. Schneepolster auf den Ästen sanft nachwachsen lassen
  float growRate = blizzard ? 0.0030f : 0.0018f;
  for (int i = 0; i < NUM_SPOTS; i++) {
    if (treeSnow[i].amount < 1.0f) {
      treeSnow[i].amount = min(1.0f, treeSnow[i].amount + growRate);
    }
  }

  // ─── Szene zeichnen ──────────────────────────────────────────────────────
  gfx->fillScreen(C_SKY);
  drawStars(now);

  drawCenteredText("FROHES FEST!", 10, 2, C_GOLD);
  drawCenteredText(blizzard ? "* SCHNEESTURM! *" : "Schütteln = mehr Schnee", 32, 1,
                   blizzard ? C_CYAN : C_ICE);

  // Baum wackelt kurz beim Schütteln
  int16_t treeOffX = 0;
  if (now < shakeAnimUntilMs) {
    treeOffX = ((now / 45) % 2 == 0) ? 3 : -3;
  }
  drawTree(treeOffX, now);

  drawRoadAndHill();

  // Auspuff-Wölkchen hinter dem Auto
  for (int i = 0; i < MAX_PUFFS; i++) {
    if (!puffs[i].active) continue;
    puffs[i].x += puffs[i].vx;
    puffs[i].y += puffs[i].vy;
    puffs[i].r += 0.14f;
    puffs[i].life--;
    if (puffs[i].life <= 0) {
      puffs[i].active = false;
    } else {
      uint16_t pc = (puffs[i].life > 9) ? C_SNOW : C_GRAY_LIGHT;
      gfx->fillCircle((int16_t)puffs[i].x, (int16_t)puffs[i].y, (int16_t)puffs[i].r, pc);
    }
  }

  // Das rote Auto auf der Straße!
  if (carActive) {
    drawRedCar((int16_t)carX, 304, carDir, now);
  }

  // Herabfallende Schneebrocken vom geschüttelten Baum
  for (int i = 0; i < MAX_CLUMPS; i++) {
    if (!clumps[i].active) continue;
    clumps[i].vy += 0.24f;
    clumps[i].x  += clumps[i].vx;
    clumps[i].y  += clumps[i].vy;
    if (clumps[i].y >= 268.0f) {
      clumps[i].active = false;
    } else {
      gfx->fillCircle((int16_t)clumps[i].x, (int16_t)clumps[i].y, clumps[i].r, C_SNOW);
    }
  }

  // Fallende Schneeflocken (sanft oder Schneesturm!)
  int activeFlakes = blizzard ? MAX_FLAKES : BASE_FLAKES;
  float windX = imuOk ? constrain(-smoothAx * 2.2f, -2.6f, 2.6f) : 0.0f;
  float speedMul = blizzard ? 2.15f : 1.0f;
  for (int i = 0; i < activeFlakes; i++) {
    float jitter = blizzard ? (random(-16, 17) / 10.0f) : (random(-4, 5) / 10.0f);
    flakes[i].x += windX + jitter;
    flakes[i].y += flakes[i].vy * speedMul;

    if (flakes[i].y >= 274) {
      flakes[i].y = random(-8, 0);
      flakes[i].x = random(0, LCD_W);
    }
    if (flakes[i].x < 0)      flakes[i].x += LCD_W;
    if (flakes[i].x >= LCD_W) flakes[i].x -= LCD_W;

    gfx->fillCircle((int16_t)flakes[i].x, (int16_t)flakes[i].y, flakes[i].r, C_SNOW);
  }

  // Touch-Funken
  for (int i = 0; i < NUM_SPARKS; i++) {
    if (sparks[i].life > 0) {
      sparks[i].x += sparks[i].vx;
      sparks[i].y += sparks[i].vy;
      sparks[i].vy += 0.12f;
      sparks[i].life--;
      gfx->fillCircle((int16_t)sparks[i].x, (int16_t)sparks[i].y, 2, sparks[i].color);
    }
  }

  if (useCanvas) {
    canvas->flush();
  }

  if (now - lastLogMs > 4000) {
    lastLogMs = now;
    Serial.printf("[STATUS] Touch=%s IMU=%s mag=%.2fg blizzard=%d car=%d\n",
                  touchOk ? "OK" : "NO", imuOk ? "OK" : "NO", lastMag, blizzard ? 1 : 0, carActive ? 1 : 0);
  }

  delay(25);
}
