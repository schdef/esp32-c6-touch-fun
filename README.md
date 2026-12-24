# esp32-c6-touch-fun

Fun apps, festive demos, and hardware experiments for the **Waveshare ESP32-C6-Touch-LCD-1.47** (172×320 IPS capacitive touch display with 6-axis IMU).

## Hardware & Verified Pinout

This board uses the **ESP32-C6FH8** (8 MB flash, Wi-Fi 6, BT 5 LE) with a **JD9853** display driver, **AXS5106L** capacitive touch controller, and **QMI8658** 6-axis IMU.

| Peripheral | Signal | GPIO | Notes |
| --- | --- | --- | --- |
| **Display (JD9853, SPI)** | `LCD_SCK` | `1` | Shared SPI bus with TF card |
| | `LCD_MOSI` | `2` | Shared SPI bus with TF card |
| | `LCD_CS` | `14` | |
| | `LCD_DC` | `15` | |
| | `LCD_RST` | `22` | |
| | `LCD_BL` | `23` | PWM backlight |
| **TF Card (SPI)** | `SD_MISO` | `3` | |
| | `SD_CS` | `4` | Keep `HIGH` when unused |
| **Touch (AXS5106L, I²C)** | `TP_SDA` | `18` | Address `0x63` |
| | `TP_SCL` | `19` | 400 kHz |
| | `TP_RST` | `20` | |
| | `TP_INT` | `21` | |
| **IMU (QMI8658, I²C)** | `SDA / SCL` | `18 / 19` | Address `0x6B`, `8192 LSB/g` at ±8 g |

> **Hardware quirks handled in code:**
> - The **AXS5106L** NACKs repeated-start I²C reads, so register writes must end with `STOP` (`endTransmission(true)`) before issuing `requestFrom()`.
> - On this panel, raw touch X is mirrored relative to the JD9853 display, so coordinates are flipped (`LCD_W - 1 - rx`).
> - The **QMI8658** reports `8192 LSB/g` in the configured ±8 g mode (verified resting magnitude ~1.0 g).

---

## Apps

### [`hello_christmas`](hello_christmas/)

A festive hardware verification demo that exercises the display, capacitive touch screen, and IMU all at once:

<img src="hello_christmas/screenshot.png" alt="Hello Christmas Screenshot" width="260" />

- **Display (JD9853, 172×320 double-buffered canvas):** Animated Christmas tree with a pulsing golden star, twinkling ornaments, snowy hill, and falling snow.
- **IMU (QMI8658 @ `0x6B`):** Tilt the board left/right to steer the snowfall; shake it to trigger **Blizzard Mode**.
- **Touch (AXS5106L @ `0x63`):** Tap anywhere on the screen for a multi-color sparkle burst and touch ring (with corrected left/right X orientation).
- **Live diagnostics:** Bottom status bar shows `Touch:OK`/`IMU:OK`, last tap coordinates, and live X-axis acceleration; mirrored over USB serial at `115200` baud.

#### Flash prebuilt binary

Using the single merged image (`0x0`, ready to flash directly):

```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem101 --baud 921600 \
  write-flash 0x0 hello_christmas/bin/hello_christmas_esp32c6_merged.bin
```

*(The standalone application binary is also included at `hello_christmas/bin/hello_christmas.ino.bin` for flashing at offset `0x10000`.)*

#### Build & flash from source (`arduino-cli`)

Prerequisites:
- [`arduino-cli`](https://arduino.github.io/arduino-cli/)
- `esp32:esp32` board core (`https://espressif.github.io/arduino-esp32/package_esp32_index.json`)
- `GFX Library for Arduino` (`arduino-cli lib install "GFX Library for Arduino"`)

```bash
arduino-cli compile \
  --fqbn "esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB" \
  hello_christmas

arduino-cli upload \
  --fqbn "esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB" \
  -p /dev/cu.usbmodem101 \
  hello_christmas
```

## License

Licensed under the [Apache License 2.0](LICENSE).
