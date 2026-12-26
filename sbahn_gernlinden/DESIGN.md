# Munich S3 Departure Monitor — Gernlinden ↔ Donnersbergerbrücke

> **Status:** Implemented, unit- & live-API-tested, and compiled — verified firmware binaries in `bin/` (`SHA256SUMS.txt`), one-command `flash.sh`, host C++ test suite in `tests/`, and 7-part single-color plug-together CAD in `cad/` for Bambu Lab P1S.

A live departure board for the **Waveshare ESP32-C6-Touch-LCD-1.47** (configured in landscape **320 × 172** mode, matching authentic German DB/MVV platform indicators).

---

## 1. Verified Live Transit Data (MVG API)

Tested live on **2026-12-25** — no API key required, returns JSON over HTTPS:

### Default View: Gernlinden → München
```text
GET https://www.mvg.de/api/bgw-pt/v3/departures?globalId=de:09179:6130&transportTypes=SBAHN&limit=20
```
- **Station ID:** `de:09179:6130` (`Gernlinden`, S3 west branch, Zone 2)
- **Filter logic:** Keep `label == "S3"` heading east toward Munich (`platform == 1`, or `destination` not in `{"Mammendorf", "Maisach"}` — e.g. `Holzkirchen`, `Deisenhofen`, `München Ost`, `Pasing`).
- **Display:** Next **4 departures**.

### Alternate View (Left Button): Donnersbergerbrücke → Gernlinden
```text
GET https://www.mvg.de/api/bgw-pt/v3/departures?globalId=de:09162:8&transportTypes=SBAHN&limit=60
```
- **Station ID:** `de:09162:8` (`München Donnersbergerbrücke`, Zone M)
- **Note (verified live 2026-12-26):** MVG caps trunk-line responses on `de:09162:8` at ~20–22 departures (~20–25 min window) regardless of `limit=60/80/120`. The firmware therefore performs **adaptive rolling pagination** using `offsetInMinutes` (2-min overlap, deduplicated by `tripCode` / `plannedDepartureTime`, up to 6 pages) so **all 4 upcoming S3 departures** to Gernlinden are reliably shown.
- **Filter logic:** Keep `label == "S3"` whose `destination` actually reaches Gernlinden (`{"Mammendorf", "Maisach", "Gernlinden", "Malching"}`) — excluding short-turn trains that end early at `Pasing` or `Olching`.
- **Display:** Next **4 departures**.

### Relevant JSON Fields
| Field | Example | Meaning |
| --- | --- | --- |
| `label` | `"S3"` | Line badge (Munich S3 purple `#7B1FA2`) |
| `destination` | `"Holzkirchen"` | Terminus shown on the train |
| `platform` | `1` | Track number (`Gl.1`) |
| `plannedDepartureTime` | epoch ms | Scheduled departure |
| `realtimeDepartureTime` | epoch ms | Live predicted departure |
| `delayInMinutes` | `null` / `3` / `11` | Delay in minutes (`null` → on time) |
| `cancelled` | `false` / `true` | Cancellation flag (`FÄLLT AUS`) |

---

## 2. UI Layout & Delay Highlighting (`320 × 172` Landscape)

![Munich S3 UI Mockup](mockups/ui_mockup.png)

- **Header bar (28 px, DB Navy `#0A1E5E`):**
  - Left button: `[< Donnersb.]` (or `[< Gernlinden]` when flipped)
  - Title: `Gernlinden -> München` / `Donnersb. -> Gernlinden`
  - Right: live local clock (`CET/CEST` via NTP) + compact Wi-Fi icon
- **4 Departure rows (32 px each, clean no-platform layout):**
  - Color-coded Munich **S3** purple badge (`#7B1FA2`)
  - Destination (extra width with `Gl.1` removed), scheduled time, delay pill, live countdown
- **Delay & Cancellation Highlighting:**
  - **On time (`delay <= 0`):** Dark neutral row, crisp green countdown (`in 12'`).
  - **Minor delay (`+1` to `+4 min`):** Subtle warm amber row tint + amber left bar + amber badge (`+3'`).
  - **Major delay (`>= +5 min`):** Red row tint + red left bar + bright red badge (`+11'`) + red countdown.
  - **Cancelled (`cancelled == true`):** Crimson row tint, strikethrough scheduled time, inverted red **`FÄLLT AUS`** badge.
- **Footer hint bar (12 px):** `Links: Richtung  |  Rechts: Neu  |  Stand HH:MM`
- **Controls:**
  - **Left on-screen button (touch):** Toggle direction (`Gernlinden → München` ↔ `Donnersbergerbrücke → Gernlinden`).
  - **Physical `BOOT` button (GPIO 9):** Hold ≥ 4 s to reset saved Wi-Fi credentials.
  - **Tap right side:** Force immediate refresh.
  - **Auto-refresh:** Every **30 seconds** (configurable) via Wi-Fi.

---

## 3. Hardware Envelope (for 3D Printing)

Waveshare **ESP32-C6-Touch-LCD-1.47** dimensions:
- **Overall PCB/stack:** `44.50 × 24.55 × 10.60 mm`
- **Active LCD opening:** `32.93 × 17.75 mm` (add `0.4 mm` clearance per side → `~33.7 × 18.6 mm` cutout)
- **USB-C port:** On short edge (route cable out bottom/back/mast)
- **Physical `BOOT` button (GPIO 9):** Accessible via a slot or printed plunger button
- **Tolerance recommendation:** `0.25 mm` internal pocket clearance for press/snap fit on a calibrated **Bambu Lab P1S**.

---

## 4. Five 3D-Printed Enclosure Proposals (Bambu Lab P1S)

![3D-Printed Station Enclosure Proposals](mockups/station_proposals.png)

### Proposal 1: Classic DB/MVV Hanging Platform Sign ("Zugzielanzeiger") on Cantilever Mast ⭐ *Recommended*
- **Look:** Iconic dark-blue rectangular hanging indicator suspended under a slender steel-grey cantilever mast with a small base plate and green `(S)` cube emblem on the side.
- **How it fits:** PCB slides into the hollow blue sign housing from the side; USB-C cable runs seamlessly *down inside the hollow mast* and out the back of the weighted base.
- **P1S printability:** Easy 3-part print (`base`, `mast`, `sign bezel`), **zero supports** needed, ~2 hours total. Print with AMS (DB Navy, Signal Grey, Matte White, S-Bahn Green) or single-color + manual pause-at-layer swap.

### Proposal 2: Miniature "Gernlinden" S-Bahn Waiting Shelter ("Wartehäuschen") Diorama
- **Look:** Scale-model German commuter shelter with curved/flat roof canopy, blue `"Gernlinden"` station nameplate, miniature wooden/steel bench, yellow tactile strip on the concrete platform base, and optional clear PETG/acrylic window inserts.
- **How it fits:** The ESP32 mounts hanging underneath the canopy roof just like a real overhead platform monitor.
- **P1S printability:** Multi-part modular kit (~3–4 hours), crisp multi-color station sign with AMS. Great desk centerpiece!

### Proposal 3: Stylized Munich S-Bahn BR 423 Train Cab Front ("S3-Zugspitze")
- **Look:** Miniature iconic red ET 423/BR 423 front face sitting on a short track-sleeper base with headlights and red/white paint bands.
- **How it fits:** The 1.47" screen forms the upper windshield/destination matrix display; USB-C exits cleanly through the back of the cab.
- **P1S printability:** Super fun toy/gift aesthetic (~2.5 hours, Signal Red, Black, Matte White, Light Grey). Optional 0.2 mm layer swap or AMS stripe for realism.
- **LEGO® alternative:** See [`design3_lego/`](design3_lego/) for an **89-piece** brick-built version complete with an interactive 8-step building guide ([`lego_br423_instructions.html`](design3_lego/lego_br423_instructions.html)) and ready-to-upload BrickLink XML ([`bricklink_wanted_list.xml`](design3_lego/bricklink_wanted_list.xml)).

### Proposal 4: Modern DB Platform Info Pillar ("Bahnsteig-Stele" / DSA)
- **Look:** Sleek upright DB-style brushed-grey & navy station pillar mounted on a mini gravel-ballast base.
- **How it fits:** Board sits flush at eye level with a **3D-printed mechanical side push-button plunger** aligned to press the ESP32's physical `BOOT` button (or a recessed bezel exposing the touch screen) — gives a super satisfying physical click when toggling direction!
- **P1S printability:** Fast, rock-solid upright design (~1.5–2 hours), very compact footprint for a nightstand or desk corner.

### Proposal 5: Hallway Magnetic "Abfahrts-Schild" & Key-Hook Frame
- **Look:** Ultra-slim blue DB departure-board wall frame with **3–4 small key hooks** tucked beneath the screen so you glance at S3 delays while grabbing your keys.
- **How it fits:** Back plate includes pause-at-layer pockets for **6 × 2 mm neodymium magnets** (for metal front doors or fridge) plus a keyhole slot for drywall/wood mounting, and a downward slot for a flat right-angle USB-C cable.
- **P1S printability:** Fastest print (~1 hour), practical everyday utility.

### Recommended Bambu Lab P1S Settings
- **Material:** Matte PLA (DB Navy Blue `#0A1E5E`, Silver/Iron Grey `#94A3B8`, Anthracite Grey `#334155`, S-Bahn Green `#16803C`, Signal White `#F8FAFC`) — matte finishes hide layer lines nicely.
- **Nozzle / Layer height:** `0.4 mm` nozzle, `0.16 mm` Optimal profile (`0.12 mm` optional for the crisp small `06`/`07` white emblem inlays).
- **Infill / Walls:** `15%` Gyroid infill, `3` wall loops for rigid snap-fits.
- **Zero supports, zero multi-color printing:** Every part is oriented flat on the build plate (`Z = 0`) and printed in a single solid filament color — no AMS and no mid-print filament swaps required.

---

## 5. Selected Enclosure: Proposal 1 — 7-Part Single-Color Plug-Together Kit (`cad/`)

![DB Zugzielanzeiger 7-Part 3D Preview](mockups/enclosure_3d_preview.png)

All 7 parts are exported as individual print-oriented STLs in [`cad/`](cad/) (plus the editable FreeCAD source `db_zugzielanzeiger.FCStd`, neutral `db_zugzielanzeiger_assembly.step`, and color-coded 3D viewer model `db_zugzielanzeiger_colored.glb`). All 7 B-Rep solids are verified valid, closed, watertight, and overlap-free (0 pairwise intersections).

| STL File | Filament Color | Orientation & Print Notes | Size (mm) |
| --- | --- | --- | --- |
| `01_base_plate.stl` | Anthracite Grey (`#334155`) | Flat bottom-down, zero supports | `108.0 × 52.0 × 10.0` |
| `02_cantilever_mast.stl` | Signal Silver (`#94A3B8`) | Flat on side, zero supports | `98.0 × 94.0 × 16.0` |
| `03_sign_housing.stl` | DB Navy Blue (`#0A1E5E`) | Flat on face/back, zero supports | `54.0 × 40.4 × 16.0` |
| `04_sign_backplate.stl` | DB Navy Blue (`#0A1E5E`) | Flat bottom-down, vented rear | `49.2 × 29.6 × 2.2` |
| `05_sbahn_emblem_green.stl` | S-Bahn Green (`#16803C`) | Back-down with `1.45 mm` front pockets facing up | `20.0 × 24.5 × 9.0` |
| `06_sbahn_ring_white.stl` | Signal White (`#F8FAFC`) | Flat ring plug (`0.18 mm` radial clearance) | `15.6 × 15.6 × 2.2` |
| `07_sbahn_letter_s_white.stl` | Signal White (`#F8FAFC`) | Flat `S` plug (`0.18 mm` side clearance) | `5.8 × 7.4 × 2.2` |

### Assembly Order
1. Plug `02_cantilever_mast` into `01_base_plate`.
2. Slide the ESP32-C6 board (landscape, USB-C pointing right into the mast) into `03_sign_housing`, snap on `04_sign_backplate`, and hang the housing under the mast (routing the USB-C cable through the hollow mast out the rear of the base).
3. Hang `05_sbahn_emblem_green` on the left end of the mast.
4. Press-fit `06_sbahn_ring_white` and `07_sbahn_letter_s_white` into the `1.45 mm` recessed front pockets of `05_sbahn_emblem_green` (leaves `0.80 mm` proud relief; add a tiny drop of CA glue if desired for a permanent fit).
