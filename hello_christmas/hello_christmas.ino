/*
 * Hello Christmas — Hardware Verification Sketch
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (172x320, JD9853 + AXS5106L + QMI8658)
 *
 * Tests all onboard hardware at once in a festive mini snow-globe demo:
 *   - Display (JD9853 over SPI): Merry Christmas tree, twinkling ornaments, snow
 *   - Touch (AXS5106L over I2C @ 0x63): Tap anywhere for sparkle bursts & coords
 *   - IMU (QMI8658 over I2C @ 0x6B): Tilt to steer snow, shake for a blizzard!
 */

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>

// ─── Verified Waveshare ESP32-C6-Touch-LCD-1.47 Pinout ──────────────────────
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

// ─── Display Objects ────────────────────────────────────────────────────────
Arduino_DataBus *bus = new Arduino_HWSPI(LCD_DC, LCD_CS, LCD_SCK, LCD_MOSI);
Arduino_GFX *panel = new Arduino_ST7789(
  bus, LCD_RST, 0 /* rotation */, false /* IPS handled by init */,
  LCD_W, LCD_H, LCD_COL_OFFSET, LCD_ROW_OFFSET, LCD_COL_OFFSET, LCD_ROW_OFFSET
);
Arduino_Canvas *canvas = new Arduino_Canvas(LCD_W, LCD_H, panel);
Arduino_GFX *gfx = panel; // switches to canvas if SRAM allocation succeeds

// Verified JD9853 vendor init sequence for the 1.47" 172x320 panel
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

// ─── Touch (AXS5106L) ───────────────────────────────────────────────────────
// Note: AXS5106L NACKs repeated-start reads, so every register write MUST end
// with STOP (endTransmission(true)) followed by a separate requestFrom().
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
    Serial.println("[TOUCH] AXS5106L not detected at 0x63");
  }
}

static bool readTouch(int16_t &tx, int16_t &ty) {
  if (!touchOk) return false;
  uint8_t data[14] = {0};
  if (!axsReadReg(0x01, data, sizeof(data))) return false;
  uint8_t count = data[1] & 0x0F;
  if (count == 0) return false;

  uint16_t rx = ((data[2] & 0x0F) << 8) | data[3];
  uint16_t ry = ((data[4] & 0x0F) << 8) | data[5];
  tx = constrain((int16_t)(LCD_W - 1 - rx), 0, LCD_W - 1);
  ty = constrain((int16_t)ry, 0, LCD_H - 1);
  return true;
}

// ─── IMU (QMI8658) ──────────────────────────────────────────────────────────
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
    qmiWriteReg(0x02, 0x40); // CTRL1: address auto-increment
    qmiWriteReg(0x03, 0x23); // CTRL2: Accel +/-8g @ 250Hz (4096 LSB/g)
    qmiWriteReg(0x08, 0x01); // CTRL7: Enable accelerometer
    delay(10);
    imuOk = true;
    Serial.printf("[IMU] QMI8658 OK (WHO_AM_I=0x%02X)\n", who);
  } else {
    Serial.printf("[IMU] QMI8658 not detected (WHO_AM_I=0x%02X)\n", who);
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

// ─── Snow & Sparkle Particles ───────────────────────────────────────────────
struct Flake {
  float x, y, vx, vy;
  uint8_t r;
};

struct Spark {
  float x, y, vx, vy;
  uint16_t color;
  int8_t life;
};

static const int NUM_FLAKES = 45;
static const int NUM_SPARKS = 28;
static Flake flakes[NUM_FLAKES];
static Spark sparks[NUM_SPARKS];

static const uint16_t COL_SKY_TOP   = 0x0843; // deep midnight blue
static const uint16_t COL_SNOW      = 0xFFFF;
static const uint16_t COL_TREE_DARK = 0x03A2;
static const uint16_t COL_TREE_MID  = 0x0503;
static const uint16_t COL_TRUNK     = 0x6200;
static const uint16_t COL_GOLD      = 0xFEA0;
static const uint16_t COL_RED       = 0xF800;
static const uint16_t COL_CYAN      = 0x07FF;
static const uint16_t COL_MAGENTA   = 0xF81F;

static void spawnSparkBurst(int16_t x, int16_t y) {
  static const uint16_t palette[] = { COL_GOLD, COL_RED, COL_CYAN, COL_SNOW, COL_MAGENTA };
  for (int i = 0; i < NUM_SPARKS; i++) {
    float angle = (random(0, 360) * PI) / 180.0f;
    float spd = 1.2f + random(0, 35) / 10.0f;
    sparks[i].x = x;
    sparks[i].y = y;
    sparks[i].vx = cosf(angle) * spd;
    sparks[i].vy = sinf(angle) * spd;
    sparks[i].color = palette[i % 5];
    sparks[i].life = 14 + random(0, 12);
  }
}

static void drawTree(uint32_t now) {
  // Snowy ground hill
  gfx->fillRoundRect(-10, 260, LCD_W + 20, 70, 24, 0xEF7F);

  // Trunk
  gfx->fillRect(76, 232, 20, 34, COL_TRUNK);

  // Tree layers (3 overlapping triangles)
  gfx->fillTriangle(86, 86,  42, 152, 130, 152, COL_TREE_MID);
  gfx->fillTriangle(86, 124, 30, 198, 142, 198, COL_TREE_DARK);
  gfx->fillTriangle(86, 164, 18, 244, 154, 244, COL_TREE_MID);

  // Golden star on top (pulsing)
  bool pulse = ((now / 350) % 2) == 0;
  uint16_t starCol = pulse ? COL_GOLD : 0xFFE8;
  gfx->fillTriangle(86, 66, 78, 86, 94, 86, starCol);
  gfx->fillTriangle(86, 92, 74, 76, 98, 76, starCol);

  // Twinkling ornaments
  struct Orn { int16_t x, y; uint16_t c1, c2; };
  static const Orn orns[] = {
    {86, 126, COL_RED,     COL_GOLD},
    {68, 145, COL_CYAN,    COL_SNOW},
    {104,146, COL_MAGENTA, COL_GOLD},
    {58, 180, COL_GOLD,    COL_RED},
    {88, 174, COL_RED,     COL_CYAN},
    {116,184, COL_CYAN,    COL_MAGENTA},
    {48, 224, COL_MAGENTA, COL_GOLD},
    {76, 218, COL_GOLD,    COL_CYAN},
    {102,226, COL_RED,     COL_SNOW},
    {128,230, COL_CYAN,    COL_RED},
  };
  uint8_t phase = (now / 400) % 2;
  for (size_t i = 0; i < sizeof(orns) / sizeof(orns[0]); i++) {
    uint16_t c = ((i + phase) % 2 == 0) ? orns[i].c1 : orns[i].c2;
    gfx->fillCircle(orns[i].x, orns[i].y, 4, c);
  }
}

// Konvertiert deutsche UTF-8-Umlaute & ß in CP437-Codes für glcdfont.h
static size_t utf8ToCp437(const char *src, char *dst, size_t dstSize) {
  size_t i = 0;
  const uint8_t *p = (const uint8_t *)src;
  while (*p && i + 1 < dstSize) {
    if (p[0] == 0xC3 && p[1] != 0) {
      switch (p[1]) {
        case 0xA4: dst[i++] = (char)0x84; p += 2; continue; // ä
        case 0xB6: dst[i++] = (char)0x94; p += 2; continue; // ö
        case 0xBC: dst[i++] = (char)0x81; p += 2; continue; // ü
        case 0x84: dst[i++] = (char)0x8E; p += 2; continue; // Ä
        case 0x96: dst[i++] = (char)0x99; p += 2; continue; // Ö
        case 0x9C: dst[i++] = (char)0x9A; p += 2; continue; // Ü
        case 0x9F: dst[i++] = (char)0xE1; p += 2; continue; // ß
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

static bool useCanvas = false;
static int16_t lastTx = -1, lastTy = -1;
static uint32_t lastTouchMs = 0;
static uint32_t blizzardUntilMs = 0;
static uint32_t lastLogMs = 0;

void setup() {
  Serial.begin(115200);
  delay(800);
  Serial.println("\n=== ESP32-C6-Touch-LCD-1.47 Frohes Fest ===");

  // Keep TF card deselected on shared SPI bus
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);

  // Init SPI & Display
  SPI.begin(LCD_SCK, SD_MISO, LCD_MOSI, LCD_CS);
  panel->begin();
  lcd_reg_init();

  // Backlight PWM
  ledcAttach(GFX_BL, 5000, 8);
  ledcWrite(GFX_BL, 220);

  // Try full-screen 16-bit canvas for flicker-free animation
  if (canvas->begin(GFX_SKIP_OUTPUT_BEGIN)) {
    useCanvas = true;
    gfx = canvas;
    Serial.println("[LCD] Canvas double-buffer enabled");
  } else {
    Serial.println("[LCD] Using direct panel drawing");
  }

  // Init shared I2C bus (Touch + IMU)
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(400000);

  // Quick I2C scan for diagnostics
  Serial.print("[I2C] Devices found:");
  for (uint8_t addr = 0x08; addr < 0x78; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission(true) == 0) {
      Serial.printf(" 0x%02X", addr);
    }
  }
  Serial.println();

  initTouch();
  initImu();

  // Seed snow
  for (int i = 0; i < NUM_FLAKES; i++) {
    flakes[i].x = random(0, LCD_W);
    flakes[i].y = random(0, LCD_H);
    flakes[i].vx = 0;
    flakes[i].vy = 0.8f + random(0, 16) / 10.0f;
    flakes[i].r = (i % 4 == 0) ? 2 : 1;
  }
  for (int i = 0; i < NUM_SPARKS; i++) sparks[i].life = 0;

  Serial.println("[BEREIT] Bildschirm antippen oder Board schütteln!");
}

void loop() {
  uint32_t now = millis();

  // 1. Read IMU (tilt + shake)
  float ax = 0, ay = 0, az = 1.0f;
  float windX = 0.0f;
  if (readAccelG(ax, ay, az)) {
    float mag = sqrtf(ax * ax + ay * ay + az * az);
    if (mag > 1.85f) {
      blizzardUntilMs = now + 2000;
      Serial.printf("[IMU] SCHÜTTELN erkannt! mag=%.2fg\n", mag);
    }
    windX = constrain(-ax * 3.0f, -3.5f, 3.5f);
  }
  bool blizzard = now < blizzardUntilMs;

  // 2. Read Touch
  int16_t tx = -1, ty = -1;
  if (readTouch(tx, ty)) {
    lastTx = tx;
    lastTy = ty;
    if (now - lastTouchMs > 120) {
      spawnSparkBurst(tx, ty);
      Serial.printf("[TOUCH] x=%d y=%d\n", tx, ty);
    }
    lastTouchMs = now;
  }

  // 3. Draw scene
  gfx->fillScreen(COL_SKY_TOP);

  // Header-Text (Deutsch)
  drawCenteredText("FROHES FEST!", 12, 2, COL_GOLD);
  drawCenteredText(blizzard ? "* SCHNEESTURM! *" : "Tippen oder Schütteln!", 36, 1,
                   blizzard ? COL_CYAN : 0xBDF7);

  drawTree(now);

  // Update & draw snowflakes
  for (int i = 0; i < NUM_FLAKES; i++) {
    float speedMul = blizzard ? 2.8f : 1.0f;
    float jitter = blizzard ? ((random(-20, 21)) / 10.0f) : ((random(-4, 5)) / 10.0f);
    flakes[i].x += windX * speedMul + jitter;
    flakes[i].y += flakes[i].vy * speedMul;

    if (flakes[i].y >= LCD_H) {
      flakes[i].y = 0;
      flakes[i].x = random(0, LCD_W);
    }
    if (flakes[i].x < 0) flakes[i].x += LCD_W;
    if (flakes[i].x >= LCD_W) flakes[i].x -= LCD_W;

    gfx->fillCircle((int16_t)flakes[i].x, (int16_t)flakes[i].y, flakes[i].r, COL_SNOW);
  }

  // Update & draw touch sparks
  for (int i = 0; i < NUM_SPARKS; i++) {
    if (sparks[i].life > 0) {
      sparks[i].x += sparks[i].vx;
      sparks[i].y += sparks[i].vy;
      sparks[i].vy += 0.12f;
      sparks[i].life--;
      gfx->fillCircle((int16_t)sparks[i].x, (int16_t)sparks[i].y, 2, sparks[i].color);
    }
  }

  // Show active touch marker
  if (now - lastTouchMs < 400 && lastTx >= 0) {
    gfx->drawCircle(lastTx, lastTy, 10, COL_GOLD);
  }

  // Bottom status bar (shows hardware verification results on screen)
  gfx->fillRect(0, 286, LCD_W, 34, 0x10A4);
  gfx->setTextSize(1);
  gfx->setTextColor(COL_SNOW);
  gfx->setCursor(6, 292);
  gfx->printf("Touch:%s  IMU:%s", touchOk ? "OK" : "NO", imuOk ? "OK" : "NO");
  gfx->setCursor(6, 305);
  if (lastTx >= 0) {
    gfx->printf("Tipp:%3d,%3d ax:%+.1f", lastTx, lastTy, ax);
  } else {
    gfx->printf("ax:%+.1f ay:%+.1f az:%+.1f", ax, ay, az);
  }

  if (useCanvas) {
    canvas->flush();
  }

  // Periodic serial telemetry (every 3s)
  if (now - lastLogMs > 3000) {
    lastLogMs = now;
    Serial.printf("[STATUS] Touch=%s IMU=%s ax=%.2f ay=%.2f az=%.2f\n",
                  touchOk ? "OK" : "NO", imuOk ? "OK" : "NO", ax, ay, az);
  }

  delay(25);
}
