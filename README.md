# esp32-c6-touch-fun

Lustige Apps, festliche Demos und Hardware-Experimente für das **Waveshare ESP32-C6-Touch-LCD-1.47** (172×320 IPS-Touch-Display mit 6-Achsen-IMU) – komplett auf Deutsch.

## Hardware & verifizierte Pinbelegung

Das Board nutzt den **ESP32-C6FH8** (8 MB Flash, Wi-Fi 6, BT 5 LE) mit einem **JD9853**-Displaytreiber, einem kapazitiven **AXS5106L**-Touch-Controller und einer **QMI8658**-6-Achsen-IMU.

| Peripherie | Signal | GPIO | Hinweis |
| --- | --- | --- | --- |
| **Display (JD9853, SPI)** | `LCD_SCK` | `1` | Geteilter SPI-Bus mit SD-Karte |
| | `LCD_MOSI` | `2` | Geteilter SPI-Bus mit SD-Karte |
| | `LCD_CS` | `14` | |
| | `LCD_DC` | `15` | |
| | `LCD_RST` | `22` | |
| | `LCD_BL` | `23` | PWM-Hintergrundbeleuchtung |
| **TF-Karte (SPI)** | `SD_MISO` | `3` | |
| | `SD_CS` | `4` | `HIGH` halten, wenn ungenutzt |
| **Touch (AXS5106L, I²C)** | `TP_SDA` | `18` | Adresse `0x63` |
| | `TP_SCL` | `19` | 400 kHz |
| | `TP_RST` | `20` | |
| | `TP_INT` | `21` | |
| **IMU (QMI8658, I²C)** | `SDA / SCL` | `18 / 19` | Adresse `0x6B`, `8192 LSB/g` bei ±8 g |
| **Taste** | `BOOT` | `9` | Aktiv `LOW`, Schnellrückkehr ins Menü |

> **Hardware-Besonderheiten (im Code bereits gelöst):**
> - Der **AXS5106L** lehnt Repeated-Start-I²C-Lesezugriffe mit NACK ab. Register-Schreibzugriffe müssen mit `STOP` (`endTransmission(true)`) beendet werden, bevor `requestFrom()` erfolgt.
> - Auf diesem Panel ist die rohe Touch-X-Achse gegenüber dem JD9853-Display gespiegelt und wird im Code umgedreht (`LCD_W - 1 - rx`).
> - Die **QMI8658** liefert im konfigurierten ±8 g-Modus `8192 LSB/g` (Ruhebetrag ~1,0 g).
> - Deutsche Umlaute (`ä, ö, ü, Ä, Ö, Ü, ß`) werden per `utf8ToCp437()` automatisch auf die CP437-Zeichen von `glcdfont.h` abgebildet.

---

## Apps

### [`christmas_fun_box`](christmas_fun_box/) – WeihnachtsBox

Ein Alles-in-Einem-Launcher mit **8 interaktiven Weihnachts-Apps & Minispielen** im übersichtlichen 4×2-Raster – inklusive dem neuen **VW Käfer Rallye**!

**Steuerung:**
- Kachel im **Hauptmenü** antippen, um eine App zu starten.
- Links/rechts wischen (auf Nicht-Spiel-Seiten: `Schneekugel`, `Kaminfeuer`, `Tischfreund`, `Party Beamer`), um Apps durchzublättern.
- Links oben auf **`<`** tippen **oder** die **`BOOT`-Taste (GPIO 9)** drücken, um jederzeit ins Menü zurückzukehren (`BOOT` im Menü öffnet die Schneekugel).

#### Screenshots & Spiele

| Hauptmenü | 1. Schneekugel | 2. Artig / Böse | 3. Kaminfeuer | 4. Tischfreund |
| :---: | :---: | :---: | :---: | :---: |
| <img src="christmas_fun_box/screenshots/00_launcher.png" alt="Hauptmenü" width="165" /> | <img src="christmas_fun_box/screenshots/01_snow_globe.png" alt="Schneekugel" width="165" /> | <img src="christmas_fun_box/screenshots/02_naughty_nice.png" alt="Artig oder Böse Scanner" width="165" /> | <img src="christmas_fun_box/screenshots/03_fireplace.png" alt="Kaminfeuer" width="165" /> | <img src="christmas_fun_box/screenshots/04_desk_buddy.png" alt="Tischfreund" width="165" /> |
| 8 Kacheln im 4×2-Raster. Unten live `Touch`/`IMU`-Status. | Schütteln wirbelt den Schnee auf & macht die Figur grummelig. **Nikolaus ↔ Schneemann** und **Licht AN/AUS**. | Daumen auflegen für das Nordpol-Urteil. **Geheimer Trick:** leicht zur Seite neigen für garantiert *BÖSE* oder *ARTIG*! | Echtes 38×36-Pixelfeuer mit Socken & Funken. Tippen schürt an, Schütteln wirft Funken. 3 Modi: **Gemütlich / Magisch / Eiszauber**. | **Nikolaus**, **Wichtel** & **Rudolph** (blinkende Nase). Augen folgen der Neigung; pieksen, schütteln oder auf den Kopf drehen! |

| 5. Schlitten-Fangen | 6. Flug-Nikolaus | 7. VW Käfer Rallye | 8. Party Beamer |
| :---: | :---: | :---: | :---: |
| <img src="christmas_fun_box/screenshots/05_sleigh_catcher.png" alt="Schlitten-Fangen" width="190" /> | <img src="christmas_fun_box/screenshots/06_flappy_santa.png" alt="Flug-Nikolaus" width="190" /> | <img src="christmas_fun_box/screenshots/07_kaefer_rallye.png" alt="VW Käfer Rallye" width="190" /> | <img src="christmas_fun_box/screenshots/08_party_beamer.png" alt="Party Beamer" width="190" /> |
| Board neigen (oder ziehen) und den Schlitten steuern: rote (`+10`) & goldene (`+25`) Geschenke fangen, Kohle & Früchtekuchen meiden! 3 Leben + Rekord. | Tippen zum Fliegen! Steuere den Jetpack-Nikolaus zwischen verschneiten Kaminen hindurch. Tempo steigt mit jedem Punkt. | **NEU:** Roter **Volkswagen Käfer** mit festgebundenem **Weihnachtsbaum auf dem Dach**! Weiche auf 3 Winterspuren Schneemännern, Eisflächen, Baumstämmen & Pylonen aus und sammle Bonus-Sterne (`+50m`). | Öffnet bei Bedarf das offene WLAN **`XmasFunBox`** (`http://192.168.4.1`, schaltet sich beim Verlassen wieder ab) mit deutschem Web-Formular für Party-Sprüche vom Handy – plus Offline-Sprüche! |

#### Fertige Binary flashen

Mit der kombinierten Komplett-Binary (`0x0`, direkt flashbar):

```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem101 --baud 921600 \
  write-flash 0x0 christmas_fun_box/bin/christmas_fun_box_esp32c6_merged.bin
```

*(Die reine App-Binary liegt zusätzlich unter `christmas_fun_box/bin/christmas_fun_box.ino.bin` für Offset `0x10000`.)*

#### Aus dem Quellcode kompilieren & flashen (`arduino-cli`)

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

### [`hello_christmas`](hello_christmas/) – Frohes Fest Demo

Eine kompakte Hardware-Test-Demo auf Deutsch, die Display, Touch und IMU gleichzeitig testet:

<img src="hello_christmas/screenshot.png" alt="Frohes Fest Screenshot" width="240" />

- **Display (JD9853, 172×320 Double-Buffer):** Animierter Weihnachtsbaum mit pulsierendem Stern, funkelnden Kugeln, Schneehügel und Schneefall.
- **IMU (QMI8658 @ `0x6B`):** Neigen lenkt den Schnee; Schütteln löst den **SCHNEESTURM** aus.
- **Touch (AXS5106L @ `0x63`):** Tippen erzeugt bunte Funkenexplosionen (mit korrigierter X-Achse).
- **Live-Diagnose:** Statusleiste zeigt `Touch:OK`/`IMU:OK`, Tipp-Koordinaten und X-Beschleunigung (auch über USB-Serial mit `115200` Baud).

#### Fertige Binary flashen

```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem101 --baud 921600 \
  write-flash 0x0 hello_christmas/bin/hello_christmas_esp32c6_merged.bin
```

*(Einzelne App-Binary: `hello_christmas/bin/hello_christmas.ino.bin` ab Offset `0x10000`.)*

#### Aus dem Quellcode kompilieren & flashen (`arduino-cli`)

Voraussetzungen:
- [`arduino-cli`](https://arduino.github.io/arduino-cli/)
- `esp32:esp32`-Boardpaket (`https://espressif.github.io/arduino-esp32/package_esp32_index.json`)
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

## Lizenz

Lizenziert unter der [Apache License 2.0](LICENSE).
