# Treasure Chest Riddles (*Schatztruhe*) — 5-in-1 Gyroscope + Touch Puzzle Box

An eye-free **5-in-1 interactive treasure chest escape-box suite** for the **Waveshare ESP32-C6-Touch-LCD-1.47** (**320×172** landscape), combining **all 5 treasure-chest riddle mechanics** in a single unified app with persistent NVS seal tracking and a **Grand Vault Finale**.

## Rendered Firmware Screenshots (Exact 320×172 Code Output)

| Vault Launcher | 1. Tresor-Schloss | 2. Kompass-Siegel | 3. Zahnrad-Labyrinth |
| :---: | :---: | :---: | :---: |
| <img src="screenshots/00_launcher.png" alt="Vault Launcher" width="190" /> | <img src="screenshots/01_safe_dial.png" alt="Safe Dial Lock" width="190" /> | <img src="screenshots/02_compass_rune.png" alt="Compass Rune Seal" width="190" /> | <img src="screenshots/03_gear_maze.png" alt="Clockwork Gear Maze" width="190" /> |

| 4. Runen-Cipher | 5. Alchemisten-Waage | Vault Unlocked Finale |
| :---: | :---: | :---: |
| <img src="screenshots/04_rune_cipher.png" alt="Rune Cipher" width="210" /> | <img src="screenshots/05_alchemy_scale.png" alt="Alchemy Scale" width="210" /> | <img src="screenshots/06_vault_unlocked.png" alt="Vault Unlocked" width="210" /> |

## The 5 Riddles (Controls & Mechanics)

| # | Game | Gyroscope / IMU Action | Touch Action | Goal |
| --- | --- | --- | --- | --- |
| 1 | **Tresor-Schloss** *(Safe Dial)* | Twist the chest left/right (gyro Z-yaw) to spin the Roman-numeral brass dial | Drag dial as fallback; tap golden **Keyhole** button (bottom-right) to submit | Match 3 alternating Roman targets (`R III → L IX → R VI`) to light all 3 emerald jewels |
| 2 | **Kompass-Siegel** *(Compass Rune)* | Rotate/tilt steadily to aim the compass needle at the hinted rune (sharp jolts scramble charge!) | Hold the **emerald gemstone** (bottom-right) to charge & fuse each ring | Fuse all 3 astrolabe seal shards (`Stern`, `Sonne`, `Anker`) |
| 3 | **Zahnrad-Labyrinth** *(Gear Maze)* | Tilt & twist to roll the silver-gold key-sphere through concentric rotating gear gaps | Hold left copper lever (**`HALT`**) to freeze outer gear; right (**`RUECK`**) to reverse inner gear | Drop all 3 central brass keyhole pin tumblers |
| 4 | **Runen-Cipher** *(Tile Cipher)* | Tilt/angle the chest to sweep a diagonal **gold hologram light beam** revealing target dots | Tap any carved `4×2` tile to rotate `90°` clockwise | Connect live BFS turquoise energy from **Sun gem (left)** to **Chest Seal (right)** |
| 5 | **Alchemisten-Waage** *(Alchemy Scale)* | Tip left/right to pour shimmering liquid between adjacent flasks | Touch & hold a flask valve cap (`RUBIN`, `SMARAGD`, `SAPHIR`) to open pouring | Balance Left = Right **and** Emerald at `50%` marker for `1.5 s` |

## Global Controls

- **Top-left `<` button** *(or short `BOOT` / GPIO 9 press)*: Return to the **Vault Launcher** anytime.
- **Hold `BOOT` ≥ 1.5 s** *(inside a puzzle)*: Re-calibrate neutral angle and refresh gyroscope zero-bias.
- **Hold `BOOT` ≥ 1.5 s** *(on the Launcher)*: Lock & reset all 5 solved seals.
- **NVS persistence:** Solved seals are saved automatically across reboots. Solve all 5 to trigger the **Grand Vault Finale** (`SCHATZ OFFEN!`) with elapsed solve time and replay button.

## Concept Mockups

| 1. Safe Dial | 2. Compass Rune | 3. Gear Maze | 4. Rune Cipher | 5. Alchemy Scale |
| :---: | :---: | :---: | :---: | :---: |
| <img src="mockups/01_safe_dial_mockup.jpg" alt="Safe Dial Mockup" width="160" /> | <img src="mockups/02_compass_rune_mockup.jpg" alt="Compass Rune Mockup" width="90" /> | <img src="mockups/03_gear_maze_mockup.jpg" alt="Gear Maze Mockup" width="160" /> | <img src="mockups/04_rune_cipher_mockup.jpg" alt="Rune Cipher Mockup" width="160" /> | <img src="mockups/05_alchemy_scale_mockup.jpg" alt="Alchemy Scale Mockup" width="90" /> |

*(Note: All 5 games are unified in **landscape `320×172`** in the firmware so the board mounts comfortably in a single treasure-chest enclosure without rotating the hardware between riddles.)*

## 6-DOF QMI8658 Gyroscope Notes

- Enables **both accelerometer and gyroscope** (`CTRL1 = 0x40`, `CTRL2 = 0x23` ±8 g, `CTRL3 = 0x55` ±512 dps @ 250 Hz / `64 LSB/dps`, `CTRL7 = 0x03`).
- Reads contiguous 12 bytes (`0x35–0x40`) and performs a 24-sample startup gyroscope bias calibration so dials and compass needles stay rock-steady when idle.
- Default orientation is **`LCD_ROTATION = 1`** (USB-C exits right). Build with `-DLCD_ROTATION=3` to flip USB-C left (touch and IMU signs flip automatically).

## Flash Prebuilt Binary

Once the Waveshare ESP32-C6-Touch-LCD-1.47 is connected via USB-C:

```bash
./treasure_chest_riddles/flash.sh
```

Or flash directly at offset `0x0`:

```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem101 --baud 921600 \
  write-flash 0x0 treasure_chest_riddles/bin/treasure_chest_riddles_esp32c6_merged.bin
```

*(App-only image at `treasure_chest_riddles/bin/treasure_chest_riddles.ino.bin` for offset `0x10000`; SHA-256 checksums in `treasure_chest_riddles/bin/SHA256SUMS.txt`.)*

## Build & Test

```bash
# Host-side unit tests + regenerate exact PNG screenshots
RENDER_PREVIEWS=1 ./treasure_chest_riddles/tests/run_tests.sh

# Compile from source (requires esp32:esp32 core + GFX Library for Arduino)
arduino-cli compile \
  --fqbn "esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB" \
  treasure_chest_riddles
```

## Files

- [`treasure_chest_riddles.ino`](treasure_chest_riddles.ino) — Main sketch, loop pacing, and NVS persistence
- [`board_hw_landscape.h`](board_hw_landscape.h) — JD9853 LCD, AXS5106L touch, full 6-DOF QMI8658 accel+gyro driver, and `BOOT` button
- [`chest_render.h`](chest_render.h) — Shared fast fixed-point RGB565 textures, icons, rune glyphs, and font primitives
- [`chest_logic.h`](chest_logic.h) — Pure C++17 state machines & renderers for Launcher, all 5 riddles, and Vault Finale
- [`flash.sh`](flash.sh) — Cross-platform flasher (macOS & Linux) with SHA-256 verification
- [`bin/`](bin/) — Prebuilt `treasure_chest_riddles_esp32c6_merged.bin`, `treasure_chest_riddles.ino.bin`, and `SHA256SUMS.txt`
- [`screenshots/`](screenshots/) — Rendered pixel-exact 320×172 PNG screenshots
- [`mockups/`](mockups/) — Original concept mockups for all 5 riddle proposals
- [`tests/`](tests/) — Host-side C++17 unit tests & PNG preview renderer
