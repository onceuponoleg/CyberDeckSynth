# CyberDeckSynth (release)

**You don't need to know music theory or play any instrument to jam on hardware.** 

**CyberDeckSynth** is a standalone, dual-ESP32-S3 generative groovebox, synthesizer, and live FX deck built for non-musicians and DIY makers. Powered by a strict **Harmonic Lock** engine and a zero-menu tactile front panel, it lets you turn knobs, flip metal toggles, and hit glowing performance buttons to sculpt real Techno, Synthwave, and Cyberpunk tracks in real time—with zero chance of hitting a wrong note.

No custom PCB is required, every part is off-the-shelf, and the acoustic case prints 100% support-free on a standard 3D printer—just plug in a single USB-C cable and start jamming.

![CyberDeckSynth Photo #2](docs/images/showcase_1.jpg)

## Demo
Video demo is available on [YouTube](https://www.youtube.com/watch?v=atZHXa0Md14).

## Key Highlights

* **Dual-ESP32 Split-Bus Audio Architecture**
  * **ESP #1 (Brain & Sound Engine):** 16-step generative sequencer, 8-bar Macro Evolution arranger, multi-kit hybrid drum machine, Moog/303 bass synth, 3-engine lead synthesizer, 3-voice chord stabs, Cinematic Multi-Layer Drone, Psychoacoustic Virtual Sub-Bass, and 320×240 Smart HUD.
  * **ESP #2 (Warp FX & Master Bus):** Receives a **44.1 kHz / 16-bit L/R Split I2S stream** (`L = Drums + Bass`, `R = Synth + Chords/Drone Pad`), applying true kick-triggered sidechain pumping, Shimmer +12/+19 reverb, tempo-synced echo, 3-stage Ghost lo-fi crusher, live punch-in DJ FX (`STUT`, `STOP`, `RISE`, `VOX`), 3-band Linkwitz-Riley Isolator EQ, 75 Hz speaker protection HPF, and studio peak limiter.
* **Impossible to Play Out of Key (Harmonic Lock):** Every melody, bassline, chord stab, arpeggio, pitched tom, FM percussion hit, drone layer, and riser sweep is dynamically quantized to the active root note, chord progression, and genre scale.
* **8-Bar "Auto-Breathing" Arranger (Macro Evolution):** Automatically shapes filter openings, chord energy, offbeat hi-hats, and bar-8 drum fills across an 8-bar musical arc.
* **Cinematic Multi-Layer Auto-Drone:** Muting drums with Shimmer ≥ 25% transitions smoothly out of the 16-step grid into a 4-LFO evolving stereo pad with asynchronous FM star-bell chimes.
* **Smart Quantized Auto-Drop + HUD Strobe:** Releasing performance holds (`FILL`, `RISE`, `STOP`, `STUT`) or exiting Drone mode arms a bar-aligned drop with Crash, boosted Kick/Sub impact, tonic reset, and a 3-frame neon display flash.
* **Psychoacoustic Virtual Sub-Bass:** Generates clean 2nd/3rd harmonics (90–260 Hz) from sub-105 Hz energy while taming sub-55 Hz rumble, delivering punchy perceived sub-bass even on compact 3W enclosures.
* **3-Mode Zero-Flicker Smart HUD (ST7789 320×240):** Real-time Synth Cockpit, 16-Band Spectrum Analyzer, and Cyber Oscilloscope with interactive glitch/freeze FX states and pop-up parameter telemetry.
* **Auto-Saving NVS Memory:** All encoder states persist automatically across power cycles with a single 2-button hardware factory reset.

![CyberDeckSynth Photo #1](docs/images/showcase_2.jpg)

## Quick-Start Control Map

| Zone | Encoders | Toggles | Momentary Buttons |
| --- | --- | --- | --- |
| **01 BRAIN** *(ESP #1)* | `BPM` · `TENS` · `DEJA` · `DENS` | `GENRE` (3-pos) · `MOOD` (2-pos) | `SEED` · `MUT` · `ARP` · `TAP` |
| **02 SOUND** *(ESP #1 + TIMB on ESP #2)* | `BEAT` · `CUT` · `GROWL` · `TIMB` | `ENG` (3-pos) · `DKILL` (2-pos) | `SOLO` · `FILL` · `OCT-` · `OCT+` |
| **03 WARP FX** *(ESP #2)* | `SHIM` · `ECHO` · `PUMP` · `GHOST` | `SPACE` (3-pos) · `FXOFF` (2-pos) | `STUT` · `STOP` · `RISE` · `VOX` |
| **MASTER** *(ESP #1 + ESP #2)* | 4× Potentiometers: `LOW` · `MID` · `HIGH` · `VOL` | `PWR` (Hardware) · `DRV` (2-pos) | — |

### Essential Combos
* **`TAP` + Turn `BEAT`** — Adjust Master Drum Volume (**20%–200%**, default **135%**).
* **`TAP` + Press `OCT+`** — Cycle Smart HUD Display Mode (**Cockpit** → **16-Band Spectrum** → **Oscilloscope**).
* **Hold `SEED` + `MUT` (1.2 sec)** — Reset both boards to genre sweet-spot defaults.
* **Toggle `DKILL` ON + `SHIM` ≥ 25%** — Engage **Cinematic Auto-Drone** (hold `ARP` to play arpeggios over the pad).
* **Hold ≥ 0.3s & Release `FILL` / `RISE` / `STOP` / `STUT`** — Arm **Smart Auto-Drop** + **HUD Strobe**.

![CyberDeckSynth Photo #3](docs/images/showcase_3.jpg)

## Repository Structure

```text
CyberDeckSynth/
├── README.md
├── docs/
│   ├── USER_GUIDE.md                 # Full performer manual & workflow tips
│   ├── DSP_AND_ALGORITHMS.md         # Deep dive into synthesis, sequencing & FX math
│   └── ARCHITECTURE_AND_DEV_GUIDE.md # Hardware buses, protocol, core timing & dev guide
└── src/
    ├── common/
    │   ├── dsp_common.h              # LUT sine, PolyBLEP, MoogLadder, AdEnv, IsoEQ3, Limiter
    │   └── protocol.h                # 460800-baud UART binary packets & CRC-8 parser
    ├── esp1/
    │   ├── main_esp1.cpp             # ESP #1 entry: encoders, CD74HC4067 mux, I2S Slave TX, HUD loop
    │   ├── pins_esp1.h               # GPIO pinout & multiplexer channel definitions
    │   ├── sequencer.h               # Harmonic Lock sequencer, 8 DNA riffs, 8-bar Macro Evolution
    │   ├── sound_engine.h            # Drums, Bass, Lead, Chords, VirtualSubBass, CinematicDrone
    │   ├── drum_samples.h            # Flash PCM drum kit (LinnDrum, 808, 909, Crash)
    │   ├── tft_st7789.h              # Bare-metal 20 MHz SPI ST7789 driver & 5×5 bitmap font
    │   └── display_hud.h             # Smart HUD (Cockpit, Spectrum, Scope, Popups, Drop Strobe)
    └── esp2/
        ├── main_esp2.cpp             # ESP #2 entry: encoders, pots, buttons, I2S Master RX/TX
        ├── pins_esp2.h               # GPIO pinout for FX controls, ADC pots & I2S/UART
        ├── fx_engine.h               # Shimmer, Echo, Sidechain, Ghost, Stut/Stop/Rise, EQ, Analyzer
        └── vox_samples.h             # Flash µ-law radio voice sample bank
```

![CyberDeckSynth Photo #4](docs/images/showcase_4.jpg)

## Building & Flashing

Both boards are built with **Arduino / PlatformIO** targeting **ESP32-S3** (dual-core, FPU enabled).

1. **Flash ESP #1 (`esp1_brain`):**
   * Compile and upload `src/esp1/main_esp1.cpp` (with `src/common` and `src/esp1` in the include path).
   * Verify `[ESP1] Boot V2.2 PRO` and `[ESP1] TFT OK` over USB Serial (`115200` baud).
2. **Flash ESP #2 (`esp2_fx`):**
   * Compile and upload `src/esp2/main_esp2.cpp` (with `src/common` and `src/esp2` in the include path).
   * Verify `[ESP2] Boot V2.1 PRO | VOX: <N> | Heap: <N> KB` over USB Serial (`115200` baud).
3. **Power Up Verification:**
   * On the ST7789 top status bar, both **`E2`** (UART link) and **`I2S`** (audio stream active) badges should turn **green**.

![CyberDeckSynth Photo #5](docs/images/showcase_5.jpg)

## Further Documentation

* **[User Guide (`docs/USER_GUIDE.md`)](docs/USER_GUIDE.MD)** — Complete walkthrough of every control, mode, and performance technique.
* **[DSP & Algorithms (`docs/DSP_AND_ALGORITHMS.md`)](docs/DSP_AND_ALGORITHMS.MD)** — Mathematical breakdown of every oscillator, filter, generative engine, and effect.
* **[Architecture & Developer Guide (`docs/ARCHITECTURE_AND_DEV_GUIDE.md`)](docs/ARCHITECTURE_AND_DEV_GUIDE.MD)** — Wire protocols, I2S timing, memory maps, and customization instructions.
* **[Enclosure & Hardware Guide (`docs/ENCLOSURE_AND_HARDWARE.md`)](docs/ENCLOSURE_AND_HARDWARE.MD)** — V5.2 3D-printable Slim Acoustic chassis, OpenSCAD exports, fastener BOM, and assembly guide.
* **[Wiring Diagram & Pinout (`docs/WIRING_DIAGRAM.MD`)](docs/WIRING_DIAGRAM.MD)** — Complete Mermaid electrical schematics, discrete component wiring, verified V5.2 pinouts, and safety checklist.
