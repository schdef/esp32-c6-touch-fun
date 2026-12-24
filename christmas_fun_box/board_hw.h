#pragma once

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>

// ─── Verified Waveshare ESP32-C6-Touch-LCD-1.47 Pinout ──────────────────────
#define LCD_SCK        1
#define LCD_MOSI       2
#define SD_MISO        3
#define SD_CS          4
#define BOOT_BTN_PIN   9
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

// Set to 1 if touch X is mirrored relative to display on your unit
#define TOUCH_MIRROR_X 1

#define AXS5106L_ADDR  0x63
#define QMI8658_ADDR   0x6B

// ─── Festive RGB565 Color Palette ───────────────────────────────────────────
static const uint16_t C_BLACK      = 0x0000;
static const uint16_t C_WHITE      = 0xFFFF;
static const uint16_t C_NIGHT      = 0x0843;
static const uint16_t C_NIGHT_DEEP = 0x0022;
static const uint16_t C_SNOW       = 0xF7FF;
static const uint16_t C_ICE        = 0x9F1F;
static const uint16_t C_RED        = 0xE884;
static const uint16_t C_RED_DARK   = 0x9002;
static const uint16_t C_GREEN      = 0x1D86;
static const uint16_t C_GREEN_DARK = 0x0B23;
static const uint16_t C_GOLD       = 0xFEA0;
static const uint16_t C_YELLOW     = 0xFFE0;
static const uint16_t C_ORANGE     = 0xFC00;
static const uint16_t C_CYAN       = 0x07FF;
static const uint16_t C_MAGENTA    = 0xF81F;
static const uint16_t C_SKIN       = 0xFD55;
static const uint16_t C_BROWN      = 0x6200;
static const uint16_t C_BROWN_DARK = 0x4100;
static const uint16_t C_GRAY       = 0x7BEF;
static const uint16_t C_GRAY_DARK  = 0x3186;
static const uint16_t C_NAVY       = 0x10A6;
static const uint16_t C_PANEL_BG   = 0x10C5;

// ─── Unified Input State (Updated Once Per Frame) ───────────────────────────
struct InputState {
  uint32_t now = 0;

  // Touch
  bool touching     = false;
  bool justPressed  = false;
  bool justReleased = false;
  bool wasTap       = false;
  bool swipeLeft    = false;
  bool swipeRight   = false;
  bool swipeUp      = false;
  bool swipeDown    = false;
  int16_t tx        = 0;
  int16_t ty        = 0;
  int16_t startX    = 0;
  int16_t startY    = 0;
  uint32_t pressMs  = 0;
  uint32_t holdMs   = 0;

  // IMU (QMI8658)
  bool imuOk        = false;
  float ax          = 0.0f; // raw accel X (g)
  float ay          = 0.0f; // raw accel Y (g)
  float az          = 1.0f; // raw accel Z (g)
  float smoothAx    = 0.0f; // smoothed tilt X
  float smoothAy    = 0.0f; // smoothed tilt Y
  float shakeMag    = 1.0f;
  bool shaken       = false;
  bool upsideDown   = false;

  // Hardware BOOT button (GPIO 9, active LOW)
  bool bootPressed  = false;
};

// ─── Hardware Manager ───────────────────────────────────────────────────────
class BoardHW {
public:
  Arduino_DataBus *bus    = nullptr;
  Arduino_GFX     *panel  = nullptr;
  Arduino_Canvas  *canvas = nullptr;
  Arduino_GFX     *gfx    = nullptr;

  bool useCanvas = false;
  bool touchOk   = false;
  bool imuOk     = false;

  void begin() {
    pinMode(SD_CS, OUTPUT);
    digitalWrite(SD_CS, HIGH);
    pinMode(BOOT_BTN_PIN, INPUT_PULLUP);

    SPI.begin(LCD_SCK, SD_MISO, LCD_MOSI, LCD_CS);
    bus   = new Arduino_HWSPI(LCD_DC, LCD_CS, LCD_SCK, LCD_MOSI);
    panel = new Arduino_ST7789(
      bus, LCD_RST, 0, false,
      LCD_W, LCD_H, LCD_COL_OFFSET, LCD_ROW_OFFSET, LCD_COL_OFFSET, LCD_ROW_OFFSET
    );
    panel->begin();
    lcdRegInit();

    ledcAttach(GFX_BL, 5000, 8);
    ledcWrite(GFX_BL, 230);

    canvas = new Arduino_Canvas(LCD_W, LCD_H, panel);
    if (canvas->begin(GFX_SKIP_OUTPUT_BEGIN)) {
      useCanvas = true;
      gfx = canvas;
    } else {
      gfx = panel;
    }

    Wire.begin(I2C_SDA, I2C_SCL);
    Wire.setClock(400000);
    initTouch();
    initImu();
  }

  void setBrightness(uint8_t level) {
    ledcWrite(GFX_BL, level);
  }

  void flush() {
    if (useCanvas) canvas->flush();
  }

  void pollInput(InputState &in) {
    uint32_t now = millis();
    in.now = now;
    in.justPressed  = false;
    in.justReleased = false;
    in.wasTap       = false;
    in.swipeLeft    = false;
    in.swipeRight   = false;
    in.swipeUp      = false;
    in.swipeDown    = false;
    in.shaken       = false;
    in.bootPressed  = false;

    // 1. BOOT button debounce
    bool btnNow = (digitalRead(BOOT_BTN_PIN) == LOW);
    if (btnNow && !prevBoot_ && (now - lastBootMs_ > 250)) {
      in.bootPressed = true;
      lastBootMs_ = now;
    }
    prevBoot_ = btnNow;

    // 2. Touch (with short release grace to avoid I2C polling dropouts)
    int16_t rx = 0, ry = 0;
    bool rawDown = readTouchRaw(rx, ry);
    if (rawDown) {
      lastSeenTouchMs_ = now;
      lastRx_ = rx;
      lastRy_ = ry;
    }
    bool down = rawDown || (prevTouch_ && (now - lastSeenTouchMs_ < 65));

    if (down && !prevTouch_) {
      in.justPressed = true;
      in.startX = lastRx_;
      in.startY = lastRy_;
      in.pressMs = now;
    } else if (!down && prevTouch_) {
      in.justReleased = true;
      int16_t dx = lastRx_ - in.startX;
      int16_t dy = lastRy_ - in.startY;
      uint32_t dur = now - in.pressMs;
      if (dur < 650 && abs(dx) >= 40 && abs(dx) > abs(dy) * 1.2f) {
        if (dx < 0) in.swipeLeft  = true;
        else        in.swipeRight = true;
      } else if (dur < 650 && abs(dy) >= 45 && abs(dy) > abs(dx) * 1.2f) {
        if (dy < 0) in.swipeUp   = true;
        else        in.swipeDown = true;
      } else if (abs(dx) < 22 && abs(dy) < 22 && dur < 500) {
        in.wasTap = true;
      }
    }

    in.touching = down;
    in.tx = lastRx_;
    in.ty = lastRy_;
    in.holdMs = down ? (now - in.pressMs) : 0;
    prevTouch_ = down;

    // 3. IMU
    in.imuOk = imuOk;
    if (imuOk) {
      float ax, ay, az;
      if (readAccelG(ax, ay, az)) {
        in.ax = ax;
        in.ay = ay;
        in.az = az;
        in.smoothAx = in.smoothAx * 0.72f + ax * 0.28f;
        in.smoothAy = in.smoothAy * 0.72f + ay * 0.28f;
        in.shakeMag = sqrtf(ax * ax + ay * ay + az * az);
        if (in.shakeMag > 1.85f && (now - lastShakeMs_ > 180)) {
          in.shaken = true;
          lastShakeMs_ = now;
        }
        // Track upright Y sign when held normally, detect 180-deg flip
        if (fabsf(in.smoothAy) > 0.65f) {
          if (uprightYSign_ == 0) {
            uprightYSign_ = (in.smoothAy > 0.0f) ? 1 : -1;
          }
          in.upsideDown = ((in.smoothAy * uprightYSign_) < -0.62f);
        } else {
          in.upsideDown = false;
        }
      }
    }
  }

  // Convert UTF-8 German umlauts & ß to single-byte CP437 codes used by glcdfont.h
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

  // Helper: draw UTF-8 text (with German umlauts mapped to CP437)
  void drawText(const char *txt, int16_t x, int16_t y, uint8_t size, uint16_t color) {
    char buf[96];
    utf8ToCp437(txt, buf, sizeof(buf));
    gfx->setTextSize(size);
    gfx->setTextColor(color);
    gfx->setCursor(x, y);
    gfx->print(buf);
  }

  // Helper: draw centered UTF-8 text (width measured after CP437 conversion)
  void drawCenteredText(const char *txt, int16_t y, uint8_t size, uint16_t color) {
    char buf[96];
    size_t len = utf8ToCp437(txt, buf, sizeof(buf));
    int16_t w = (int16_t)(len * 6 * size);
    int16_t x = (LCD_W - w) / 2;
    if (x < 0) x = 0;
    gfx->setTextSize(size);
    gfx->setTextColor(color);
    gfx->setCursor(x, y);
    gfx->print(buf);
  }

  // Helper: draw common top header bar with back "<" button
  // Returns true if user tapped the top-left Back button
  bool drawHeaderBar(const char *title, uint16_t bgCol, const InputState &in) {
    gfx->fillRect(0, 0, LCD_W, 24, bgCol);
    gfx->drawFastHLine(0, 24, LCD_W, C_GOLD);
    // Back pill (gold border keeps it crisp on dark-red headers too)
    gfx->fillRoundRect(3, 3, 28, 18, 4, C_RED_DARK);
    gfx->drawRoundRect(3, 3, 28, 18, 4, C_GOLD);
    gfx->setTextSize(1);
    gfx->setTextColor(C_WHITE);
    gfx->setCursor(14, 8);
    gfx->print("<");
    // Title
    drawCenteredText(title, 8, 1, C_GOLD);

    if (in.wasTap && in.tx < 42 && in.ty < 30) {
      return true;
    }
    return false;
  }

private:
  bool prevTouch_       = false;
  bool prevBoot_        = false;
  uint32_t lastBootMs_  = 0;
  uint32_t lastShakeMs_ = 0;
  uint32_t lastSeenTouchMs_ = 0;
  int8_t uprightYSign_  = 0;
  int16_t lastRx_ = 0, lastRy_ = 0;

  void lcdRegInit() {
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

  bool axsReadReg(uint8_t reg, uint8_t *buf, uint8_t len) {
    Wire.beginTransmission(AXS5106L_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(true) != 0) return false; // STOP required!
    uint8_t got = Wire.requestFrom((uint8_t)AXS5106L_ADDR, len);
    if (got < len) return false;
    for (uint8_t i = 0; i < len; i++) buf[i] = Wire.read();
    return true;
  }

  void initTouch() {
    pinMode(TOUCH_INT, INPUT_PULLUP);
    pinMode(TOUCH_RST, OUTPUT);
    digitalWrite(TOUCH_RST, HIGH); delay(10);
    digitalWrite(TOUCH_RST, LOW);  delay(200);
    digitalWrite(TOUCH_RST, HIGH); delay(300);
    uint8_t id[3] = {0};
    if (axsReadReg(0x08, id, 3) && id[0] != 0) {
      touchOk = true;
    }
  }

  bool readTouchRaw(int16_t &tx, int16_t &ty) {
    if (!touchOk) return false;
    uint8_t data[14] = {0};
    if (!axsReadReg(0x01, data, sizeof(data))) return false;
    if ((data[1] & 0x0F) == 0) return false;
    uint16_t rx = ((data[2] & 0x0F) << 8) | data[3];
    uint16_t ry = ((data[4] & 0x0F) << 8) | data[5];
#if TOUCH_MIRROR_X
    rx = (rx < LCD_W) ? (LCD_W - 1 - rx) : 0;
#endif
    tx = constrain((int16_t)rx, 0, LCD_W - 1);
    ty = constrain((int16_t)ry, 0, LCD_H - 1);
    return true;
  }

  bool qmiWriteReg(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(QMI8658_ADDR);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission(true) == 0;
  }

  bool qmiReadRegs(uint8_t reg, uint8_t *buf, uint8_t len) {
    Wire.beginTransmission(QMI8658_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(true) != 0) return false;
    uint8_t got = Wire.requestFrom((uint8_t)QMI8658_ADDR, len);
    if (got < len) return false;
    for (uint8_t i = 0; i < len; i++) buf[i] = Wire.read();
    return true;
  }

  void initImu() {
    uint8_t who = 0;
    if (qmiReadRegs(0x00, &who, 1) && who == 0x05) {
      qmiWriteReg(0x02, 0x40); // auto-increment
      qmiWriteReg(0x03, 0x23); // +/-8g @ 250Hz
      qmiWriteReg(0x08, 0x01); // enable accel
      delay(10);
      imuOk = true;
    }
  }

  bool readAccelG(float &ax, float &ay, float &az) {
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
};
