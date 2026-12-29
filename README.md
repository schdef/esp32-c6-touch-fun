# esp32-c6-touch-fun

Fun apps, festive demos, and hardware experiments for the **Waveshare ESP32-C6-Touch-LCD-1.47** (172×320 IPS capacitive touch display with 6-axis IMU).

> Note: Repository documentation is in English. The current on-device UI for `christmas_fun_box` and `hello_christmas` is localized in German (with full CP437 umlaut support for `ä, ö, ü, Ä, Ö, Ü, ß`).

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
| **Button** | `BOOT` | `9` | Active `LOW`, used as Home shortcut |

> **Hardware quirks handled in code:**
> - The **AXS5106L** NACKs repeated-start I²C reads, so register writes must end with `STOP` (`endTransmission(true)`) before issuing `requestFrom()`.
> - On this panel, raw touch X is mirrored relative to the JD9853 display, so coordinates are flipped (`LCD_W - 1 - rx`).
> - The **QMI8658** reports `8192 LSB/g` in the configured ±8 g mode (verified resting magnitude ~1.0 g).
> - German umlauts (`ä, ö, ü, Ä, Ö, Ü, ß`) are mapped automatically from UTF-8 to `glcdfont.h` CP437 glyphs via `utf8ToCp437()`.

---

## Apps

### [`treasure_chest_riddles`](treasure_chest_riddles/)

An eye-free **5-in-1 treasure chest escape-box suite** (**320×172** landscape) combining **5 distinct gyroscope + touch riddles** into one unified app with NVS seal persistence and a **Grand Vault Finale**.

| Vault Launcher | 1. Tresor-Schloss | 2. Kompass-Siegel | 3. Zahnrad-Labyrinth |
| :---: | :---: | :---: | :---: |
| <img src="treasure_chest_riddles/screenshots/00_launcher.png" alt="Treasure Chest Launcher" width="185" /> | <img src="treasure_chest_riddles/screenshots/01_safe_dial.png" alt="Safe Dial Lock" width="185" /> | <img src="treasure_chest_riddles/screenshots/02_compass_rune.png" alt="Compass Rune Seal" width="185" /> | <img src="treasure_chest_riddles/screenshots/03_gear_maze.png" alt="Gear Maze" width="185" /> |

| 4. Runen-Cipher | 5. Alchemisten-Waage | Vault Unlocked Finale |
| :---: | :---: | :---: |
| <img src="treasure_chest_riddles/screenshots/04_rune_cipher.png" alt="Rune Cipher" width="210" /> | <img src="treasure_chest_riddles/screenshots/05_alchemy_scale.png" alt="Alchemy Scale" width="210" /> | <img src="treasure_chest_riddles/screenshots/06_vault_unlocked.png" alt="Vault Unlocked" width="210" /> |

- **All 5 riddles in one box:** *Tresor-Schloss* (gyro Roman safe dial), *Kompass-Siegel* (steady astrolabe rune lock), *Zahnrad-Labyrinth* (tilt gear maze + pause/reverse levers), *Runen-Cipher* (BFS circuit tiles + gyro hologram clues), and *Alchemisten-Waage* (balance beam + touch-and-tilt potion pouring).
- **Full 6-DOF QMI8658:** Enables both accelerometer and gyroscope (`±512 dps`, startup bias calibration); hold `BOOT` (`≥ 1.5 s`) inside a puzzle to re-zero or on the launcher to reset progress.
- **Quick flash:** `./treasure_chest_riddles/flash.sh` (verifies `bin/SHA256SUMS.txt` and flashes `treasure_chest_riddles_esp32c6_merged.bin` at `0x0`). See [`treasure_chest_riddles/README.md`](treasure_chest_riddles/README.md) for controls, concept mockups, and host-side tests.

---

### [`cars_eyes`](cars_eyes/)

A full-bleed Pixar *Cars*-style animated cartoon-eyes windshield (**320×172** landscape, built for [Issue #2](https://github.com/schdef/esp32-c6-touch-fun/issues/2)) designed to mount inside a custom LEGO® racing car.

| Normal | Looking Right (IMU) | Turbo Squint | Dizzy Spirals |
| :---: | :---: | :---: | :---: |
| <img src="cars_eyes/screenshots/01_normal.png" alt="Cars Eyes Normal" width="185" /> | <img src="cars_eyes/screenshots/02_look_right.png" alt="Cars Eyes Look Right" width="185" /> | <img src="cars_eyes/screenshots/03_turbo_squint.png" alt="Cars Eyes Turbo Squint" width="185" /> | <img src="cars_eyes/screenshots/04_dizzy_spiral.png" alt="Cars Eyes Dizzy" width="185" /> |

- **Smooth animated eyelids & glass sheen:** Anti-aliased curved painted eyelids, layered irises with bounce glow & dual specular highlights, and a dynamic glossy diagonal windshield reflection streak.
- **QMI8658 IMU reactions:** Auto-calibrates resting windshield angle on boot; pupils steer into turns, sustained acceleration triggers a **"turbo squint"**, and bumps/crashes/rollovers trigger spinning **dizzy spiral eyes** with impact sparkles.
- **Touch & `BOOT` controls:** Tap left/right eye to **wink**, tap center to **blink** (or wake from dizzy), swipe left/right (or long-press) for **6 eye colors**, swipe up/down for **6 moods**, short-press `BOOT` to re-zero IMU, hold `BOOT` (≥ 1.8 s) for **6 car body paint colors** (saved in NVS).
- **Quick flash:** `./cars_eyes/flash.sh` (verifies `cars_eyes/bin/SHA256SUMS.txt` and flashes `cars_eyes/bin/cars_eyes_esp32c6_merged.bin` at `0x0`). See [`cars_eyes/README.md`](cars_eyes/README.md) for full details and host-side tests.

---

### Interactive LEGO® & Toy Apps (`#1`, `#3`–`#10`)

Nine additional self-contained Arduino apps implementing feature issues [#1](https://github.com/schdef/esp32-c6-touch-fun/issues/1) and [#3](https://github.com/schdef/esp32-c6-touch-fun/issues/3)–[#10](https://github.com/schdef/esp32-c6-touch-fun/issues/10) (alongside [`cars_eyes`](cars_eyes/) above for [#2](https://github.com/schdef/esp32-c6-touch-fun/issues/2)) with full **QMI8658 6-axis IMU** (accel + gyro), **AXS5106L capacitive touch**, verified landscape orientation (`rotation = 1`, USB-C right), and **BOOT (GPIO 9)** interactivity. Each folder contains standalone source code (`<app>.ino` + `board_hw.h`), a `mockup.jpg` preview, and ready-to-flash prebuilt binaries with verified `bin/SHA256SUMS.txt` (`bin/<app>.ino.bin` and compact `bin/<app>_esp32c6_merged.bin`).

| # | App Folder | Orientation | Highlights & Controls | Merged Flash Binary (`0x0`) |
| --- | --- | --- | --- | --- |
| [#1](https://github.com/schdef/esp32-c6-touch-fun/issues/1) | [`nuv1_companion`](nuv1_companion/) | Portrait `172×320` | Glowing procedural buddy, blink/saccades, pet/poke/shake/flip, **ESP-NOW** peer greeting & 2-screen Pong, solo Pong (`Hold BOOT`), optional piezo on `GPIO 7` | `nuv1_companion/bin/nuv1_companion_esp32c6_merged.bin` |
| [#2](https://github.com/schdef/esp32-c6-touch-fun/issues/2) | [`cars_eyes`](cars_eyes/) | Landscape `320×172` | *See full section above* — Pixar *Cars*-style windshield eyes, host-tested logic, 10 rendered screenshots, `./cars_eyes/flash.sh` | `cars_eyes/bin/cars_eyes_esp32c6_merged.bin` |
| [#3](https://github.com/schdef/esp32-c6-touch-fun/issues/3) | [`minecraft_block`](minecraft_block/) | Landscape `320×172` | 3 swipeable modes: **Mob Face** (Creeper TNT explosion, Enderman, Axolotl), **Pixel Furnace** + Redstone timer, **Mini-Miner** game with NVS high score | `minecraft_block/bin/minecraft_block_esp32c6_merged.bin` |
| [#4](https://github.com/schdef/esp32-c6-touch-fun/issues/4) | [`dragon_eyes`](dragon_eyes/) | Landscape `320×172` | Reptilian eyes with dynamic vertical slit pupils, IMU swoop focus, ember snort on tap, purr on hold, rage-glow on shake, 4 elements (`BOOT`/swipe) | `dragon_eyes/bin/dragon_eyes_esp32c6_merged.bin` |
| [#5](https://github.com/schdef/esp32-c6-touch-fun/issues/5) | [`mech_visor`](mech_visor/) | Landscape `320×172` | Cybernetic HUD visor, IMU scanning, tap targeting reticle (`LOCK X,Y`), flip upside down for glitch `SYSTEM REBOOT`, shake overdrive, 4 modes | `mech_visor/bin/mech_visor_esp32c6_merged.bin` |
| [#6](https://github.com/schdef/esp32-c6-touch-fun/issues/6) | [`mimic_chest`](mimic_chest/) | Landscape `320×172` | Mismatched yellow monster eyes behind chattering teeth, sneaky tilt peek, shake panic, tap lower center to toss & chomp a spinning gold coin, 3 themes | `mimic_chest/bin/mimic_chest_esp32c6_merged.bin` |
| [#7](https://github.com/schdef/esp32-c6-touch-fun/issues/7) | [`starfighter_pilot`](starfighter_pilot/) | Landscape `320×172` | Alien pilot in front canopy with 3D radial starfield, IMU bank lean, hyper-speed warp streaks, shake barrel-roll dizzy face, tap to fire twin lasers | `starfighter_pilot/bin/starfighter_pilot_esp32c6_merged.bin` |
| [#8](https://github.com/schdef/esp32-c6-touch-fun/issues/8) | [`ghost_trap`](ghost_trap/) | Portrait `172×320` | 2D gravity-vector physics neon slime ghost sliding & squashing against walls, slime drip trails, shake pinball bounce, tap lightning zap, 3 palettes | `ghost_trap/bin/ghost_trap_esp32c6_merged.bin` |
| [#9](https://github.com/schdef/esp32-c6-touch-fun/issues/9) | [`slime_capsule`](slime_capsule/) | Portrait `172×320` | Real-time spring-wave sloshing lab slime, floating blinking eyes, fizzy bubbles, poke/drag waves, flip upside down to morph 5 neon colors | `slime_capsule/bin/slime_capsule_esp32c6_merged.bin` |
| [#10](https://github.com/schdef/esp32-c6-touch-fun/issues/10) | [`trex_eyes`](trex_eyes/) | Landscape `320×172` | Amber predator eyes under heavy brow ridges, IMU jaw-tilt tracking, stomp/shock roaring glare, pet brow for happy squint + hearts, 3 dino skins | `trex_eyes/bin/trex_eyes_esp32c6_merged.bin` |

#### Concept Mockups

| `#1` [`nuv1_companion`](nuv1_companion/) | `#3` [`minecraft_block`](minecraft_block/) | `#4` [`dragon_eyes`](dragon_eyes/) | `#5` [`mech_visor`](mech_visor/) | `#6` [`mimic_chest`](mimic_chest/) |
| :---: | :---: | :---: | :---: | :---: |
| <img src="nuv1_companion/mockup.jpg" alt="Nuv1 Companion Mockup" width="160" /> | <img src="minecraft_block/mockup.jpg" alt="Minecraft Block Mockup" width="160" /> | <img src="dragon_eyes/mockup.jpg" alt="Dragon Eyes Mockup" width="160" /> | <img src="mech_visor/mockup.jpg" alt="Mech Visor Mockup" width="160" /> | <img src="mimic_chest/mockup.jpg" alt="Mimic Chest Mockup" width="160" /> |
| **Portrait** · Pet, shake, ESP-NOW Pong | **Landscape** · Mobs, furnace, miner | **Landscape** · Slit pupils, fire rage | **Landscape** · Lock-on, flip reboot | **Landscape** · Sneaky peek, coin chomp |

| `#7` [`starfighter_pilot`](starfighter_pilot/) | `#8` [`ghost_trap`](ghost_trap/) | `#9` [`slime_capsule`](slime_capsule/) | `#10` [`trex_eyes`](trex_eyes/) |
| :---: | :---: | :---: | :---: |
| <img src="starfighter_pilot/mockup.jpg" alt="Starfighter Pilot Mockup" width="160" /> | <img src="ghost_trap/mockup.jpg" alt="Ghost Trap Mockup" width="160" /> | <img src="slime_capsule/mockup.jpg" alt="Slime Capsule Mockup" width="160" /> | <img src="trex_eyes/mockup.jpg" alt="T-Rex Eyes Mockup" width="160" /> |
| **Landscape** · Bank lean, warp, lasers | **Portrait** · Gravity ghost, zap | **Portrait** · Slosh wave, color flip | **Landscape** · Stomp roar, pet calm |

#### Flash any interactive app (prebuilt binary)

Replace `<app>` with any folder name from the table above (e.g. `dragon_eyes`, `minecraft_block`, `ghost_trap`):

```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem101 --baud 921600 \
  write-flash 0x0 <app>/bin/<app>_esp32c6_merged.bin
```

*(Standalone application binaries are also saved at `<app>/bin/<app>.ino.bin` for flashing at offset `0x10000`, with checksums in `<app>/bin/SHA256SUMS.txt`.)*

#### Build & flash any interactive app from source (`arduino-cli`)

Requires `esp32:esp32` board core and `GFX Library for Arduino` (no extra third-party libraries needed):

```bash
arduino-cli compile \
  --fqbn "esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB" \
  <app>

arduino-cli upload \
  --fqbn "esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB" \
  -p /dev/cu.usbmodem101 \
  <app>
```

---

### [`sbahn_gernlinden`](sbahn_gernlinden/)

A live Munich **S3** departure monitor for **Gernlinden ↔ Donnersbergerbrücke** (landscape **320×172**, German on-device UI) paired with a **7-part single-color plug-together DB hanging sign ("Zugzielanzeiger")** 3D-printable enclosure for the Bambu Lab P1S — **zero supports and zero multi-color prints required**.

| Live UI Mockup (`320×172`) | 3D Enclosure (7-Part Single-Color Plug-Together) |
| :---: | :---: |
| <img src="sbahn_gernlinden/mockups/ui_mockup.png" alt="S3 Gernlinden UI Mockup" width="320" /> | <img src="sbahn_gernlinden/mockups/enclosure_3d_preview.png" alt="DB Zugzielanzeiger 3D Enclosure Preview" width="360" /> |

- **Live MVG v3 API (no API key):**
  - Default view: Next **4 S3 departures** from **Gernlinden → München** (`de:09179:6130`).
  - **Left on-screen button (`< Donnersb.` ↔ `< Gernlinden`):** Switches to the next **4 S3 departures** from **Donnersbergerbrücke → Gernlinden** (`de:09162:8`, using adaptive `offsetInMinutes` pagination to overcome MVG's ~20-item trunk-line cap and filtering out `Pasing`/`Olching` short turns).
  - Tap right side to force immediate refresh (auto-refreshes every **30 s**; non-blocking Wi-Fi auto-reconnect if dropped).
- **Verified logic & orientation:** Core filtering, delay calculation, deduplication, UTF-8/CP437 umlauts, glyph-safe truncation, and landscape touch mapping (`LCD_ROTATION = 1`, USB-C exiting right) live in `sbahn_logic.h` and are covered by `sbahn_gernlinden/tests/run_tests.sh` (**85/85 C++ unit tests + live MVG API integration test**).
- **Delay & cancellation highlighting:** On time (green countdown), `+1..+4'` (amber tint + badge), `>= +5'` (red tint + badge), cancelled (crimson tint + strikethrough planned time + `FÄLLT AUS`).
- **Built-in Wi-Fi setup portal:** On first boot (or when holding **`BOOT` / GPIO 9 for ≥ 4 s** with live countdown hint), launches `S3-Gernlinden-Setup` at `http://192.168.4.1` and saves credentials persistently in NVS.
- **3D-Printable Enclosure ([`sbahn_gernlinden/cad/`](sbahn_gernlinden/cad/)):**
  - Every part prints separately in one solid filament color flat on the build plate with **no AMS and no mid-print color swaps**.
  - **Anthracite Grey:** `01_base_plate.stl` · **Signal Silver:** `02_cantilever_mast.stl` · **DB Navy Blue:** `03_sign_housing.stl`, `04_sign_backplate.stl` · **S-Bahn Green:** `05_sbahn_emblem_green.stl` (with `1.45 mm` recessed front pockets) · **Signal White:** `06_sbahn_ring_white.stl`, `07_sbahn_letter_s_white.stl` (press-fit plugs with `0.18 mm` clearance).
  - Editable CAD source (`db_zugzielanzeiger.FCStd`), neutral STEP (`db_zugzielanzeiger_assembly.step`), and color-coded viewer model (`db_zugzielanzeiger_colored.glb`) are included.

#### Flash prebuilt binary

Once the Waveshare board is plugged in via USB-C, run the helper script (auto-detects `/dev/cu.usbmodem*`, verifies `bin/SHA256SUMS.txt`, and flashes `0x0`):

```bash
./sbahn_gernlinden/flash.sh
```

Or flash directly with `esptool`:

```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem101 --baud 921600 \
  write-flash 0x0 sbahn_gernlinden/bin/sbahn_gernlinden_esp32c6_merged.bin
```

*(The standalone application binary is also included at `sbahn_gernlinden/bin/sbahn_gernlinden.ino.bin` for flashing at offset `0x10000`.)*

#### Run host tests & live API check

```bash
./sbahn_gernlinden/tests/run_tests.sh
```

#### Build & flash from source (`arduino-cli`)

Requires `GFX Library for Arduino` and `ArduinoJson` (`arduino-cli lib install "GFX Library for Arduino" "ArduinoJson"`):

```bash
arduino-cli compile \
  --fqbn "esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB" \
  sbahn_gernlinden

arduino-cli upload \
  --fqbn "esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB" \
  -p /dev/cu.usbmodem101 \
  sbahn_gernlinden
```

See [`sbahn_gernlinden/DESIGN.md`](sbahn_gernlinden/DESIGN.md) for API filters, print settings, and assembly order.

#### Enclosure Design Proposals

<img src="sbahn_gernlinden/mockups/station_proposals.png" alt="5 Enclosure Design Proposals" width="680" />

1. **DB Hanging Sign Mast (*Zugzielanzeiger*) — Selected 3D-print:** 7-part single-color plug-together STL/STEP/FCStd kit in [`sbahn_gernlinden/cad/`](sbahn_gernlinden/cad/).
2. **Gernlinden Shelter Diorama (*Wartehäuschen*):** Scale glass-and-steel waiting shelter with overhead hanging display.
3. **Red S-Bahn BR 423 Cab (*S3-Zugspitze*) — LEGO® Guide Available:** Miniature traffic-red train nose on rails — see [`sbahn_gernlinden/design3_lego/`](sbahn_gernlinden/design3_lego/) for the **89-piece** interactive LEGO® building guide ([`lego_br423_instructions.html`](sbahn_gernlinden/design3_lego/lego_br423_instructions.html)) and [`bricklink_wanted_list.xml`](sbahn_gernlinden/design3_lego/bricklink_wanted_list.xml).
4. **Platform Info Pillar (*Bahnsteig-Stele* / DSA):** Upright station pillar with a mechanical side plunger for the `BOOT` button.
5. **Hallway Magnetic Key-Hook Frame:** Slim departure sign with embedded `6 × 2 mm` magnet pockets and key hooks underneath.

Full concept specs and Bambu Lab P1S print settings live in [`sbahn_gernlinden/DESIGN.md`](sbahn_gernlinden/DESIGN.md).

---

### [`christmas_fun_box`](christmas_fun_box/)

An all-in-one festive swipe launcher packing **8 interactive Christmas apps & mini-games** into a 4×2 grid (German on-device UI) — including **VW Käfer Rallye**!

**Navigation:**
- Tap any tile on the **Home Launcher** to open an app.
- Swipe left/right on non-game screens (`Snow Globe`, `Yule Fireplace`, `Desk Buddy`, `Party Beamer`) to cycle apps.
- Tap the top-left **`<`** button **or** press the onboard **`BOOT` button (GPIO 9)** anytime to jump back Home (pressing `BOOT` on Home opens Snow Globe).

#### Screenshots & Games

| Home Launcher | 1. Snow Globe | 2. Naughty or Nice | 3. Yule Fireplace | 4. Desk Buddy |
| :---: | :---: | :---: | :---: | :---: |
| <img src="christmas_fun_box/screenshots/00_launcher.png" alt="Home Launcher" width="165" /> | <img src="christmas_fun_box/screenshots/01_snow_globe.png" alt="Snow Globe" width="165" /> | <img src="christmas_fun_box/screenshots/02_naughty_nice.png" alt="Naughty or Nice Scanner" width="165" /> | <img src="christmas_fun_box/screenshots/03_fireplace.png" alt="Yule Fireplace" width="165" /> | <img src="christmas_fun_box/screenshots/04_desk_buddy.png" alt="Desk Buddy" width="165" /> |
| 8 tiles in a 4×2 grid with live `Touch`/`IMU` status in the footer. | Shake for physics-driven snow swirls and grumpy reactions; tilt for gravity drift. Toggle **Santa ↔ Snowman** and tree **Lights ON/OFF**. | Hold a thumb on the scanner pad for a North Pole verdict. **Secret prank mode:** tilt slightly to one side while scanning for guaranteed *NAUGHTY* or *NICE*! | Real-time 38×36 cellular fire simulation with hanging stockings and rising embers. Tap to stoke, shake for sparks, and cycle **Cozy / Magic / Frost** flames. | Switch between **Santa**, **Elf**, and **Rudolph** (blinking red nose). Eyes track IMU tilt; poke to tickle/annoy, shake to startle, or flip upside down! |

| 5. Sleigh Catcher | 6. Flappy Santa | 7. VW Käfer Rallye | 8. Party Beamer |
| :---: | :---: | :---: | :---: |
| <img src="christmas_fun_box/screenshots/05_sleigh_catcher.png" alt="Sleigh Catcher" width="190" /> | <img src="christmas_fun_box/screenshots/06_flappy_santa.png" alt="Flappy Santa" width="190" /> | <img src="christmas_fun_box/screenshots/07_kaefer_rallye.png" alt="VW Käfer Rallye" width="190" /> | <img src="christmas_fun_box/screenshots/08_party_beamer.png" alt="Party Beamer" width="190" /> |
| Tilt the board (or drag with touch) to steer Santa's sleigh. Catch red (`+10`) and golden (`+25`) presents while dodging coal and fruitcakes. 3 lives + high score. | Tap anywhere below the header bar to fire Santa's jetpack and weave between snowy brick chimneys. Speed ramps up with your score. | **NEW:** Drive a red **Volkswagen Käfer (Beetle)** with a twinkling **Christmas tree tied on the roof** across 3 snowy lanes! Dodge snowmen, ice patches, fallen logs, and traffic cones, and collect bonus stars (`+50m`). | Launches an on-demand open Wi-Fi hotspot (`XmasFunBox`, `http://192.168.4.1`, auto-closes when leaving the app) with a captive web form so guests can beam funny messages & themes to the screen — plus built-in offline roasts. |

#### Flash prebuilt binary

Using the single merged image (`0x0`, ready to flash directly):

```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem101 --baud 921600 \
  write-flash 0x0 christmas_fun_box/bin/christmas_fun_box_esp32c6_merged.bin
```

*(The standalone application binary is also included at `christmas_fun_box/bin/christmas_fun_box.ino.bin` for flashing at offset `0x10000`.)*

#### Build & flash from source (`arduino-cli`)

```bash
arduino-cli compile \
  --fqbn "esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB" \
  christmas_fun_box

arduino-cli upload \
  --fqbn "esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB" \
  -p /dev/cu.usbmodem101 \
  christmas_fun_box
```

---

### [`weihnachtsbaum_auto`](weihnachtsbaum_auto/)

An interactive festive scene (portrait **172×320**, German on-device UI) featuring an animated Christmas tree, accumulating snow on its branches, shake-to-snowfall physics, and a red retro VW Käfer driving along the snowy road in front.

- **Accumulating snow & shake physics (QMI8658 @ `0x6B`, `8192 LSB/g`):** Snow softly settles and builds up on the tree branches. Shake the board to trigger a blizzard — the tree wobbles and the piled-up snow falls off in clumps.
- **Passing red VW Käfer:** Drives across the foreground road with glowing headlight cone, spinning wheels, and exhaust puffs.
- **Touch interaction (AXS5106L @ `0x63`):** Tap anywhere to call the car immediately or make it honk (`"TUUUT!"`) with colorful sparks.

#### Flash prebuilt binary

Using the single merged image (`0x0`, ready to flash directly):

```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem101 --baud 921600 \
  write-flash 0x0 weihnachtsbaum_auto/bin/weihnachtsbaum_auto_esp32c6_merged.bin
```

*(The standalone application binary is also included at `weihnachtsbaum_auto/bin/weihnachtsbaum_auto.ino.bin` for flashing at offset `0x10000`, with checksums in `weihnachtsbaum_auto/bin/SHA256SUMS.txt`.)*

#### Build & flash from source (`arduino-cli`)

```bash
arduino-cli compile \
  --fqbn "esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB" \
  weihnachtsbaum_auto

arduino-cli upload \
  --fqbn "esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=8M,PartitionScheme=default_8MB" \
  -p /dev/cu.usbmodem101 \
  weihnachtsbaum_auto
```

---

### [`hello_christmas`](hello_christmas/)

A festive hardware verification demo (German on-device UI) that exercises the display, capacitive touch screen, and IMU all at once:

<img src="hello_christmas/screenshot.png" alt="Hello Christmas Screenshot" width="240" />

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

---

## Factory Firmware Recovery ([`factory_firmware/`](factory_firmware/))

Both official Waveshare factory recovery images (`2026-11-19` updated demo and `2025-05-08` original out-of-box demo) are archived locally with verified SHA-256 checksums so you can always restore the board:

```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem101 --baud 921600 erase-flash
esptool --chip esp32c6 --port /dev/cu.usbmodem101 --baud 921600 \
  write-flash 0x0 factory_firmware/ESP32-C6-Touch-LCD-1.47_FactoryOnly_20261119.bin
```

See [`factory_firmware/README.md`](factory_firmware/README.md) for checksum verification, the earlier `2025-05-08` image, and manual `BOOT` + `RESET` recovery mode instructions.

## License

Licensed under the [Apache License 2.0](LICENSE).
