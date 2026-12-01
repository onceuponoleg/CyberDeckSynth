# CyberDeckSynth — System Architecture & Developer Guide

This document describes the hardware topology, RTOS task allocation, inter-chip communication buses, input drivers, display renderer, and extension workflows for developers working on **CyberDeckSynth**.

---

## 1. Dual-ESP32 Hardware & RTOS Topology

```text
+--------------------------------------------+          +--------------------------------------------+
|               ESP #1 (BRAIN)               |          |               ESP #2 (WARP FX)             |
|                                            |          |                                            |
| Core 0 (Prio 5): audioTaskEsp1             |  I2S TX  | Core 0 (Prio 5): audioTaskEsp2             |
|  - CyberSequencer (16-step + 8-bar Macro)  | =======> |  - I2S Master Full-Duplex (BCK/WS Master)  |
|  - SoundEngineEsp1 (L=Drums+Bass, R=Synth) | 44.1kHz  |  - CyberFxEngine + IsoEQ3 + MasterLimiter  |
|  - I2S Slave TX (8×128 DMA)                | 16-bit   |  - 16-Band SVF Spec + 32-pt Scope Analyzer |
|                                            |          |  - I2S Master TX ===> MAX98357A Mono Amp   |
| Core 1 (loop + 1 kHz esp_timer):           |          |                                            |
|  - 7× EC11 Quadrature Encoders             |  UART1   | Core 1 (loop + 1 kHz esp_timer):           |
|  - CD74HC4067 16-ch Mux (Buttons/Toggles)  | <======> |  - 5× EC11 Quadrature Encoders             |
|  - ST7789 320×240 SPI (20 MHz) SmartHud    |  460800  |  - 4× 12-bit ADC Pots (EMA + Hysteresis)   |
|  - NVS Auto-Save ("cd_e1")                 |  CRC-8   |  - 4× FX Buttons + 2× FX Toggles           |
+--------------------------------------------+          |  - NVS Auto-Save ("cd_e2")                 |
                                                        +--------------------------------------------+
```

### Core Pinning & Synchronization
* **Core 0 (`AudioE1` / `AudioE2`, Priority 5, 8 KB stack):** Dedicated strictly to real-time DSP and I2S DMA servicing (`128` stereo frames = `2.90 ms` latency per DMA block). Zero blocking I/O, zero `Serial` prints, zero heap allocations.
* **Core 1 (`loop()` + `esp_timer`):** Handles UI, SPI display flushing, UART framing, NVS flash writes, mux scanning, and ADC reads.
* **Thread Safety:** Control state snapshots (`ControlSnapshot` on ESP #1, `FxControl` + visualizer buffers on ESP #2) are exchanged between Core 1 and Core 0 inside short spinlock critical sections (`portMUX_TYPE` / `taskENTER_CRITICAL`).

---

## 2. Inter-Board Buses

### A. I2S Audio Bus (L/R Split Transport)
* **Clock Ownership:** **ESP #2** runs in `I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_RX` (generates `BCK` and `WS` for both ESP #1 and the MAX98357A DAC). **ESP #1** runs in `I2S_MODE_SLAVE | I2S_MODE_TX`.
* **Format:** Standard Philips I2S, `44,100 Hz`, 16-bit signed stereo (`I2S_CHANNEL_FMT_RIGHT_LEFT`), `dma_buf_count = 8`, `dma_buf_len = 128`, `use_apll = false`.
* **Channel Mapping (ESP #1 → ESP #2):**
  * **Left (`sL`):** Drums + Bass + Virtual Sub-Bass + Drone Sub.
  * **Right (`sR`):** Lead Synth + Call & Response + Chord Stabs + Drone Pad & Star Chimes.
  * **Silent Pilot Signal:** If both channels are `0` on sample 0 of a block, ESP #1 injects an inaudible `±4` LSB pilot pulse so ESP #2's I2S link detector (`rxPeak >= 2`) keeps the `I2S` indicator green during total mute.
* **Output Mapping (ESP #2 → MAX98357A):** ESP #2 mixes and masters to clean mono (`out16`), writing identical samples to both L and R slots (`±31500` peak headroom).

### B. UART Control & Telemetry Bridge (`src/common/protocol.h`)
* **Physical Layer:** `Serial1` at **`460,800` baud**, `8N1`.
* **Framing & Integrity:** Packed binary structs framed by 2-byte sync headers and validated by **CRC-8** (polynomial `0x07`, init `0x00`) using the stateful `PacketParser<T, M0, M1>` class.
* **Transmission Cadence:**
  * **ESP #1 → ESP #2 (`Msg1To2`, 14 bytes):** Sent every `10 ms` OR immediately on any kick trigger (`gKickSeq` change) or toggle/button event.
  * **ESP #2 → ESP #1 (`Msg2To1`, 78 bytes):** Sent every `25 ms` (`40 Hz` visualizer & VU update rate) OR immediately on any FX control event.

#### `Msg1To2` Packet Layout (`0xAA 0x55`)
| Offset | Field | Type | Description |
| --- | --- | --- | --- |
| `0..1` | `magic0, magic1` | `uint8_t[2]` | `0xAA`, `0x55` |
| `2..3` | `bpm_x10` | `uint16_t` | Tempo × 10 (`600..1800`) |
| `4` | `step` | `uint8_t` | Current sequencer step (`0..15`) |
| `5..8` | `genre, mood, drv, dkill` | `uint8_t[4]` | Active brain/sound mode flags |
| `9` | `kick_seq` | `uint8_t` | Rolling counter incremented on every kick (drives ESP #2 sidechain) |
| `10..11` | `root_note, scale_id` | `uint8_t[2]` | Active MIDI root note & scale index (for harmonic Riser/VOX) |
| `12` | `reset_seq` | `uint8_t` | Rolling counter incremented on `SEED+MUT` factory reset |
| `13` | `crc` | `uint8_t` | CRC-8 over bytes `0..12` |

#### `Msg2To1` Packet Layout (`0x55 0xAA`)
| Offset | Field | Type | Description |
| --- | --- | --- | --- |
| `0..1` | `magic0, magic1` | `uint8_t[2]` | `0x55`, `0xAA` |
| `2..6` | `timb, shim, echo, pump, ghost` | `uint8_t[5]` | ESP #2 encoder values (`0..100`) |
| `7..10` | `eq_low, eq_mid, eq_high, volume` | `uint8_t[4]` | Potentiometer percentages (`0..100`) |
| `11` | `btn_mask` | `uint8_t` | Bitmask: `STUT (1<<0)`, `STOP (1<<1)`, `RISE (1<<2)`, `VOX (1<<3)` |
| `12..13` | `space_mode, fxoff` | `uint8_t[2]` | Space mode (`0..2`) & FX bypass flag |
| `14..15` | `i2s_ok, vu_peak` | `uint8_t[2]` | I2S audio-present flag & VU meter (`0..100`) |
| `16..18` | `ev_id, ev_val, ev_seq` | `uint8_t[3]` | Last UI event (`Esp2EventId`) for HUD pop-up triggering |
| `19..34` | `spec[16]` | `uint8_t[16]` | 16-band spectrum levels (`0..100`) |
| `35..66` | `wave[32]` | `int8_t[32]` | 32-point oscilloscope waveform (`-100..+100`) |
| `67..76` | `vox_tag[10]` | `char[10]` | Null-terminated label of active VOX sample |
| `77` | `crc` | `uint8_t` | CRC-8 over bytes `0..76` |

---

## 3. Input Scanning & Debouncing

### Quadrature Encoders (Both Boards)
* Polled at **`1,000 Hz`** inside an `esp_timer` callback (`pollEncodersCb`) using a 16-state Gray-code lookup table (`QUAD_LUT`) and per-encoder direction multiplier (`def.dir`).
* `consumeEncDelta()` divides raw transitions by 2 (half-detent) and applies dynamic velocity acceleration:
  * Turn interval `< 45 ms` → **3×** step multiplier
  * Turn interval `< 95 ms` → **2×** step multiplier
  * Turn interval `≥ 95 ms` → **1×** step multiplier
  * Clamped to `±6` (BPM) or `±8` (percentage params) per frame.

### CD74HC4067 Multiplexer (ESP #1)
* Scanned every `8 ms` (`readMuxRaw()`), skipping `MUX_UNUSED_CH`, with a `150 µs` settling delay per channel.
* Debounced using a 3-consecutive-match state filter (`~24 ms` settle time) before emitting press/release edges (`hitDown` / `hitUp`) or toggle updates.
* **Shift Handling:** `TAP` tracks `tapShiftUsed` and `tapDownMs`. If `TAP` is combined with `BEAT` rotation or `OCT+` press, `tapShiftUsed` suppresses Tap Tempo on button release.

### Analog Potentiometers (ESP #2)
* Read every `15 ms` at 12-bit resolution (`ADC_11db` attenuation), averaging `12` samples per channel (`16` on boot), passed through an EMA filter ($\alpha = 0.14$) with `2%` end-stop deadzones (`<2% → 0%`, `>98% → 100%`).
* **Smart Hysteresis:** Requires a `≥ 3%` change to wake from idle (eliminating phantom ADC jitter pop-ups), then switches to `1%` resolution for `900 ms` while the knob is actively moving.

---

## 4. ST7789 Smart HUD Renderer (`tft_st7789.h` & `display_hud.h`)

* **Bare-Metal SPI (`20 MHz`, `SPI_MODE0`):** Uses direct `SPI.writeBytes()` bursts with a custom 5×5 bitmap font (`FONT5X5`) scaled 1×–4× into a stack buffer for single-transaction character draws.
* **Dirty-Flag Caching:** Top bar, cockpit bars, toggles, step indicators, EQ bars, and all 24 VU segments cache their previous values (`pGenre_`, `dLeft_[]`, `vuCache_[]`, etc.) and only repaint changed regions at `25 Hz` (`40 ms` UI tick).
* **Strip-Buffered Visualizers (Zero Flicker):** Spectrum and Oscilloscope views (`304×100` px) render in five horizontal `304×20` RGB565 big-endian strips (`stripBuf_[12160]`) pushed directly via `tft_->pushBytes()`. This avoids allocating a 60 KB full framebuffer while eliminating screen tearing.
* **Non-Blocking Strobe State Machine:** `triggerDropStrobe()` + `tickStrobe()` steps through 3 timed frames (`0 ms` White flash → `+65 ms` Genre Neon flash → `+95 ms` Clean border/step/header restore) without blocking `loop()`.

---

## 5. NVS Persistence Schema

Both boards defer flash writes by `4,500 ms` after the last control change (`nvsDirty` / `nvsLastModMs`) to protect flash endurance.

* **ESP #1 Namespace `"cd_e1"`, key `"st"` (`BRAIN_MAGIC = 0xCD010002`):**
  Stores `bpm`, `tens`, `deja`, `dens`, `beat`, `cut`, `growl`, `drumGain`, `oct`, `genre`.
  *(If hardware `GENRE` toggle position changed while powered off, ESP #1 automatically overrides saved `bpm` with the newly selected genre's default BPM.)*
* **ESP #2 Namespace `"cd_e2"`, key `"st"` (`FX_MAGIC = 0xCD020001`):**
  Stores `timb`, `shim`, `echo`, `pump`, `ghost`.

> **Developer Tip:** Whenever you add or reorder fields in `SavedBrain` or `SavedFx`, increment `BRAIN_MAGIC` or `FX_MAGIC` so existing boards cleanly initialize new defaults on first boot.

---

## 6. Extending the Firmware

### Adding or Replacing Drum Samples (`src/esp1/drum_samples.h`)
`DrumSynth` expects 16-bit signed mono PCM arrays at `44,100 Hz` indexed in `DRUM_BANK[]`:
* Slot `0`: Synthwave Snare (LinnDrum)
* Slot `1`: Techno / Cyber Snare (808)
* Slot `2`: 909 Clap
* Slot `3`: Closed Hi-Hat
* Slot `4`: Open Hi-Hat
* Slot `5`: Crash Cymbal

### Adding Radio VOX Samples (`src/esp2/vox_samples.h`)
Encode mono audio as **8-bit ITU-T µ-law** at `VOX_SAMPLE_RATE` (typically `8 kHz` or `11.025 kHz` to maximize Flash capacity) and register each entry in `VOX_BANK[]` with a short uppercase `tag` (max 9 chars, displayed on the HUD pop-up).

### Adding a New UART Telemetry Parameter
1. Add the field to `Msg1To2` or `Msg2To1` in `src/common/protocol.h` (keep `crc` as the final byte).
2. Populate it in `sendToEsp2()` (`main_esp1.cpp`) or `sendToEsp1()` (`main_esp2.cpp`).
3. Reflash **both** ESP #1 and ESP #2 together so `sizeof(T)` matches on both ends of `PacketParser`.