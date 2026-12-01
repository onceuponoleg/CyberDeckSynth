# CyberDeckSynth — Complete Wiring Diagram & Pinout Reference (V5.2)

This document provides the complete, hardware-verified electrical schematic for **CyberDeckSynth V5.2 (Pure Digital Mono)** rendered in **Mermaid** (natively supported on GitHub), including all discrete components, power rails, ground topology, and exact GPIO assignments matching `include/pins_esp1.h` and `include/pins_esp2.h`.

---

## 1. Master Signal & Hardware Wiring Diagram

```mermaid
flowchart LR
    %% ===== STYLING =====
    classDef mcu fill:#102a43,stroke:#00e5ff,stroke-width:2px,color:#ffffff
    classDef ic fill:#1b263b,stroke:#ffb703,stroke-width:2px,color:#ffffff
    classDef audio fill:#2b193d,stroke:#ff4d94,stroke-width:2px,color:#ffffff
    classDef pwr fill:#3d1515,stroke:#ff5252,stroke-width:2px,color:#ffffff
    classDef ctrl1 fill:#0f2e1f,stroke:#2ecc71,stroke-width:1.5px,color:#ffffff
    classDef ctrl2 fill:#102542,stroke:#3498db,stroke-width:1.5px,color:#ffffff
    classDef ctrl3 fill:#3b1414,stroke:#e74c3c,stroke-width:1.5px,color:#ffffff
    classDef discrete fill:#2d2d2d,stroke:#cccccc,stroke-width:1.5px,stroke-dasharray: 4 2,color:#ffffff

    %% ===== POWER INPUT & DISCRETE POWER COMPONENTS =====
    subgraph PWR_BLK["POWER DISTRIBUTION (+5V / GND STAR BUS)"]
        direction TB
        USBC["Panel USB-C 6-Pin<br/>(5V Power Only, No D+/D-)"]:::pwr
        SW_PWR["Toggle PWR<br/>(MTS-102, breaks +5V only)"]:::pwr
        BUS_5V(("+5V Star Bus<br/>20-22 AWG")):::pwr
        CAP_1000["1000 uF 10V Cap<br/>(+ to 5V, - stripe to GND)<br/>Mounted near MAX98357A"]:::discrete
        BUS_GND(("Common GND Star<br/>20-22 AWG")):::discrete

        USBC -->|"+5V (VBUS)"| SW_PWR
        SW_PWR -->|"+5V Switched"| BUS_5V
        BUS_5V --- CAP_1000
        CAP_1000 --- BUS_GND
        USBC -->|"GND"| BUS_GND
    end

    %% ===== ESP #1: BRAIN & SOUND =====
    subgraph ESP1_BLK["ESP #1 — BRAIN & SOUND (ESP32-S3 N16R8)"]
        direction TB
        ESP1["ESP #1<br/>ESP32-S3 N16R8<br/>(Direct USB-C Flash: G19/G20 free)"]:::mcu
        R_SIG["Optional 10 kOhm<br/>Pull-up Resistor"]:::discrete
        R_BL["Optional 100-220 Ohm<br/>Backlight Resistor"]:::discrete

        subgraph ENC1_GRP["7x EC11 Encoders (Center pin -> GND, Push side unused)"]
            E_BPM["BPM: G1(A) / G2(B) [+1]"]:::ctrl1
            E_TENS["TENS: G3(A) / G4(B) [-1 INV]"]:::ctrl1
            E_DEJA["DEJA: G5(A) / G6(B) [+1]"]:::ctrl1
            E_DENS["DENS: G7(A) / G15(B) [+1]"]:::ctrl1
            E_BEAT["BEAT: G16(A) / G21(B) [+1]"]:::ctrl2
            E_CUT["CUT: G38(A) / G39(B) [+1]"]:::ctrl2
            E_GROWL["GROWL: G47(A) / G48(B) [-1 INV]"]:::ctrl2
        end

        TFT["ST7789 V2.2 320x240 IPS<br/>(SPI_MODE0, INVON, MADCTL=0x60)<br/>DND(GND) -> GND"]:::ic
        MUX["CD74HC4067 16-ch Mux<br/>VCC -> ESP1 3.3V<br/>EN shorted to GND"]:::ic

        subgraph MUX_CH["Multiplexer Inputs (All common legs -> GND)"]
            M_G1["C00: MUT (Green Btn)<br/>C02: TAP (Green Btn)<br/>C03: SEED (Green Btn)<br/>C07: ARP (Green Btn)"]:::ctrl1
            M_T1["C04/C05: GENRE (MTS-103 3-pos)<br/>C06: MOOD (MTS-102 2-pos, INV)"]:::ctrl1
            M_B2["C01: FILL (Blue Btn)<br/>C10: OCT- (Blue Btn)<br/>C11: SOLO (Blue Btn)<br/>C12: OCT+ (Blue Btn)"]:::ctrl2
            M_T2["C13/C14: ENG (MTS-103 3-pos)<br/>C15: DKILL (MTS-102 2-pos, INV)<br/>C09: DRV (MTS-102 2-pos, NORM)"]:::ctrl2
            M_NC["C08: UNUSED (Skipped in scan)"]:::discrete
        end

        E_BPM & E_TENS & E_DEJA & E_DENS & E_BEAT & E_CUT & E_GROWL --> ESP1

        ESP1 -->|"G10->CS · G11->SCL(SCLK)<br/>G12->SDA(MOSI) · G13->DC<br/>G14->RST · 3.3V->VDD"| TFT
        ESP1 -->|"ESP1 3.3V"| R_BL -->|"BL"| TFT

        ESP1 -->|"G45->S0 · G9->S1<br/>G46->S2 · G0->S3"| MUX
        MUX -->|"SIG -> G8 (INPUT_PULLUP)"| ESP1
        ESP1 -.->|"3.3V (opt.)"| R_SIG -.->|"SIG"| MUX

        M_G1 & M_T1 & M_B2 & M_T2 --> MUX
    end

    %% ===== ESP #2: WARP FX & MASTER =====
    subgraph ESP2_BLK["ESP #2 — WARP FX & MASTER (ESP32-S3 N16R8)"]
        direction TB
        ESP2["ESP #2<br/>ESP32-S3 N16R8<br/>(I2S Clock Master · G19/G20 free)"]:::mcu

        subgraph POTS_GRP["4x WH148 B10K Pots (All INV: 4095-raw)"]
            P_ALL["LOW -> G1 (ADC1)<br/>MID -> G2 (ADC1)<br/>HIGH -> G3 (ADC1)<br/>VOL -> G4 (ADC1)<br/>Right legs -> ESP2 3.3V<br/>Left legs -> ESP2 GND"]:::discrete
        end

        subgraph ENC2_GRP["5x EC11 Encoders (Center pin -> GND)"]
            E_TIMB["TIMB: G5(A) / G6(B) [-1 INV]"]:::ctrl2
            E_SHIM["SHIM: G7(A) / G8(B) [+1]"]:::ctrl3
            E_ECHO["ECHO: G9(A) / G10(B) [+1]"]:::ctrl3
            E_PUMP["PUMP: G11(A) / G12(B) [+1]"]:::ctrl3
            E_GHOST["GHOST: G13(A) / G14(B) [+1]"]:::ctrl3
        end

        subgraph FX_BTNS["4x Red LED Buttons & 2x Toggles (Active LOW to GND)"]
            B_RED["STUT -> G15<br/>RISE -> G16 (swapped)<br/>STOP -> G21 (swapped)<br/>VOX -> G38"]:::ctrl3
            T_FX["FXOFF -> G45 (MTS-102, INV)<br/>SPACE -> G47 / G48 (MTS-103 3-pos)"]:::ctrl3
        end

        P_ALL --> ESP2
        E_TIMB & E_SHIM & E_ECHO & E_PUMP & E_GHOST --> ESP2
        B_RED & T_FX --> ESP2
    end

    %% ===== AUDIO OUTPUT STAGE =====
    subgraph AUDIO_OUT["MONO DIGITAL OUTPUT STAGE"]
        direction TB
        AMP["MAX98357A I2S Mono Amp<br/>GAIN: Floating (9 dB default)<br/>SD: Floating (L/2 + R/2 Mono)"]:::audio
        SPK["diymore 2-inch Speaker<br/>4 Ohm / 3W (Sealed ~180 ml Chamber)<br/>Twisted Pair (DO NOT ground '-')"]:::audio

        AMP ==>|"Out + / Out -<br/>(Bridge-Tied Load)"| SPK
    end

    %% ===== INTER-BOARD BRIDGES =====
    ESP1 <==>|"UART1 460800 baud (CRC-8)<br/>E1 G17(TX) -> E2 G18(RX)<br/>E2 G17(TX) -> E1 G18(RX)"| ESP2
    ESP1 ==>|"I2S0 L/R Split Audio (44.1kHz 16-bit)<br/>E1 G40(DOUT) -> E2 G39(DIN)<br/>L = Drums+Bass | R = Synth+Chords+Drone"| ESP2
    ESP2 ==>|"I2S0 Master Clocks<br/>E2 G41(BCK) -> E1 G41 + AMP BCLK<br/>E2 G42(WS) -> E1 G42 + AMP LRC"| ESP1
    ESP2 ==>|"I2S0 Master Mono Out<br/>G40(DOUT)->DIN · G41->BCLK · G42->LRC"| AMP

    %% ===== POWER CONNECTIONS =====
    BUS_5V -->|"5V (VIN)"| ESP1
    BUS_5V -->|"5V (VIN)"| ESP2
    BUS_5V -->|"VIN (+5V)"| AMP
```

---

## 2. Power, Ground Star & Discrete LED/Panel Wiring

This sub-diagram isolates power distribution, ground topology, and discrete wiring rules (such as keeping the two ESP32 `3.3V` regulators strictly separate and floating the BTL speaker negative lead).

```mermaid
flowchart TB
    classDef p5v fill:#5c1a1a,stroke:#ff5252,stroke-width:2px,color:#ffffff
    classDef p3v1 fill:#133c55,stroke:#00e5ff,stroke-width:2px,color:#ffffff
    classDef p3v2 fill:#1b4332,stroke:#52b788,stroke-width:2px,color:#ffffff
    classDef gnd fill:#222222,stroke:#aaaaaa,stroke-width:2px,color:#ffffff
    classDef warn fill:#4a154b,stroke:#ff9f1c,stroke-width:2px,color:#ffffff

    USBC_P["External USB-C 6-Pin<br/>5V / 2-3A Power Supply"]:::p5v
    PWR_SW["PWR Toggle (MTS-102)<br/>Breaks +5V Line ONLY"]:::p5v
    STAR_5V(("+5V Power Star")):::p5v
    STAR_GND(("Common GND Star<br/>Short Heavy Jumper Between E1 & E2")):::gnd
    CAP["1000 uF / 10V Electrolytic<br/>(+ to +5V, - Stripe to GND)"]:::warn

    USBC_P -->|"+5V"| PWR_SW --> STAR_5V
    USBC_P -->|"GND"| STAR_GND
    STAR_5V --- CAP --- STAR_GND

    %% +5V Consumers
    E1_VIN["ESP #1: 5V (VIN) + GND"]:::p5v
    E2_VIN["ESP #2: 5V (VIN) + GND"]:::p5v
    AMP_VIN["MAX98357A: VIN + GND<br/>(GAIN & SD Unconnected)"]:::p5v
    LEDS["12x 12mm Button LEDs<br/>All LED '+' -> +5V Daisy-Chain<br/>All LED '-' -> Jumpered to Switch Leg -> GND"]:::p5v

    STAR_5V --> E1_VIN & E2_VIN & AMP_VIN & LEDS
    E1_VIN & E2_VIN & AMP_VIN & LEDS --> STAR_GND

    %% Isolated 3.3V Rail #1
    E1_3V3["ESP #1 Internal 3.3V LDO<br/>(ISOLATED from ESP #2 3.3V!)"]:::p3v1
    MUX_PWR["CD74HC4067<br/>VCC = 3.3V | EN + GND -> GND"]:::p3v1
    TFT_PWR["ST7789 V2.2 Display<br/>VDD = 3.3V | BL = 3.3V (opt. 100-220 Ohm)<br/>DND (silkscreen typo) -> GND"]:::p3v1

    E1_VIN --> E1_3V3
    E1_3V3 --> MUX_PWR & TFT_PWR
    MUX_PWR & TFT_PWR --> STAR_GND

    %% Isolated 3.3V Rail #2
    E2_3V3["ESP #2 Internal 3.3V LDO<br/>(ISOLATED from ESP #1 3.3V!)"]:::p3v2
    POT_PWR["4x WH148 10k Potentiometers<br/>Right Leg -> ESP #2 3.3V<br/>Left Leg -> ESP #2 GND (Short tail)"]:::p3v2

    E2_VIN --> E2_3V3 --> POT_PWR --> STAR_GND

    %% Passive Ground-Only Panel Hardware
    PASSIVE["Ground-Only Panel Controls (NO +3.3V / +5V!)<br/>• 12x EC11 Encoders (Center pin of 3-pin side)<br/>• 7x Signal Toggles (Center pin)<br/>• 12x Button Switch Common Legs"]:::gnd
    PASSIVE -->|"2x Ground Drops (Left -> E1 GND, Right -> E2 GND)"| STAR_GND

    %% BTL Speaker Warning
    SPK_OUT["2-inch 4 Ohm 3W Speaker<br/>Direct Twisted Pair from MAX98357A (+) & (-)<br/>NEVER Connect Speaker '-' to GND!"]:::warn
    AMP_VIN ==> SPK_OUT
```

---

## 3. Verified Pinout Tables

### A. ESP #1 (`ESP32-S3 N16R8` — Brain & Sound)

| GPIO | Target Module / Control | Notes / Polarity |
| --- | --- | --- |
| `1 / 2` | Encoder `BPM` (A / B) | Normal (`+1`) |
| `3 / 4` | Encoder `TENS` (A / B) | **Inverted (`-1`)** |
| `5 / 6` | Encoder `DEJA` (A / B) | Normal (`+1`) |
| `7 / 15` | Encoder `DENS` (A / B) | Normal (`+1`) |
| `16 / 21` | Encoder `BEAT` (A / B) | Normal (`+1`) |
| `38 / 39` | Encoder `CUT` (A / B) | Normal (`+1`) |
| `47 / 48` | Encoder `GROWL` (A / B) | **Inverted (`-1`)** |
| `8` | `CD74HC4067` `SIG` | `INPUT_PULLUP` (150 µs settle; optional 10 kΩ pull-up to 3.3V) |
| `45 / 9 / 46 / 0` | `CD74HC4067` `S0 / S1 / S2 / S3` | `OUTPUT` address bus (`EN` tied to `GND`) |
| `10` | `ST7789` `CS` | `OUTPUT` (`gpio_reset_pin` after `SPI.begin`) |
| `11` | `ST7789` `SCL` (`SCLK`) | **Swapped with `SDA`** (`SPI_MODE0`) |
| `12` | `ST7789` `SDA` (`MOSI`) | **Swapped with `SCL`** (`SPI_MODE0`) |
| `13` | `ST7789` `DC` | Requires `gpio_reset_pin(13)` after `SPI.begin()` |
| `14` | `ST7789` `RES` (`RST`) | `OUTPUT` (`gpio_reset_pin` after `SPI.begin`) |
| `17 / 18` | `UART1 TX / RX` | Cross-wired to ESP #2 (`17 ↔ 18`, 460800 baud) |
| `40` | `I2S0 DOUT` (Slave TX) | Connects to ESP #2 `GPIO 39` (`L=Drums+Bass`, `R=Synth`) |
| `41 / 42` | `I2S0 BCK / WS` (Slave IN) | Clocked from ESP #2 `GPIO 41 / 42` |

### B. `CD74HC4067` Multiplexer Channels (on ESP #1)

| Channel | Control | Type & Polarity |
| --- | --- | --- |
| `C00` | `MUT` (Green Button) | Momentary, active LOW |
| `C01` | `FILL` (Blue Button) | Momentary, active LOW |
| `C02` | `TAP` (Green Button) | Momentary, active LOW |
| `C03` | `SEED` (Green Button) | Momentary, active LOW |
| `C04 / C05` | `GENRE` Toggle | 3-pos `MTS-103` (`P1=C04`, Center, `P3=C05`) |
| `C06` | `MOOD` Toggle | 2-pos `MTS-102`, **Inverted** (`TOG_MOOD_INV = true`) |
| `C07` | `ARP` (Green Button) | Momentary, active LOW |
| `C08` | *(Unconnected)* | Ignored in scan (`MUX_UNUSED_CH = 8`) |
| `C09` | `DRV` Toggle | 2-pos `MTS-102`, Normal (`TOG_DRV_INV = false`) |
| `C10` | `OCT-` (Blue Button) | Momentary, active LOW |
| `C11` | `SOLO` (Blue Button) | Momentary, active LOW |
| `C12` | `OCT+` (Blue Button) | Momentary, active LOW |
| `C13 / C14` | `ENG` Toggle | 3-pos `MTS-103` (`P1=C13`, Center, `P3=C14`) |
| `C15` | `DKILL` Toggle | 2-pos `MTS-102`, **Inverted** (`TOG_DKILL_INV = true`) |

### C. ESP #2 (`ESP32-S3 N16R8` — Warp FX & Master)

| GPIO | Target Module / Control | Notes / Polarity |
| --- | --- | --- |
| `1 / 2 / 3 / 4` | Pots `LOW / MID / HIGH / VOL` | `ADC1` 12-bit, **all 4 inverted** (`4095 - raw`) |
| `5 / 6` | Encoder `TIMB` (A / B) | **Inverted (`-1`)** |
| `7 / 8` | Encoder `SHIM` (A / B) | Normal (`+1`) |
| `9 / 10` | Encoder `ECHO` (A / B) | Normal (`+1`) |
| `11 / 12` | Encoder `PUMP` (A / B) | Normal (`+1`) |
| `13 / 14` | Encoder `GHOST` (A / B) | Normal (`+1`) |
| `15` | Button `STUT` (Red) | `INPUT_PULLUP`, active LOW |
| `16` | Button `RISE` (Red) | `INPUT_PULLUP`, active LOW *(swapped with `STOP`)* |
| `21` | Button `STOP` (Red) | `INPUT_PULLUP`, active LOW *(swapped with `RISE`)* |
| `38` | Button `VOX` (Red) | `INPUT_PULLUP`, active LOW |
| `45` | Toggle `FXOFF` | 2-pos `MTS-102`, **Inverted** (`TOG_FXOFF_INV = true`) |
| `47 / 48` | Toggle `SPACE` | 3-pos `MTS-103` (`P1=G47`, Center, `P3=G48`) |
| `17 / 18` | `UART1 TX / RX` | Cross-wired to ESP #1 (`17 ↔ 18`, 460800 baud) |
| `39` | `I2S0 DIN` (RX) | Receives L/R Split audio from ESP #1 `GPIO 40` |
| `40` | `I2S0 DOUT` (TX) | Sends mono master mix to `MAX98357A DIN` |
| `41 / 42` | `I2S0 BCK / WS` (Master OUT) | Drives both `ESP #1 GPIO 41/42` and `MAX98357A BCLK/LRC` |

> **Reserved / Unused Pins on Both ESP32-S3 Boards:** `GPIO 19, 20` (native USB-C flashing), `GPIO 35–37` (Octal PSRAM), `GPIO 43, 44` (UART0).

---

## 4. Critical Wiring Safety Checklist (Stop-List)

* **NEVER connect `MAX98357A` speaker `-` to `GND`:** It is a Bridge-Tied Load (BTL) Class-D output; grounding `-` will destroy the IC immediately.
* **NEVER tie `ESP #1 3.3V` to `ESP #2 3.3V`:** Each board has its own LDO regulator; connecting them causes regulator contention and overheating.
* **NEVER apply `+5V` to `CD74HC4067` or `ST7789`:** Both must be powered strictly from `ESP #1 3.3V` to stay within ESP32-S3 GPIO voltage limits.
* **NEVER flash via PC USB-C while external power is connected:** Always unplug the rear panel USB-C power cable and flip `PWR` to `OFF` before plugging a programming cable directly into ESP #1 or ESP #2.
* **NO power wire on EC11 encoders or signal toggles:** Encoders and toggles use internal ESP32 pull-ups (`INPUT_PULLUP`) and connect strictly between `GND` and their assigned GPIO/Mux channel.