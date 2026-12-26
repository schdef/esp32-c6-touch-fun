# Cars Eyes — Animated Windshield Eyes for LEGO® Car

A full-bleed Pixar *Cars*-style animated cartoon-eyes windshield for the **Waveshare ESP32-C6-Touch-LCD-1.47** in wide landscape mode (**320×172**), built from [Issue #2](https://github.com/schdef/esp32-c6-touch-fun/issues/2).

## Previews (Rendered from Exact Firmware Code)

| Normal | Looking Right (IMU) | Turbo Squint | Dizzy Spirals |
| :---: | :---: | :---: | :---: |
| <img src="screenshots/01_normal.png" alt="Normal" width="190" /> | <img src="screenshots/02_look_right.png" alt="Look Right" width="190" /> | <img src="screenshots/03_turbo_squint.png" alt="Turbo Squint" width="190" /> | <img src="screenshots/04_dizzy_spiral.png" alt="Dizzy Spirals" width="190" /> |

| Left Wink | Happy | Sleepy | Surprised | Color & OSD |
| :---: | :---: | :---: | :---: | :---: |
| <img src="screenshots/05_wink.png" alt="Wink" width="150" /> | <img src="screenshots/06_happy.png" alt="Happy" width="150" /> | <img src="screenshots/07_sleepy.png" alt="Sleepy" width="150" /> | <img src="screenshots/08_surprised.png" alt="Surprised" width="150" /> | <img src="screenshots/10_color_osd.png" alt="Yellow/Green OSD" width="150" /> |

## Features

- **Full-bleed 320×172 RGB565 software renderer** with anti-aliased curved eyelids, soft ambient occlusion under lids, layered irises with bounce light + dual specular dots, and a **glossy diagonal windshield reflection streak**.
- **QMI8658 6-axis IMU steering & reactions:**
  - Auto-calibrates the resting windshield mount angle on boot (works sloped inside a LEGO windshield or held flat!).
  - Pupils smoothly look into turns as the car tilts or steers.
  - Sustained acceleration or hard cornering triggers the determined **"turbo squint"** brow angle with tighter pupils and a moving top glass glint.
  - Bumps, crashes (`> 1.85 g` or free-fall `< 0.35 g`), and rollovers (upside down `≥ 200 ms`) trigger **spinning spiral dizzy eyes**, damped shake, and cartoon impact sparkles.
- **Zero-clutter OSD:** Minimal German pill badge briefly appears at the bottom when changing eye color, mood, car body paint, or IMU zeroing, then fades cleanly away.
- **NVS Persistence:** Selected eye color and car body paint color are saved automatically across reboots.

## Controls

| Input | Action |
| --- | --- |
| **Tap left eye** | Wink left eye |
| **Tap right eye** | Wink right eye |
| **Tap center bridge** | Blink (or wake early from dizzy spirals) |
| **Swipe left / right** *(or long-press ≥ 650 ms)* | Cycle **eye color** (`Blau`, `Grün`, `Amber`, `Rot`, `Violett`, `Cyan`) |
| **Swipe up / down** | Cycle **mood** (`Auto`, `Turbo`, `Froh`, `Müde`, `Staunen`, `Schwindel`) |
| **Press `BOOT` (GPIO 9)** | Re-zero IMU neutral mounting angle |
| **Hold `BOOT` ≥ 1.8 s** | Cycle **car body / eyelid paint** (`Rot`, `Gelb`, `Blau`, `Grün`, `Schwarz`, `Weiß`) |

## Mounting Orientation

- Default is **`LCD_ROTATION = 1`** (USB-C exits **right**, matching `sbahn_gernlinden`).
- To mount with USB-C exiting **left**, compile with `-DLCD_ROTATION=3` (touch and IMU steering signs flip automatically).

## Flash Prebuilt Binary

Once the Waveshare ESP32-C6-Touch-LCD-1.47 is connected via USB-C:

```bash
./cars_eyes/flash.sh
```

Or flash the merged image directly at offset `0x0`:

```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem101 --baud 921600 \
  write-flash 0x0 cars_eyes/bin/cars_eyes_esp32c6_merged.bin
```

*(The app-only image is also included at `cars_eyes/bin/cars_eyes.ino.bin` for offset `0x10000`, with checksums in `cars_eyes/bin/SHA256SUMS.txt`.)*

## Build from Source (`arduino-cli`)

Requires `esp32:esp32` core and `GFX Library for Arduino` (`arduino-cli lib install "GFX Library for Arduino"`):

```bash
arduino-cli compile \
  --fqbn "esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB" \
  cars_eyes

arduino-cli upload \
  --fqbn "esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB" \
  -p /dev/cu.usbmodem101 \
  cars_eyes
```

## Host-Side Unit Tests & Preview Renderer

```bash
./cars_eyes/tests/run_tests.sh
RENDER_PREVIEWS=1 ./cars_eyes/tests/run_tests.sh   # regenerates screenshots/*.png
```

## Files

- [`cars_eyes.ino`](cars_eyes.ino) — Main sketch, loop timing, and NVS color persistence
- [`board_hw_landscape.h`](board_hw_landscape.h) — Verified JD9853 LCD, AXS5106L touch, QMI8658 IMU, and `BOOT` button driver
- [`cars_logic.h`](cars_logic.h) — Pure C++17 state machine, IMU math, palettes, and fast fixed-point RGB565 renderer
- [`flash.sh`](flash.sh) — Cross-platform flasher (macOS & Linux) with SHA-256 verification
- [`bin/`](bin/) — Prebuilt `cars_eyes_esp32c6_merged.bin`, `cars_eyes.ino.bin`, and `SHA256SUMS.txt`
- [`tests/`](tests/) — Host-side C++ unit tests & pixel-exact PNG preview generator
- [`screenshots/`](screenshots/) — Rendered preview frames of expressions & OSD
