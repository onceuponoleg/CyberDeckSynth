# CyberDeckSynth — User Guide

This guide covers every physical control, hidden Shift combination, display mode, and performance technique available on **CyberDeckSynth V2.2 PRO**.

---

## 1. Interface Philosophy

CyberDeckSynth is built for immediate, eyes-free musical control:
* **Encoders** have velocity acceleration (turn slowly for fine ±1–2% steps, turn quickly for up to 3× faster sweeps).
* **Toggles** lock persistent structural modes (Genre, Mood, Synth Engine, Space, Drive, Drum Kill, FX Kill).
* **Momentary Buttons** trigger immediate actions or hold-to-perform effects.
* **Potentiometers** provide tactile absolute control over the Master 3-Band Isolator EQ and Master Output Volume.
* **Smart HUD Pop-ups:** Turning any encoder, flipping a toggle, or moving a potentiometer brings up a large high-contrast parameter card for **1.8 seconds**, then automatically returns to your active visualizer or cockpit view.

---

## 2. Control Reference by Zone

### Zone 01: BRAIN (Sequencer & Harmony)

#### Encoders
| Control | Range | Default | Function |
| --- | --- | --- | --- |
| **BPM** | `60–180` | Genre-based | Master tempo. Switching `GENRE` loads that genre's signature tempo (`TECH: 128`, `SYNT: 112`, `CYBR: 96`). |
| **TENS** | `0–100%` | `45%` | **Harmony & Drama.** Controls chord progression movement (`<20%`: 1-bar drone root; `20–44%`: 2-bar alternation; `≥45%`: full 4-bar progression), chord stab frequency/extensions (7ths above 70%), bass fills, lead filter LFO depth, and high-register climaxes. |
| **DEJA** | `0–100%` | `10%` | **Riff Variation (Déjà Vu).** Three distinct zones:<br>• `0–15%` (**LCK**): Exact locked riff.<br>• `16–65%` (**VAR**): Probabilistic scale-step mutations on off-beats.<br>• `66–100%` (**LOP**): Polyrhythmic loop slicing (cycles through 12-, 8-, or 6-step windows against the 16-step bar). |
| **DENS** | `0–100%` | `58%` | **Phrase Density.** `<45%` thins out non-accented notes; `>52%` activates the secondary **Call & Response** voice on off-beats; `>78%` adds extra rhythmic notes. In **Auto-Drone** mode, controls how frequently upper "star-bell" chimes appear. |

#### Toggles
| Control | Positions | Function |
| --- | --- | --- |
| **GENRE** | **TECH** (Top)<br>**SYNT** (Mid)<br>**CYBR** (Bot) | Switches the complete musical profile:<br>• **TECH (`128 BPM`):** 4/4 Rave/Techno, 909 Clap + 808 Snare, Phrygian/Dorian scales, tight 1% swing.<br>• **SYNT (`112 BPM`):** 80s Synthwave/Outrun, LinnDrum Snare + Simmons Toms, Aeolian/Major scales, 5% swing.<br>• **CYBR (`96 BPM`):** Broken Electro/Cyberpunk, 808 Snare + Acid 303 resonant bass + FM perc, Hirajoshi/Lydian scales, 9% swing. |
| **MOOD** | **DRK** / **BRT** | Switches scale tables and 4-bar chord progressions between dark/minor/exotic modes and bright/uplifting major modes. |

#### Buttons
| Control | Action | Function |
| --- | --- | --- |
| **SEED** | Press | Generates a brand-new track: picks a new musical root (`F2–E3`), new 4-bar chord progression, new drum groove variation (4 per genre), resets the 8-bar cycle to bar 1 with a Crash, and generates a fresh melodic DNA riff. |
| **MUT** | Press | Cycles through the **8 Melodic DNA Archetypes** (`DRONE CALL`, `BLADE CALL`, `CATHEDRAL`, `80S OSTIN`, `NIGHTCALL`, `TRANCE 3`, `FUNK RIFF`, `OCT HOOK`) and generates a new melody without changing the root or groove. |
| **ARP** | Hold | Temporarily overrides the lead sequence with an ascending/descending chord arpeggio synced to the current harmony. Also works on top of **Auto-Drone** mode. |
| **TAP** | Tap / Shift | • **Short Taps (2–4 beats):** Syncs `BPM` to your tapping interval (`310–1100 ms`).<br>• **Shift Modifier:** Hold `TAP` to unlock secondary combos (`TAP + BEAT`, `TAP + OCT+`) without disturbing BPM. |

---

### Zone 02: SOUND (Drums & Synthesizers)

#### Encoders
| Control | Range | Default | Function |
| --- | --- | --- | --- |
| **BEAT** | `0–100%` | `58%` | **9-Stage Drum Arranger.** `0%` silences drums. Increasing `BEAT` smoothly builds a full club arrangement without turning into chaotic noise: Kick → Minimal Hats → Snare/Clap → Offbeat Open Hats → 16th Grooves → Melodic Perc → Ghost Snares → Simmons/Rumble Toms → Syncopated Kicks & Auto-Fills. |
| **CUT** | `0–100%` | `72%` | **Master Moog 24 dB Filter Cutoff.** Simultaneously sweeps the Bass, Lead, Chord Stabs, and Cinematic Drone pad warmth. |
| **GROWL** | `0–100%` | `25%` | **Bass Wavefolder + Sub Boost + Drum Punch.** Adds FM sub modulation, wavefolder saturation, and Moog resonance to the bass, increases **Virtual Sub-Bass** harmonic richness, and drives kick/snare saturation. |
| **TIMB** | `0–100%` | `50%` | **Timbre Morph.** Adapts to the active `ENG`: Supersaw detune & stereo spread (`SAW`), PWM depth & 5th harmonic mix (`PLS`), FM modulation index & ratio (`FM`), or pad sine-to-saw warmth in Drone mode. |

#### Toggles
| Control | Positions | Function |
| --- | --- | --- |
| **ENG** | **SAW** (Top)<br>**PLS** (Mid)<br>**FM** (Bot) | Selects the lead synthesis engine:<br>• **SAW:** 3× Detuned Supersaw Lead.<br>• **PLS:** Juno-style PWM Pulse + 5th harmonic + Sub.<br>• **FM:** Glass DX7 2-operator FM Bell/Lead. |
| **DKILL** | **DRM** / **MUTE** | Mutes the drum kit for breakdowns. **If `SHIM ≥ 25%`**, engaging `DKILL` automatically activates **Cinematic Auto-Drone** mode. Switching `DKILL` back to `DRM` from Drone mode automatically triggers a **Smart Auto-Drop**. |

#### Buttons
| Control | Action | Function |
| --- | --- | --- |
| **SOLO** | Hold | Mutes Bass, Lead, Chords, and Drone—leaving a pure **Drums-Only** percussive break. |
| **FILL** | Hold / Release | Plays a live drum transition fill (cycles through **4 distinct fill styles** each time you press it: *80s Tom Cascade*, *EDM Snare Roll*, *Electro Syncopated Break*, *Polyrhythmic Perc*). Holding ≥ 0.26s and releasing arms a **Smart Auto-Drop**. |
| **OCT-** | Press | Shifts the lead and response melody down (`-1`, `0`, `+1` octave). |
| **OCT+** | Press | Shifts the lead and response melody up (`-1`, `0`, `+1` octave). *(Also cycles Display View when held with `TAP`.)* |

---

### Zone 03: WARP FX (Space, Sidechain & Live Punch-In FX)

#### Encoders
| Control | Range | Default | Function |
| --- | --- | --- | --- |
| **SHIM** | `0–100%` | `24%` | **Shimmer Reverb (+12/+19 semitones).** Feeds the synth/chord/VOX bus into an octave-and-fifth pitch-shifted reverb cloud. Setting `SHIM ≥ 25%` with `DKILL` enabled activates **Auto-Drone**. |
| **ECHO** | `0–100%` | `28%` | **Tempo-Synced Delay.** Rhythmic delay locked to `BPM` whose subdivision and filtering adapt to the `SPACE` switch. |
| **PUMP** | `0–100%` | `45%` | **Kick Sidechain.** Ducks the synth, chords, and FX tails on every kick drum hit (synced with zero jitter via `kick_seq`). |
| **GHOST** | `0–100%` | `0%` | **3-Zone Lo-Fi / Glitch Destroyer** (applied to the synth bus):<br>• `0%`: True bypass.<br>• `1–35%`: Analog **Tape Warble** (pitch flutter).<br>• `36–75%`: **8-Bit Bitcrusher** & sample-rate reducer.<br>• `76–100%`: **Cyber Ring-Modulator Glitch**. |

#### Toggles
| Control | Positions | Function |
| --- | --- | --- |
| **SPACE** | **BRT** (Top)<br>**DRK** (Mid)<br>**DUB** (Bot) | Changes the sonic character of both `SHIM` and `ECHO`:<br>• **BRT:** Bright +12/+19 shimmer + crisp dotted-8th (`3/4 beat`) echo.<br>• **DRK:** Dark techno hall reverb (no pitch shift, heavy damping) + dark 8th-note (`1/2 beat`) echo.<br>• **DUB:** Warm moderate shimmer + LFO-modulated, bandpass-filtered dub tape delay (`2/3 beat`) with high feedback. |
| **FXOFF** | **FX** / **DRY** | Smoothly bypasses `SHIM`, `ECHO`, `PUMP`, and `GHOST` for instant raw dry drops. *(Note: `RISE` temporarily overrides bypass so build-ups always work.)* |

#### Buttons (Punch-In Performance FX)
| Control | Action | Function |
| --- | --- | --- |
| **STUT** | Hold / Release | **Beat-Repeat Stutter.** Captures the live mix and loops an 1/8-note slice. Continuing to hold automatically subdivides into **1/16** (~0.4s) and **1/32** (~0.86s) rolls while tearing the Spectrum/Scope display with cyber-glitch visuals. Releasing after ≥ 0.26s arms **Auto-Drop**. |
| **STOP** | Hold / Release | **Vinyl Tape Stop.** Smoothly brakes playback pitch and speed down to a dead stop while freezing the visualizer. Releasing spins the tape back up and arms **Auto-Drop**. |
| **RISE** | Hold / Release | **DJ Wash-Out Riser.** Sweeps a resonant 2-pole high-pass filter across the entire mix (`70 Hz → 2520 Hz`), floods `SHIM` and `ECHO` with the full track (including drums), adds a key-locked rising tone + airy hiss, and fires a deep **sub-bass drop impact** + **Auto-Drop** on release. |
| **VOX** | Press | Fires the next **Radio Voice Sample** from ESP #2 Flash memory with authentic radio squelch noise, bandpass filtering, and a boosted send to Shimmer & Echo (protected from sidechain ducking so the vocal echoes ring clearly). Displays the sample's tag on the HUD. |

---

### Zone 04: MASTER (EQ, Drive & Output)

| Control | Type | Function |
| --- | --- | --- |
| **DRV** | 2-pos Toggle | **Pre-FX Asymmetric Overdrive.** Adds punchy harmonic warmth and mid-presence saturation before reverb/echo tails. |
| **LOW** | Potentiometer | **Isolator EQ Low (< 280 Hz).** Center = unity (`0 dB`), full left (`≤2%`) = total frequency kill, full right = boost. |
| **MID** | Potentiometer | **Isolator EQ Mid (280 Hz – 2.4 kHz).** Center = unity, full left = kill, full right = boost. |
| **HIGH** | Potentiometer | **Isolator EQ High (> 2.4 kHz).** Center = unity, full left = kill, full right = boost. |
| **VOL** | Potentiometer | **Master Output Volume.** Smooth quadratic loudness taper feeding the MAX98357A amplifier. |

---

## 3. Shift Combinations & System Actions

| Combination | Action | Visual Feedback |
| --- | --- | --- |
| **Hold `TAP` + Turn `BEAT`** | Adjusts **Master Drum Volume** (`20%–200%`, default `135%`). Saved in NVS. | Pop-up `DRM VOL` (`SOFT DRUMS` / `BALANCED PUNCH` / `CLUB DRUM BOOST`) |
| **Hold `TAP` + Press `OCT+`** | Cycles the Smart HUD between its **3 Display Modes**. | Pop-up `DISPLAY / VIEW` (`1/3`, `2/3`, `3/3`) |
| **Hold `SEED` + `MUT` (1.2s)** | **Factory Reset** on both ESP #1 and ESP #2 to genre sweet-spot defaults. | Pop-up `MEMORY / RESET DEF` |

---

## 4. Smart HUD Guide

### Top Status Bar (Always Visible)
```text
[TECH] DRK SAW  128  A 5  [E2] [I2S]
```
* **Genre Badge:** `TECH` (Orange), `SYNT` (Magenta), `CYBR` (Cyan).
* **Mood & Engine:** `DRK`/`BRT` + `SAW`/`PLS`/`FM`.
* **BPM:** Current tempo (`060–180`).
* **Harmony & 8-Bar Breathing Indicator (`A 5`):** Shows the currently sounding chord root note plus the active bar (`1`–`8`) of the **8-Bar Macro Evolution** cycle:
  * **Bars `1–4` (Cyan):** Foundation & gradual filter opening.
  * **Bars `5–7` (Yellow):** Climax—brighter chords, extra hi-hat energy, rising tension on bar 7.
  * **Bar `8` (Orange):** Automatic transition fill on steps 12–15 leading into a fresh Crash on bar 1.
  * **`DRP` Flash:** Replaces the chord/bar badge during an Auto-Drop strobe.
* **System Health Badges:** `E2` (Green = UART bridge online, Red = disconnected), `I2S` (Green = audio stream flowing, Red = no audio signal).

### 3 Center Viewport Modes (`TAP + OCT+`)
1. **1/3 — SYNTH COCKPIT:** Real-time bars for `CUT`, `GRW`, `TMB`, `BET`, `DNS`, `TNS` (left) and `SHM`, `ECH`, `PMP`, `GHS` (right), plus status pills (`DRV`, `DRM`/`MUTE`/`DRN`/`SOLO`/`FILL`, `O-1..+1`, `LCK`/`VAR`/`LOP`/`ARP`, `SP:BRT/DRK/DUB`, `FX`/`DRY`, `STT`/`STP`/`RIS`/`VOX`).
2. **2/3 — 16-BAND SPECTRUM:** Real-time 16-band frequency analyzer (`65 Hz – 4.6 kHz`) with falling white peak caps. Glitches horizontally on `STUT` and freezes on `STOP`.
3. **3/3 — CYBER OSCILLOSCOPE:** Zero-crossing-triggered waveform scope with neon glow trail, RGB glitch separation on `STUT`, and waveform freeze on `STOP`.

### Bottom Strip & Step Sequencer
* **16-Step LED Bar:** Tracks the active 16th-note step (`0–15`), colored by genre (turns orange on `FILL`, magenta on `ARP`, flashes white/neon on `Auto-Drop`).
* **Master Strip:** Live bars for `L` (EQ Low), `M` (EQ Mid), `H` (EQ High), `V` (Volume), and a 24-segment **VU Peak Meter** with peak-hold indicator.

---

## 5. Signature Performance Workflows

* **Cinematic Ambient Interlude → Huge Club Drop:**
  1. Turn `SHIM` up to `45–70%` and flip `DKILL` to `MUTE`. The track melts smoothly into the beatless **Cinematic Drone** (`DRN` badge appears).
  2. Hold `ARP` to weave shimmering arpeggios over the evolving pad, or press `VOX` to fire radio transmissions into the shimmer cloud.
  3. Flip `DKILL` back to `DRM`. The system arms **Auto-Drop**, snaps back to bar 1 on the downbeat with a Crash, sub-bass boost, and neon **HUD Strobe**.
* **Classic Wash-Out Build-Up:**
  1. Hold `RISE` (optionally combine with `FILL` or `STUT` near the peak).
  2. Release on the downbeat—ESP #2 triggers a deep sub-boom while ESP #1 resets the 8-bar arrangement to bar 1 with a Crash and strobe flash.
* **Auto-Save Behavior:** Any encoder or genre change is automatically committed to flash (NVS) after **4.5 seconds** of inactivity, preserving flash wear while ensuring your patch is ready next time you power on.