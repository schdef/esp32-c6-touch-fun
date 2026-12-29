#pragma once

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>
#include <math.h>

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

// Optional external piezo buzzer (not populated onboard; safe free GPIO)
#ifndef BUZZER_PIN
#define BUZZER_PIN     7
#endif

// Orientation: 0 = Portrait (172x320), 1 = Landscape (320x172, rotation 1)
#ifndef BOARD_LANDSCAPE
#define BOARD_LANDSCAPE 1
#endif

#define PANEL_W        172
#define PANEL_H        320
#if BOARD_LANDSCAPE
#define LCD_W          320
#define LCD_H          172
#else
#define LCD_W          172
#define LCD_H          320
#endif
#define LCD_COL_OFFSET 34
#define LCD_ROW_OFFSET 0

#define TOUCH_MIRROR_X 1
#define AXS5106L_ADDR  0x63
#define QMI8658_ADDR   0x6B

// ─── Color Helpers ──────────────────────────────────────────────────────────
static inline constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

static inline uint16_t lerpColor(uint16_t c1, uint16_t c2, float t) {
  if (t <= 0.0f) return c1;
  if (t >= 1.0f) return c2;
  int r1 = (c1 >> 11) & 0x1F, g1 = (c1 >> 5) & 0x3F, b1 = c1 & 0x1F;
  int r2 = (c2 >> 11) & 0x1F, g2 = (c2 >> 5) & 0x3F, b2 = c2 & 0x1F;
  int r = r1 + (int)((r2 - r1) * t + 0.5f);
  int g = g1 + (int)((g2 - g1) * t + 0.5f);
  int b = b1 + (int)((b2 - b1) * t + 0.5f);
  return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline uint16_t scaleColor(uint16_t c, float s) {
  if (s <= 0.0f) return 0;
  if (s >= 1.0f) return c;
  int r = (int)(((c >> 11) & 0x1F) * s);
  int g = (int)(((c >> 5) & 0x3F) * s);
  int b = (int)((c & 0x1F) * s);
  return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline float clampf(float v, float lo, float hi) {
  return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline float lerpf(float a, float b, float t) {
  return a + (b - a) * t;
}

static const uint16_t C_BLACK = 0x0000;
static const uint16_t C_WHITE = 0xFFFF;

// ─── Unified Input State (Updated Once Per Frame) ───────────────────────────
struct InputState {
  uint32_t now = 0;
  float dt     = 0.016f;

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
  int16_t prevTx    = 0;
  int16_t prevTy    = 0;
  uint32_t pressMs  = 0;
  uint32_t holdMs   = 0;

  // IMU (QMI8658 6-axis)
  bool imuOk        = false;
  float ax          = 0.0f;
  float ay          = 0.0f;
  float az          = 1.0f;
  float smoothAx    = 0.0f;
  float smoothAy    = 0.0f;
  float smoothAz    = 1.0f;
  float gx          = 0.0f; // deg/s
  float gy          = 0.0f;
  float gz          = 0.0f;
  float gyroMag     = 0.0f;

  // Screen-aligned tilt (-1..+1 typical range)
  float tiltX       = 0.0f;
  float tiltY       = 0.0f;

  // Motion impulses
  float shakeMag    = 1.0f;
  float accelDelta  = 0.0f;
  bool shaken       = false;
  bool stomped      = false;
  bool upsideDown   = false;
  bool justFlipped  = false;

  // Hardware BOOT button (GPIO 9, active LOW)
  bool bootPressed  = false;
  bool bootLong     = false;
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

  void begin(uint8_t brightness = 235) {
    pinMode(SD_CS, OUTPUT);
    digitalWrite(SD_CS, HIGH);
    pinMode(BOOT_BTN_PIN, INPUT_PULLUP);

    SPI.begin(LCD_SCK, SD_MISO, LCD_MOSI, LCD_CS);
    bus   = new Arduino_HWSPI(LCD_DC, LCD_CS, LCD_SCK, LCD_MOSI);
    panel = new Arduino_ST7789(
      bus, LCD_RST, 0, false,
      PANEL_W, PANEL_H, LCD_COL_OFFSET, LCD_ROW_OFFSET, LCD_COL_OFFSET, LCD_ROW_OFFSET
    );
    panel->begin();
    lcdRegInit();
#if BOARD_LANDSCAPE
    panel->setRotation(1); // ST7789 MX|MV: USB-C RIGHT, matches touch tx=ry, ty=rx
#else
    panel->setRotation(0);
#endif

    ledcAttach(GFX_BL, 5000, 8);
    ledcWrite(GFX_BL, brightness);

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
    if (lastPollMs_ == 0) {
      in.dt = 0.016f;
    } else {
      uint32_t elapsed = now - lastPollMs_;
      in.dt = clampf(elapsed * 0.001f, 0.004f, 0.100f);
    }
    lastPollMs_ = now;
    in.now = now;

    in.justPressed  = false;
    in.justReleased = false;
    in.wasTap       = false;
    in.swipeLeft    = false;
    in.swipeRight   = false;
    in.swipeUp      = false;
    in.swipeDown    = false;
    in.shaken       = false;
    in.stomped      = false;
    in.justFlipped  = false;
    in.bootPressed  = false;
    in.bootLong     = false;

    // 1. BOOT button short/long press debounce
    bool btnNow = (digitalRead(BOOT_BTN_PIN) == LOW);
    if (btnNow && !prevBoot_) {
      bootDownMs_ = now;
      bootLongFired_ = false;
    } else if (btnNow && prevBoot_ && !bootLongFired_ && (now - bootDownMs_ > 1100)) {
      in.bootLong = true;
      bootLongFired_ = true;
    } else if (!btnNow && prevBoot_) {
      if (!bootLongFired_ && (now - bootDownMs_ > 35) && (now - lastBootMs_ > 200)) {
        in.bootPressed = true;
        lastBootMs_ = now;
      }
    }
    prevBoot_ = btnNow;

    // 2. Capacitive touch with 65 ms dropout grace
    in.prevTx = lastRx_;
    in.prevTy = lastRy_;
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
      if (dur < 650 && abs(dx) >= 38 && abs(dx) > abs(dy) * 1.2f) {
        if (dx < 0) in.swipeLeft  = true;
        else        in.swipeRight = true;
      } else if (dur < 650 && abs(dy) >= 38 && abs(dy) > abs(dx) * 1.2f) {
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

    // 3. IMU (6-axis QMI8658)
    in.imuOk = imuOk;
    if (imuOk) {
      float ax, ay, az, gx, gy, gz;
      if (readImu6(ax, ay, az, gx, gy, gz)) {
        float dax = ax - prevAx_;
        float day = ay - prevAy_;
        float daz = az - prevAz_;
        in.accelDelta = firstImu_ ? 0.0f : sqrtf(dax * dax + day * day + daz * daz);
        prevAx_ = ax; prevAy_ = ay; prevAz_ = az;
        firstImu_ = false;

        in.ax = ax; in.ay = ay; in.az = az;
        in.gx = gx; in.gy = gy; in.gz = gz;
        in.gyroMag = sqrtf(gx * gx + gy * gy + gz * gz);

        in.smoothAx = in.smoothAx * 0.76f + ax * 0.24f;
        in.smoothAy = in.smoothAy * 0.76f + ay * 0.24f;
        in.smoothAz = in.smoothAz * 0.76f + az * 0.24f;

#if BOARD_LANDSCAPE
        in.tiltX = clampf(in.smoothAy, -1.2f, 1.2f);
        in.tiltY = clampf(-in.smoothAx, -1.2f, 1.2f);
#else
        in.tiltX = clampf(-in.smoothAx, -1.2f, 1.2f);
        in.tiltY = clampf(in.smoothAy, -1.2f, 1.2f);
#endif

        in.shakeMag = sqrtf(ax * ax + ay * ay + az * az);
        if ((in.shakeMag > 1.85f || in.accelDelta > 0.95f) && (now - lastShakeMs_ > 220)) {
          in.shaken = true;
          lastShakeMs_ = now;
        }
        if ((in.shakeMag > 2.25f || in.accelDelta > 1.35f) && (now - lastStompMs_ > 350)) {
          in.stomped = true;
          lastStompMs_ = now;
        }

        // Flip / upside-down detection works for both upright & flat mounting
        if (fabsf(in.tiltY) > 0.62f) {
          if (uprightYSign_ == 0) {
            uprightYSign_ = (in.tiltY > 0.0f) ? 1 : -1;
          }
          in.upsideDown = ((in.tiltY * uprightYSign_) < -0.60f);
        } else if (fabsf(in.smoothAz) > 0.72f) {
          if (uprightZSign_ == 0) {
            uprightZSign_ = (in.smoothAz > 0.0f) ? 1 : -1;
          }
          in.upsideDown = ((in.smoothAz * uprightZSign_) < -0.65f);
        } else {
          in.upsideDown = false;
        }

        if (in.upsideDown && !prevUpsideDown_ && (now - lastFlipMs_ > 600)) {
          in.justFlipped = true;
          lastFlipMs_ = now;
        }
        prevUpsideDown_ = in.upsideDown;
      }
    }
  }

  // Convert UTF-8 German umlauts & ß to CP437 for glcdfont.h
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

  void drawText(const char *txt, int16_t x, int16_t y, uint8_t size, uint16_t color) {
    char buf[96];
    utf8ToCp437(txt, buf, sizeof(buf));
    gfx->setTextSize(size);
    gfx->setTextColor(color);
    gfx->setCursor(x, y);
    gfx->print(buf);
  }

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

  void drawThickLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t r, uint16_t col) {
    int16_t dx = x1 - x0;
    int16_t dy = y1 - y0;
    int steps = max(abs(dx), abs(dy));
    if (steps == 0) {
      gfx->fillCircle(x0, y0, r, col);
      return;
    }
    int stepSize = max(1, r / 2 + 1);
    for (int i = 0; i <= steps; i += stepSize) {
      int16_t x = x0 + (dx * i) / steps;
      int16_t y = y0 + (dy * i) / steps;
      gfx->fillCircle(x, y, r, col);
    }
    gfx->fillCircle(x1, y1, r, col);
  }

  void drawSpiral(int16_t cx, int16_t cy, float maxR, float phase, uint16_t col, int16_t thick = 1) {
    float prevX = cx, prevY = cy;
    const int segs = 34;
    for (int i = 1; i <= segs; i++) {
      float t = (float)i / (float)segs;
      float r = t * maxR;
      float ang = phase + t * 14.5f;
      float px = cx + cosf(ang) * r;
      float py = cy + sinf(ang) * r;
      if (thick <= 1) {
        gfx->drawLine((int16_t)prevX, (int16_t)prevY, (int16_t)px, (int16_t)py, col);
      } else {
        drawThickLine((int16_t)prevX, (int16_t)prevY, (int16_t)px, (int16_t)py, thick - 1, col);
      }
      prevX = px;
      prevY = py;
    }
  }

private:
  uint32_t lastPollMs_      = 0;
  bool prevTouch_           = false;
  bool prevBoot_            = false;
  bool bootLongFired_       = false;
  uint32_t bootDownMs_      = 0;
  uint32_t lastBootMs_      = 0;
  uint32_t lastShakeMs_     = 0;
  uint32_t lastStompMs_     = 0;
  uint32_t lastFlipMs_      = 0;
  uint32_t lastSeenTouchMs_ = 0;
  bool firstImu_            = true;
  bool prevUpsideDown_      = false;
  float prevAx_ = 0.0f, prevAy_ = 0.0f, prevAz_ = 1.0f;
  int8_t uprightYSign_      = 0;
  int8_t uprightZSign_      = 0;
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
#if BOARD_LANDSCAPE
    // Portrait px = 171 - rx, py = ry; rotation=1 -> tx = ry, ty = rx
    tx = constrain((int16_t)ry, 0, LCD_W - 1);
    ty = constrain((int16_t)rx, 0, LCD_H - 1);
#else
#if TOUCH_MIRROR_X
    rx = (rx < PANEL_W) ? (PANEL_W - 1 - rx) : 0;
#endif
    tx = constrain((int16_t)rx, 0, LCD_W - 1);
    ty = constrain((int16_t)ry, 0, LCD_H - 1);
#endif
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
      qmiWriteReg(0x03, 0x23); // Accel ±8g @ 250 Hz (8192 LSB/g)
      qmiWriteReg(0x04, 0x53); // Gyro ±512 dps @ 250 Hz (64 LSB/dps)
      qmiWriteReg(0x08, 0x03); // Enable accel + gyro
      delay(15);
      imuOk = true;
    }
  }

  bool readImu6(float &ax, float &ay, float &az, float &gx, float &gy, float &gz) {
    uint8_t raw[12];
    if (!qmiReadRegs(0x35, raw, 12)) return false;
    int16_t rax = (int16_t)(raw[0]  | (raw[1]  << 8));
    int16_t ray = (int16_t)(raw[2]  | (raw[3]  << 8));
    int16_t raz = (int16_t)(raw[4]  | (raw[5]  << 8));
    int16_t rgx = (int16_t)(raw[6]  | (raw[7]  << 8));
    int16_t rgy = (int16_t)(raw[8]  | (raw[9]  << 8));
    int16_t rgz = (int16_t)(raw[10] | (raw[11] << 8));
    ax = rax / 8192.0f;
    ay = ray / 8192.0f;
    az = raz / 8192.0f;
    gx = rgx / 64.0f;
    gy = rgy / 64.0f;
    gz = rgz / 64.0f;
    return true;
  }
};
