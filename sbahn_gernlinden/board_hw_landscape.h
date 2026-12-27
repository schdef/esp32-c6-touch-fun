#pragma once

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>

#include "sbahn_logic.h"
#include "sbahn_fonts.h"

// ─── Verifizierte Pins Waveshare ESP32-C6-Touch-LCD-1.47 ────────────────────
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
// rotation = 1 (ST7789 MX|MV): rotates portrait 90 deg CCW -> USB-C exits RIGHT
//   into Proposal 1's cantilever mast. Touch mapping: tx = ry, ty = rx.
// rotation = 3 (ST7789 MY|MV): USB-C exits LEFT. Touch: tx = 319-ry, ty = 171-rx.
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

// ─── DB / MVV RGB565 Palette ────────────────────────────────────────────────
static inline constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

static const uint16_t COL_HEADER_BG  = rgb565(0x0A, 0x1E, 0x5E); // DB Navy
static const uint16_t COL_HEADER_LN  = rgb565(0x3B, 0x82, 0xF6);
static const uint16_t COL_BTN_BG     = rgb565(0x1E, 0x3A, 0x8A);
static const uint16_t COL_BTN_ACTIVE = rgb565(0x25, 0x63, 0xEB);
static const uint16_t COL_BTN_BORDER = rgb565(0x93, 0xC5, 0xFD);
static const uint16_t COL_SCREEN_BG  = rgb565(0x09, 0x11, 0x22);
static const uint16_t COL_ROW_EVEN   = rgb565(0x0B, 0x14, 0x28);
static const uint16_t COL_ROW_ODD    = rgb565(0x0F, 0x1A, 0x33);
static const uint16_t COL_ROW_MINOR  = rgb565(0x26, 0x1C, 0x06);
static const uint16_t COL_ROW_MAJOR  = rgb565(0x2B, 0x0D, 0x11);
static const uint16_t COL_ROW_CANCEL = rgb565(0x38, 0x0B, 0x10);
static const uint16_t COL_DIVIDER    = rgb565(0x1E, 0x29, 0x3B);
static const uint16_t COL_FOOTER_BG  = rgb565(0x06, 0x0D, 0x1A);

static const uint16_t COL_S3_PURPLE  = rgb565(0x7B, 0x1F, 0xA2);
static const uint16_t COL_WHITE      = 0xFFFF;
static const uint16_t COL_BLACK      = 0x0000;
static const uint16_t COL_MUTED      = rgb565(0x94, 0xA3, 0xB8);
static const uint16_t COL_GREEN      = rgb565(0x22, 0xC5, 0x5E);
static const uint16_t COL_AMBER      = rgb565(0xF5, 0x9E, 0x0B);
static const uint16_t COL_AMBER_TXT  = rgb565(0xFC, 0xD3, 0x4D);
static const uint16_t COL_RED        = rgb565(0xEF, 0x44, 0x44);
static const uint16_t COL_RED_DARK   = rgb565(0xDC, 0x26, 0x26);
static const uint16_t COL_CYAN       = rgb565(0x67, 0xE8, 0xF9);

class SBahnBoard {
public:
  Arduino_DataBus *bus    = nullptr;
  Arduino_GFX     *panel  = nullptr;
  Arduino_Canvas  *canvas = nullptr;
  Arduino_GFX     *gfx    = nullptr;

  bool useCanvas = false;
  bool touchOk   = false;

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
    ledcWrite(GFX_BL, 235);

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
  }

  void flush() {
    if (useCanvas) canvas->flush();
  }

  bool readTouch(int16_t &tx, int16_t &ty) {
    if (!touchOk) return false;
    uint8_t data[14] = {0};
    if (!axsReadReg(0x01, data, sizeof(data))) return false;
    if ((data[1] & 0x0F) == 0) return false;
    uint16_t rx = ((data[2] & 0x0F) << 8) | data[3];
    uint16_t ry = ((data[4] & 0x0F) << 8) | data[5];
    if (!sbahn_logic::isRawTouchValid(rx, ry)) return false;
    sbahn_logic::mapTouchToLandscape(rx, ry, LCD_ROTATION, tx, ty);
    return true;
  }

  static size_t utf8ToCp437(const char *src, char *dst, size_t dstSize) {
    return sbahn_logic::utf8ToCp437(src, dst, dstSize);
  }

  void drawText(const char *txt, int16_t x, int16_t y, uint8_t size, uint16_t col) {
    char buf[96];
    utf8ToCp437(txt, buf, sizeof(buf));
    gfx->setTextSize(size);
    gfx->setTextColor(col);
    gfx->setCursor(x, y);
    gfx->print(buf);
  }

  void drawCenteredIn(const char *txt, int16_t x, int16_t w, int16_t y, uint8_t size, uint16_t col) {
    char buf[96];
    size_t len = utf8ToCp437(txt, buf, sizeof(buf));
    int16_t tw = (int16_t)(len * 6 * size);
    int16_t tx = x + (w - tw) / 2;
    if (tx < x) tx = x;
    gfx->setTextSize(size);
    gfx->setTextColor(col);
    gfx->setCursor(tx, y);
    gfx->print(buf);
  }

  // ─── Anti-aliased 4-bit RGB565 Bitmap Font Renderer (sbahn_fonts.h) ────────
  static uint16_t nextUtf8Codepoint(const char *&s) {
    const uint8_t *p = (const uint8_t *)s;
    if (!*p) return 0;
    if (p[0] < 0x80) { s += 1; return p[0]; }
    if ((p[0] & 0xE0) == 0xC0 && p[1] != 0) {
      uint16_t cp = ((uint16_t)(p[0] & 0x1F) << 6) | (p[1] & 0x3F);
      s += 2;
      return cp;
    }
    if ((p[0] & 0xF0) == 0xE0 && p[1] != 0 && p[2] != 0) {
      uint16_t cp = ((uint16_t)(p[0] & 0x0F) << 12) | ((uint16_t)(p[1] & 0x3F) << 6) | (p[2] & 0x3F);
      s += 3;
      return cp;
    }
    s += 1;
    return '?';
  }

  static const SBahnGlyph *findGlyph(const SBahnFont &font, uint16_t cp) {
    // Fast ASCII index for 0x20..0x7E
    if (cp >= 0x20 && cp <= 0x7E) {
      return &font.glyphs[cp - 0x20];
    }
    for (uint16_t i = 95; i < font.glyphCount; i++) {
      if (font.glyphs[i].codepoint == cp) return &font.glyphs[i];
    }
    return &font.glyphs[0]; // space fallback
  }

  static int16_t measureAAText(const SBahnFont &font, const char *txt) {
    int16_t w = 0;
    const char *p = txt ? txt : "";
    while (*p) {
      uint16_t cp = nextUtf8Codepoint(p);
      w += findGlyph(font, cp)->advance;
    }
    return w;
  }

  static inline uint16_t blendRgb565(uint16_t bg, uint16_t fg, uint8_t alpha15) {
    if (alpha15 == 0) return bg;
    if (alpha15 >= 15) return fg;
    uint32_t br = (bg >> 11) & 0x1F;
    uint32_t bgc = (bg >> 5) & 0x3F;
    uint32_t bb = bg & 0x1F;
    uint32_t fr = (fg >> 11) & 0x1F;
    uint32_t fgc = (fg >> 5) & 0x3F;
    uint32_t fb = fg & 0x1F;
    uint32_t r = (br * (15 - alpha15) + fr * alpha15 + 7) / 15;
    uint32_t g = (bgc * (15 - alpha15) + fgc * alpha15 + 7) / 15;
    uint32_t b = (bb * (15 - alpha15) + fb * alpha15 + 7) / 15;
    return (uint16_t)((r << 11) | (g << 5) | b);
  }

  void drawAAText(const SBahnFont &font, const char *txt, int16_t x, int16_t boxY, int16_t boxH, uint16_t col, int16_t maxRightX = LCD_W) {
    if (!txt) return;
    int16_t baseline = boxY + (boxH + (int16_t)font.capHeight) / 2;
    int16_t cellTop  = baseline - (int16_t)font.ascent;
    int16_t cursorX  = x;
    uint16_t *fb     = useCanvas ? canvas->getFramebuffer() : nullptr;

    const char *p = txt;
    while (*p) {
      uint16_t cp = nextUtf8Codepoint(p);
      const SBahnGlyph *g = findGlyph(font, cp);
      if (cursorX + g->advance > maxRightX) break;

      int16_t gx0 = cursorX + g->xOffset;
      int16_t gy0 = cellTop + g->yOffset;
      uint32_t pxIdx = 0;

      for (uint8_t row = 0; row < g->height; row++) {
        int16_t py = gy0 + row;
        for (uint8_t colIdx = 0; colIdx < g->width; colIdx++, pxIdx++) {
          uint8_t byteVal = font.bitmap[g->offset + (pxIdx >> 1)];
          uint8_t a = (pxIdx & 1) ? (byteVal & 0x0F) : (byteVal >> 4);
          if (a == 0) continue;
          int16_t px = gx0 + colIdx;
          if (px < 0 || px >= LCD_W || py < 0 || py >= LCD_H) continue;
          if (fb) {
            uint16_t &dst = fb[(int32_t)py * LCD_W + px];
            dst = blendRgb565(dst, col, a);
          } else if (a >= 8) {
            gfx->drawPixel(px, py, col);
          }
        }
      }
      cursorX += g->advance;
    }
  }

  void drawAACenteredIn(const SBahnFont &font, const char *txt, int16_t x, int16_t w, int16_t boxY, int16_t boxH, uint16_t col) {
    int16_t tw = measureAAText(font, txt);
    int16_t tx = x + (w - tw) / 2;
    if (tx < x) tx = x;
    drawAAText(font, txt, tx, boxY, boxH, col, x + w);
  }

private:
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
    if (Wire.endTransmission(true) != 0) return false;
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
      Serial.println("[TOUCH] AXS5106L nicht gefunden");
    }
  }
};
