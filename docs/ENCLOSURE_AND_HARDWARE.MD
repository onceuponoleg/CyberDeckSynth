# CyberDeckSynth — Enclosure, Mechanical Design & Hardware Guide

The **CyberDeckSynth** enclosure (**Rev V5.2 — Slim Acoustic, Pure Digital Mono**) is a parametric, 100% support-free 3D-printable chassis authored in OpenSCAD (`cad/cyber_deck_slim_acoustic-v5.2.scad`). It is engineered to fit in a single print on a **256 × 256 mm** build plate (such as a **Bambu Lab P1S**) while integrating a sealed acoustic speaker chamber, passive convection cooling, multi-color AMS panel legends, and tool-free USB-C access for flashing both ESP32-S3 boards.

![CyberDeckSynth Photo #2](docs/images/showcase_6.jpg)



## 1. Overall Dimensions & Mechanical Specifications

| Parameter | Specification |
| --- | --- |
| **Footprint (`W × D`)** | `248.0 × 228.0 mm` (fits 256 × 256 mm bed with margin) |
| **Chassis Height (`H`)** | `32.0 mm` main body + `7.5 mm` raised speaker podium (`39.5 mm` total) |
| **Shell Thickness** | Top face: `3.0 mm` · Side walls: `3.2 mm` · Bottom lid: `2.5 mm` |
| **Edge Profile** | `5.0 mm` corner radius · `6.0 mm` lower 45° chamfer · `8.5 mm` recessed lid rabbet |
| **Acoustic Chamber** | Integrated flat sealed chamber (`~180 ml` combined with raised podium) |
| **Print Supports Required** | **Zero (0)** across all printable parts |
| **Legend Method** | `0.6 mm` recessed graphics (3 layers @ `0.20 mm`) + matching `labels_inlay` STL for flush AMS 2-color printing |

![CyberDeckSynth Photo #2](docs/images/openscad_1.jpg)

## 2. Front Panel Ergonomics & Coordinate Zones

The faceplate (`248 × 228 mm`) is organized into three clean functional tiers separated by `0.6 mm` engraved zone dividers:

### A. Upper Command & Acoustic Strip (`Y = 155–228 mm`)
* **Display Bay (`[54.0, 186.0]`):** `70.0 × 34.0 mm` viewing window sized for an SPI TFT module (`90 × 44 mm` PCB envelope), backed by four blind `M2.5` standoffs (`Ø6.0 mm` boss, `Ø2.6 mm` bore) and framed on top by a snap-in contrast **Screen Visor**.
* **Master Switches (`Y = 204.0 mm`, `X = 113.0 / 136.0`):** `PWR` (shielded by a U-shaped **Power Guard Frame** to prevent accidental shutoffs) and `DRV` (2-position `MTS-102` toggles).
* **Master Volume (`[124.5, 173.0]`):** Dedicated `WH148 B10K` rotary potentiometer (`M7` bore) feeding ESP #2 ADC1.
* **Speaker Podium (`[198.0, 190.0]`):** `Ø51.0 mm` driver cutout + `42.0 × 42.0 mm` M3 bolt square for a **diymore 2" mono speaker** (`27 mm` magnet depth, leaving `7.5 mm` clearance above the bottom lid).

### B. Center Control Matrix (`Y = 65–155 mm`)
Three equal rows (`Y = 141.5`, `111.5`, `81.5 mm` — `30 mm` vertical pitch) corresponding to **01 BRAIN**, **02 SOUND**, and **03 WARP FX**:
* **4 × 3 Encoders (`X = 22, 54, 86, 118 mm`, `32 mm` pitch):** Bare `EC11` rotary encoders (`Ø7.3 mm` M7 bores).
* **2 × 3 Toggles (`X = 154, 180 mm`, `26 mm` pitch):** Left column = 3-position `MTS-103` (3 legend dots), right column = 2-position `MTS-102` (2 legend dots), `Ø6.3 mm` M6 bores.
* **1 × 3 Vertical EQ Strip (`X = 216.0 mm`):** `HIGH` (top), `MID` (middle), and `LOW` (bottom) `WH148 B10K` isolator potentiometers (`Ø7.3 mm` M7 bores).

### C. Bottom Performance Strip (`Y = 6–65 mm`)
Three identical framed `62 × 55 mm` islands (`19 mm` inter-cluster gaps) housing **12 × 12 mm LED Momentary** pushbuttons (`Ø12.3 mm` M12 bores):
* **Green Cluster (`01 BRAIN`):** `SEED`, `MUT`, `ARP`, `TAP`
* **Blue Cluster (`02 SOUND`):** `SOLO`, `FILL`, `OCT-`, `OCT+`
* **Red Cluster (`03 WARP FX`):** `STUT`, `STOP`, `RISE`, `VOX`



## 3. Acoustic Chamber & Thermal Design

### Sealed ~180 ml Mono Speaker Enclosure
* Partition walls (`3.0 mm` thick at `X = 150 mm` and `Y = 154 mm`) acoustically isolate the upper-right speaker bay from the electronics cavity.
* The **Bottom Lid** includes a `1.8 mm` interlocking perimeter sealing lip (with `0.5 mm` clearance cutouts around the M3 corner columns) pressed tight by 4 surrounding lid screws.
* The **Raised Speaker Podium** (`+7.5 mm` height, `Ø70 mm` outer diameter, Braun-inspired concentric circular grille) provides extra magnet clearance and enclosure air volume while letting the 2" driver clamp cleanly against the top shell via 4 M3 heat-set inserts.
* A single `Ø4.5 mm` wire pass-through hole at `(X = 150, Y = 174, Z = 16 mm)` routes the two speaker leads from the `MAX98357A` amp; **seal this hole with hot glue or silicone** during assembly to preserve airtight bass response.

### Passive Convection Airflow
* **Bottom Intake:** Parallel `54 × 3.8 mm` intake slots in the bottom lid directly beneath the electronics bay (the speaker chamber floor remains completely solid). Four `0.8 mm` recessed pockets (`Ø12.4 mm`) hold **Ø12 mm silicone feet**, lifting the chassis for unobstructed air intake.
* **Rear & Side Exhaust:** Warm air vents through `14 × 3.4 mm` exhaust slots along the rear wall (`X = 20–96 mm`) and left wall (`Y = 76–144 mm`) adjacent to the dual ESP32-S3 modules.

![CyberDeckSynth Photo #2](docs/images/openscad_2.jpg)

## 4. Internal Electronics Bridge (`pcb_bridge`)

Instead of mounting boards directly to the floor (which complicates servicing), all core electronics snap onto a removable internal **PCB Bridge** (`136 × 94 × 1.8 mm`) suspended at `Z = 17.5 mm` on four M3 standoffs positioned clear of all panel-mounted controls (`[11, 65.5]`, `[135, 65.5]`, `[11, 126.5]`, `[135, 148.5]`):

| Cradle Slot | Dimensions | Assigned Module | Layout Purpose |
| --- | --- | --- | --- |
| **Slot 1** | `28.0 × 69.0 mm` | **ESP #1** (`ESP32-S3 N16R8`) | Pins face downward (upward during upside-down soldering); `16 × 49 mm` cooling window underneath |
| **Slot 2** | `28.0 × 69.0 mm` | **ESP #2** (`ESP32-S3 N16R8`) | `8 mm` spacing from ESP #1; identical cooling window |
| **Slot 3** | `22.0 × 40.0 mm` | **Input Mux / Expander** | Sized for `CD74HC4067` (used by V2.2 firmware) or `PCF8575` breakout boards |
| **Slot 4** | `20.0 × 20.0 mm` | **MAX98357A** Mono I2S Amp | Placed immediately beside the speaker chamber wire pass-through |
| **Slot 5** | `11.5 × 22.0 mm` | **1000 µF 10V Capacitor** | Power rail buffer (`Ø10.5 × 20 mm`) right next to the amplifier |

### Direct USB-C Flashing Corridor (No USB Hub)
* In Rev V5.2, the external rear `12.0 × 6.6 mm` panel-mount **USB-C 6-pin** port (centered at `X = 124.5, Z = 17.5 mm`) carries **5V/GND power only**.
* Both ESP32-S3 cradles feature open `Y+` end walls opening into a `70 × 15 mm` bridge notch (`Y > 141.5 mm`), giving unobstructed physical clearance for standard USB-C data cables to flash ESP #1 and ESP #2 directly whenever the bottom lid is removed.



## 5. OpenSCAD Render Modes & 3D Printing Guide

Set `PART_TO_RENDER` at the top of `cyber_deck_slim_acoustic-v5.2.scad` to inspect or export each part. All printable exports are automatically oriented flat on `Z = 0` for **zero-support** printing:

| `PART_TO_RENDER` | Purpose | Print Orientation & Notes |
| --- | --- | --- |
| `"assembly"` | Full 3D visual check | Shows complete shell, accents, mock knobs/buttons, and `256 × 256 mm` P1S bed outline |
| `"xray"` | Clearance audit | Semi-transparent shell displaying speaker depth, ESP32 cradles, and yellow USB-C flashing plug clearance |
| `"exploded"` | Assembly diagram | Vertically separates lid, bridge, shell, and accent parts |
| `"calib_plate"` | **Print first (~15 min)** | `94 × 48 mm` test coupon verifying EC11, toggle, 12 mm button, USB-C, M3 countersunk, `4.4 / 4.6 / 4.8 mm` insert bores, and `3.5 mm` text legibility |
| `"top_shell"` | Main unibody chassis | Flipped **face-down** on textured PEI sheet (`248 × 228 mm`) |
| `"labels_inlay"` | Multi-color AMS legends | Identical coordinate origin to `top_shell` — load both STLs together as a single multi-part object in Bambu Studio |
| `"bottom_lid"` | Flat bottom cover | Prints flat with sealing rib facing up |
| `"pcb_bridge"` | Internal electronics tray | Flipped with snap-cradles facing up |
| `"accents"` | Contrast trim parts | Packs `speaker_raised_pod` (upside down), `screen_visor`, and `power_guard_frame` on one plate (recommended in high-contrast orange/accent filament) |

### Recommended Slicer Settings (PLA+ / PETG / ASA)
* **Layer Height:** `0.20 mm` (matches the `0.60 mm` / 3-layer AMS label depth exactly).
* **Perimeters (Walls):** `3–4` walls (ensures strong brass heat-set insert bosses and an airtight speaker chamber).
* **Infill:** `20%` Gyroid or Cubic.
* **Supports:** **Disabled (OFF)** on every part.
* **Tolerance Check:** Always print `calib_plate` first; if your brass inserts or hardware feel tight/loose, adjust `insert_d`, `d_enc`, `d_tog`, or `d_btn` at the top of the `.scad` file before printing `top_shell`.

![CyberDeckSynth Photo #2](docs/images/openscad_3.jpg)

## 6. Mechanical Hardware & Fastener BOM

| Qty | Component | Where Used |
| --- | --- | --- |
| **17** | Brass heat-set inserts `M3 × 4 × 4.2 mm` | `9×` bottom lid columns · `4×` PCB bridge standoffs · `4×` speaker raised podium |
| **9** | `M3 × 8 mm` countersunk screws (DIN 7991) | Securing `bottom_lid` flush to the chassis |
| **4** | `M3 × 6 mm` pan-head screws | Mounting `pcb_bridge` to internal standoffs |
| **4** | `M3 × 10–12 mm` screws | Clamping the 2" speaker + `top_shell` upward into `speaker_raised_pod` |
| **4** | `M2.5 × 5 mm` screws | Mounting the SPI display PCB to the rear `top_shell` standoffs |
| **4** | Stick-on silicone feet (`Ø12 mm`) | Seated in the four `0.8 mm` bottom lid recesses |
| **1** | Panel-mount 6-pin USB-C socket | Rear `5V/GND` power input (`12.0 × 6.6 mm` cutout) |
| **1** | **diymore 2"** full-range mono speaker (4Ω / 3W) | Upper-right sealed chamber (`42 × 42 mm` mounting square) |



## 7. Assembly Order

1. **Heat-Set Inserts:** Press all 17 `M3` brass inserts cleanly into `top_shell` (9 lid columns + 4 bridge standoffs) and `speaker_raised_pod` (4 speaker mounts) using a soldering iron at `~210–230 °C`.
2. **Accents & Speaker:** Snap/glue `screen_visor` and `power_guard_frame` onto the top face. Seat the 2" speaker inside the chamber, align `speaker_raised_pod` on top, and clamp both together with 4× `M3` screws. Route the two speaker wires through the `Ø4.5 mm` partition hole and seal the hole with hot glue or silicone.
3. **Panel Hardware:** Install the SPI display (`4× M2.5`), all 12 `EC11` encoders, 8 toggles, 4 `WH148` potentiometers, 12 LED momentary buttons, and the rear USB-C power socket.
4. **Electronics Bridge:** Snap ESP #1, ESP #2, the input multiplexer, `MAX98357A`, and the `1000 µF` capacitor into `pcb_bridge` (verify both ESP32 USB-C ports face the open `Y+` notch), mount the bridge onto the 4 internal standoffs (`4× M3`), and complete point-to-point wiring with the pins conveniently facing upward.
5. **Flash & Test:** Before closing the lid, plug USB-C directly into ESP #1 and ESP #2 via the open flashing corridor, flash both firmwares, and verify green `E2` and `I2S` status badges on the HUD.
6. **Final Closure:** Seat `bottom_lid` cleanly over the speaker chamber lip, fasten all `9× M3` countersunk screws, and apply the four `Ø12 mm` silicone feet.
