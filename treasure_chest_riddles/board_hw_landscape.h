#pragma once

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>

#include "chest_logic.h"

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

// Landscape 320x172
// rotation = 1 (ST7789 MX|MV): USB-C exits RIGHT. Touch: tx = ry, ty = rx.
// rotation = 3 (ST7789 MY|MV): USB-C exits LEFT.  Touch: tx = 319-ry, ty = 171-rx.
#ifndef LCD_ROTATION
#define LCD_ROTATION   1
#endif

#define PANEL_W        172
#define PANEL_H        320
#define LCD_W          320
#define LCD_H          172
#define LCD_COL_OFFSET 34
#define LCD_ROW_OFFSET 0

#define AXS5106L_ADDR  0x63
#define QMI8658_ADDR   0x6B

class ChestBoard {
public:
  Arduino_DataBus *bus    = nullptr;
  Arduino_GFX     *panel  = nullptr;
  Arduino_Canvas  *canvas = nullptr;
  uint16_t        *fb     = nullptr;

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
      PANEL_W, PANEL_H, LCD_COL_OFFSET, LCD_ROW_OFFSET, LCD_COL_OFFSET, LCD_ROW_OFFSET
    );
    panel->begin();
    lcdRegInit();
    panel->setRotation(LCD_ROTATION);

    ledcAttach(GFX_BL, 5000, 8);
    ledcWrite(GFX_BL, 240);

    canvas = new Arduino_Canvas(LCD_W, LCD_H, panel);
    if (canvas->begin(GFX_SKIP_OUTPUT_BEGIN)) {
      useCanvas = true;
      fb = canvas->getFramebuffer();
    } else {
      Serial.println("[LCD] WARN: Arduino_Canvas alloc failed, using fallback heap buffer");
      fb = (uint16_t *)malloc((size_t)LCD_W * LCD_H * sizeof(uint16_t));
    }

    Wire.begin(I2C_SDA, I2C_SCL);
    Wire.setClock(400000);
    initTouch();
    initImu();
  }

  void flush() {
    if (useCanvas) {
      canvas->flush();
    } else if (fb) {
      panel->draw16bitRGBBitmap(0, 0, fb, LCD_W, LCD_H);
    }
  }

  void pollInput(chest_logic::ChestInput &in) {
    uint32_t now = millis();
    in.nowMs        = now;
    in.justPressed  = false;
    in.justReleased = false;
    in.wasTap       = false;
    in.dragDx       = 0;
    in.dragDy       = 0;
    in.bootShort    = false;
    in.bootLong     = false;

    // 1. Physical BOOT button (short = Home, long >= 1.5s = Re-zero gyro / reset on launcher)
    bool btnNow = (digitalRead(BOOT_BTN_PIN) == LOW);
    if (btnNow && !prevBoot_) {
      bootDownMs_ = now;
      bootLongFired_ = false;
    } else if (btnNow && prevBoot_ && !bootLongFired_ && (now - bootDownMs_ >= 1500)) {
      in.bootLong = true;
      bootLongFired_ = true;
    } else if (!btnNow && prevBoot_) {
      if (!bootLongFired_ && (now - bootDownMs_ > 40)) {
        in.bootShort = true;
      }
    }
    prevBoot_ = btnNow;

    // 2. Capacitive Touch (AXS5106L with short release grace)
    int16_t rx = 0, ry = 0;
    bool rawDown = readTouch(rx, ry);
    if (rawDown) {
      lastSeenTouchMs_ = now;
      if (prevTouch_) {
        in.dragDx = rx - lastTx_;
        in.dragDy = ry - lastTy_;
      }
      lastTx_ = rx;
      lastTy_ = ry;
    }
    bool down = rawDown || (prevTouch_ && (now - lastSeenTouchMs_ < 65));

    if (down && !prevTouch_) {
      in.justPressed = true;
      startX_ = lastTx_;
      startY_ = lastTy_;
      pressMs_ = now;
    } else if (!down && prevTouch_) {
      in.justReleased = true;
      int16_t dx = lastTx_ - startX_;
      int16_t dy = lastTy_ - startY_;
      uint32_t dur = now - pressMs_;
      if (abs(dx) < 24 && abs(dy) < 24 && dur < 520) {
        in.wasTap = true;
      }
    }

    in.touching = down;
    in.tx = lastTx_;
    in.ty = lastTy_;
    prevTouch_ = down;

    // 3. Full 6-DOF QMI8658 (Accelerometer +/-8g + Gyroscope +/-512 dps)
    in.imuOk = imuOk;
    if (imuOk) {
      float ax = 0.0f, ay = 0.0f, az = 1.0f;
      float gx = 0.0f, gy = 0.0f, gz = 0.0f;
      if (readAccelGyro(ax, ay, az, gx, gy, gz)) {
        in.ax = ax;
        in.ay = ay;
        in.az = az;
        in.gx = gx - gyroBiasX_;
        in.gy = gy - gyroBiasY_;
        in.gz = gz - gyroBiasZ_;
      }
    }
  }

  void recalibrateGyroBias() {
    if (!imuOk) return;
    float sx = 0.0f, sy = 0.0f, sz = 0.0f;
    int got = 0;
    for (int i = 0; i < 24; i++) {
      float ax, ay, az, gx, gy, gz;
      if (readAccelGyro(ax, ay, az, gx, gy, gz)) {
        sx += gx; sy += gy; sz += gz;
        got++;
      }
      delay(4);
    }
    if (got > 0) {
      gyroBiasX_ = sx / got;
      gyroBiasY_ = sy / got;
      gyroBiasZ_ = sz / got;
      Serial.printf("[IMU] Gyro bias: gx=%.2f gy=%.2f gz=%.2f dps\n",
                    gyroBiasX_, gyroBiasY_, gyroBiasZ_);
    }
  }

private:
  bool prevTouch_           = false;
  int16_t startX_           = 0;
  int16_t startY_           = 0;
  int16_t lastTx_           = 0;
  int16_t lastTy_           = 0;
  uint32_t pressMs_         = 0;
  uint32_t lastSeenTouchMs_ = 0;

  bool prevBoot_            = false;
  bool bootLongFired_       = false;
  uint32_t bootDownMs_      = 0;

  float gyroBiasX_          = 0.0f;
  float gyroBiasY_          = 0.0f;
  float gyroBiasZ_          = 0.0f;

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
    if (Wire.endTransmission(true) != 0) return false; // STOP required on AXS5106L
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
      Serial.printf("[TOUCH] AXS5106L OK (ID: %02X %02X %02X)\n", id[0], id[1], id[2]);
    } else {
      Serial.println("[TOUCH] AXS5106L not found");
    }
  }

  bool readTouch(int16_t &tx, int16_t &ty) {
    if (!touchOk) return false;
    uint8_t data[14] = {0};
    if (!axsReadReg(0x01, data, sizeof(data))) return false;
    if ((data[1] & 0x0F) == 0) return false;
    uint16_t rx = ((data[2] & 0x0F) << 8) | data[3];
    uint16_t ry = ((data[4] & 0x0F) << 8) | data[5];
    if (!chest_logic::isRawTouchValid(rx, ry)) return false;
    chest_logic::mapTouchToLandscape(rx, ry, LCD_ROTATION, tx, ty);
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
      qmiWriteReg(0x02, 0x40); // CTRL1: address auto-increment
      qmiWriteReg(0x03, 0x23); // CTRL2: verified Waveshare accel +/-8g (8192 LSB/g)
      qmiWriteReg(0x04, 0x55); // CTRL3: Gyro +/-512 dps @ 250 Hz (64 LSB/dps)
      qmiWriteReg(0x08, 0x03); // CTRL7: Enable Accel (bit0) + Gyroscope (bit1)
      delay(40);
      imuOk = true;
      recalibrateGyroBias();
      Serial.println("[IMU] QMI8658 6-DOF OK (Accel + Gyro enabled)");
    } else {
      Serial.printf("[IMU] QMI8658 not found (WHO=0x%02X)\n", who);
    }
  }

  bool readAccelGyro(float &ax, float &ay, float &az, float &gx, float &gy, float &gz) {
    uint8_t raw[12];
    // Contiguous read: Accel 0x35..0x3A, Gyro 0x3B..0x40
    if (!qmiReadRegs(0x35, raw, 12)) return false;
    int16_t rax = (int16_t)(raw[0] | (raw[1] << 8));
    int16_t ray = (int16_t)(raw[2] | (raw[3] << 8));
    int16_t raz = (int16_t)(raw[4] | (raw[5] << 8));
    int16_t rgx = (int16_t)(raw[6] | (raw[7] << 8));
    int16_t rgy = (int16_t)(raw[8] | (raw[9] << 8));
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
