# CyberDeckSynth — DSP & Generative Algorithms

All audio synthesis runs at **44,100 Hz / 16-bit** in single-precision floating point (`float`), utilizing a 1024-point interpolated sine lookup table (`fastSin01`), Padé-approximated hyperbolic tangent saturation (`fastTanh`), and anti-aliased `PolyBLEP` oscillators (`src/common/dsp_common.h`).

---

## 1. Generative Sequencer (`src/esp1/sequencer.h`)

### Harmonic Lock Matrix
All pitched generators (Bass, Lead, Call & Response, Chord Stabs, Toms, FM Percussion, Cinematic Drone, and Riser Tone) query a shared harmonic state:
* **Root Pool:** 7 club-friendly roots `{F2, G2, A2, Bb2, C3, D3, E3}` (`MIDI 41–52`).
* **6 Genre × Mood Scales (8 degrees each):**
  | Genre | Dark (`MOOD=0`) | Bright (`MOOD=1`) |
  | --- | --- | --- |
  | **TECHNO (0)** | Phrygian `{0,1,3,5,7,8,10,12}` | Dorian `{0,2,3,5,7,9,10,12}` |
  | **SYNTHWAVE (1)** | Natural Minor `{0,2,3,5,7,8,10,12}` | Major 7th `{0,2,4,7,9,11,12,14}` |
  | **CYBER (2)** | Hirajoshi/Nostalgia `{0,2,3,7,8,12,14,15}` | Lydian `{0,2,4,6,7,9,11,12}` |
* **8 Chord Progressions (4 Dark, 4 Bright):** 4-bar semitone offset arrays indexed by `macroBar_ & 3` and gated by `TENS` (`<20`: static root, `<45`: 2-bar loop, `≥45`: full 4-bar progression).

### 8 Melodic DNA Archetypes
Pressing `MUT` (or `SEED`) cycles `dnaIdx_` (`0..7`) and procedurally populates a 16-step motif (`baseDeg_`, `baseOct_`, `baseGate_`, `baseHold_`, `baseSlide_`, `baseAcc_`):
0. **`DRONE CALL`** — 2 sustained half-bar phrases with slide into step 8.
1. **`BLADE CALL`** — Expressive 3-note legato call (`steps 0, 3, 6`) leaving space for echo tails.
2. **`CATHEDRAL`** — 4 stately quarter-note pillars with slide on beat 3.
3. **`80S OSTIN`** — Driving 8th-note 4-note repeating ostinato.
4. **`NIGHTCALL`** — Dual half-bar syncopated 3-note phrases (`0, 3, 6` and `8, 11, 14`).
5. **`TRANCE 3`** — 3-note melodic loop wrapping polymetrically across the 16-step grid.
6. **`FUNK RIFF`** — Syncopated 8-step mask (`0b10011010`) with octave pops.
7. **`OCT HOOK`** — Minimal two-note hook with octave jumps and slides.

### Déjà Vu (`DEJA`) & Density (`DENS`)
* **`DEJA ≤ 15%`:** Direct step lookup (`srcStep = st`).
* **`16–65%`:** Deterministic hash (`st*73 + bar4*199 + varSalt_`) mutates off-beat scale degrees by ±1 or ±2 steps with probability `(deja - 15) * 2%`.
* **`> 65%`:** Polyrhythmic step-window modulo (`12`, `8`, or `6` steps) driven by `(bar4 * 16 + st) % loopLen`.
* **`DENS`:** Probabilistically drops unaccented gates below `45%`, injects secondary **Call & Response** notes (`deg + 2`) on empty odd steps above `52%`, and adds extra notes above `78%`.

### Genre Swing Timing
Step length in samples is modulated per even/odd 16th note:
$$\text{samples} = \frac{44100 \times 60}{\text{BPM} \times 4} \times (1 \pm s)$$
where $s = 0.01$ (**TECH**), $0.05$ (**SYNT**), and $0.09$ (**CYBR**).

### 8-Bar Macro Evolution ("Auto-Breathing")
The sequencer tracks an 8-bar cycle (`macroBar_ = 0..7`), outputting smoothed modulation envelopes to `SoundEngineEsp1`:
* **Filter Offset (`macroCutMod`):** Steps from `-0.05` (bar 1) up to `+0.30` (bar 8), plus a linear `+0.11` ramp across the 16 steps of bars 7 and 8.
* **Arrangement Energy (`macroEnergy`):** Scales chord stab velocity (`0.52` → `1.00`), activates offbeat 16th closed hi-hats on climax bars 5–6, and triggers an automatic bar-8 turnaround fill on steps `12–15` (kick drop on 14–15, snare/tom crescendo, open hat + clap on 15, Crash on bar 1).

### Quantized Auto-Drop
When `armAutoDrop()` is flagged (upon releasing a ≥ 260 ms hold on `FILL`, `RISE`, `STOP`, `STUT`, or exiting Auto-Drone), the sequencer waits for `step == 0` (or fires immediately if already on steps `0..2`):
1. Forces `step_ = 0` and `macroBar_ = 0` (instant resolution to Bar 1 Tonic).
2. Triggers `dropImpact = true`, `crash = true`, full-velocity `kick`, `bass`, and `chord`.
3. Fires `dropBoostEnv_ = 1.0` in `SoundEngineEsp1` (transient boost to filter cutoff, drum volume, and Virtual Sub-Bass harmonics) and increments `gDropFireSeq` to trigger the 3-frame **HUD Strobe**.

---

## 2. Sound Synthesis Engines (`src/esp1/sound_engine.h`)

### Hybrid Multi-Kit Drum Synth (`DrumSynth`)
Combines Flash-resident 16-bit PCM samples (`drum_samples.h`) with real-time analog/FM synthesis and outputs two separate buses (`outKick` and `outPerc`):
* **Kick:** Analog pitch-swept sine (`47–52 Hz` base + exponential sweep `125–155 Hz`), soft attack anti-click ramp, `fastTanh` punch saturation driven by `GROWL`.
* **Snare:** Flash PCM (**LinnDrum** for SYNT, **808** for TECH/CYBR) layered with an analog pitched body + bandpass noise tail.
* **Clap / Hats / Crash:** Dedicated Flash PCM channels (`909 Clap`, `Closed Hat` with choke, `Open Hat`, `Crash`).
* **Melodic Toms:** Pitch-swept sine tuned dynamically to the active scale via `scaleHz()`.
* **Melodic FM Percussion:** 2-operator FM voice whose modulator ratio adapts by genre (`1.50` Techno rim/wood, `2.00` Synthwave perc, `2.41` Cyberpunk metallic hit).

### Bass Synthesizer (`BassSynth`)
* **Oscillators:** PolyBLEP Saw + Sub-sine with 2× harmonic FM modulation controlled by `GROWL`. In **CYBR** genre, switches to an **Acid 303** topology (PolyBLEP Square + Saw + Sub) with portamento slides and accented resonant filter envelopes.
* **Wavefolder & Grit:** Above 3% `GROWL`, blends sinusoidal wavefolding (`fastSin01(raw * drive)`) and asymmetric soft-clipping (`raw + 0.15 * raw²`).
* **Filter:** 4-pole 24 dB/oct **Moog Ladder** (`MoogLadder`) updated every 8 samples (`5.5 kHz` control rate).

### Lead Synthesizer (`LeadSynthDuo`) & Chord Stabs (`ChordStabSynth`)
* **Engine 0 (`SAW`):** 3× PolyBLEP detuned Supersaw (`timb01` controls detune `0.15%–1.35%`).
* **Engine 1 (`PLS`):** LFO-modulated PWM square wave + fifth harmonic (`1.498×`) + octave-down sub-sine.
* **Engine 2 (`FM`):** 2-operator DX7-style FM (`2:1` or `3:1` ratio above 72% `TIMB`) with dynamic filter-envelope modulation index.
* **Call & Response Voice:** Dedicated triangle/sine secondary voice sharing the Moog Ladder filter.
* **Chord Stabs (`ChordStabSynth`):** 3-voice detuned (`0.9982 / 1.0 / 1.0022`) triangle/saw triad filtered by a 2-pole envelope-tracked low-pass filter.

### Psychoacoustic Virtual Sub-Bass (`VirtualSubBass`)
Processes the summed low-end bus (`Kick + Bass + Drone Sub`) before mixing with upper percussion:
1. **Sub Extraction:** Cascaded 2-pole LPF at ~`105 Hz` isolates pure fundamental bass energy ($s$).
2. **Harmonic Synthesis:**
   * 2nd harmonic (octave up): $h_2 = 2.9 s^2$
   * 3rd harmonic (warm fifth): $h_3 = \frac{2.5 s}{1 + |2.5 s|} - 1.12 s$
   * Combined: $h = 0.74 h_2 + 0.36 h_3$
3. **Band-Pass Shaping:** High-pass (~`90 Hz`, strips DC offset from $s^2$) followed by low-pass (~`260 Hz`, removes upper buzz).
4. **Rumble Control:** Subtracts `45%` of sub-`55 Hz` infra-rumble, preventing excursion overload on small speakers while keeping the synthesized harmonics fully audible above ESP #2's `75 Hz` HPF.

### Cinematic Multi-Layer Drone (`CinematicDrone`)
Smoothly crossfaded in (`droneMix_`) whenever `DKILL != 0 && SHIM >= 25%`:
* **4 Irrational LFOs:** Free-running frequencies (`0.061`, `0.097`, `0.153`, `0.241 Hz`) prevent audible looping.
* **Harmonic Morphing:** Every `18–34` sequencer steps (randomized), picks a new upper color degree (7th/9th/11th/5th from the active scale) and glides oscillator frequencies over ~`1.4 s`.
* **Split L/R Architecture:**
  * **Channel L (`outSubL`):** Breathing sine/triangle sub-bass oscillator routed cleanly into the Virtual Sub-Bass bus (stays tight and dry).
  * **Channel R (`outPadR`):** 4-voice evolving choir pad (morphed from sine+tri to soft saw via `TIMB`, filtered by a 2-pole breathing LPF) + asynchronous **FM Star-Bell Chimes** triggered on a non-BPM-locked randomized timer scaled by `DENS`, routed directly into ESP #2's Shimmer & Echo.

---

## 3. Warp FX & Master Bus (`src/esp2/fx_engine.h`)

ESP #2 receives `inL` (Drums + Bass) and `inR` (Synth + Chords/Drone Pad) and runs the following serial/parallel DSP chain:

1. **DJ Wash-Out Riser Envelope (`riseProg_`):** Ramps up over `2.8 s` when `RISE` is held, dynamically pushing the entire mix (including `inL`) into Shimmer & Echo.
2. **Kick-Triggered Sidechain (`PUMP`):** Triggered by `kick_seq` delta from UART. Holds full ducking for `950` samples (`~21.5 ms`), then exponentially releases synced to `62%` of one beat. Shapes ducking via quadratic curve (`sc * (1.85 - 0.85 * sc)`). VOX and Riser tails are exempted via `tailDuck`.
3. **Ghost Crusher (`processGhostCrusher`):** Applied to `inR`.
   * `0.01–0.35`: Linear-interpolated LFO delay-line tape warble (`512`-sample buffer).
   * `0.36–0.75`: Sample-and-hold decimation (up to `14×`) + amplitude bit quantization (`20` down to `5.5` levels).
   * `0.76–1.00`: Ring modulation (`145–365 Hz` carrier).
4. **Radio VOX (`processVoxSample`):** Decodes 8-bit ITU-T µ-law Flash samples via a 256-entry LUT with fractional resampling (`VOX_SAMPLE_RATE / 44100`), entry/exit white-noise squelch bursts, and bandpass radio EQ. Sends `1.48×` to Shimmer and `0.95×` to Echo.
5. **Shimmer Reverb (`processShimmerReverb`):** Dual triangular-windowed granular pitch shifters (`2048`-sample ring buffer) shifting **+12 semitones** (2× read speed) and **+19 semitones** (3× read speed) into a 4-comb (`1499, 1787, 2089, 2381` samples) + 2-allpass (`347, 521` samples) Schroeder network with per-mode damping (`BRT / DRK / DUB`) and DC blocker.
6. **Tempo Echo (`processEcho`):** `32,768`-sample (`~743 ms`) fractional-interpolated delay line with smoothed delay-time slewing (`0.75×`, `0.50×`, or LFO-modulated `0.66×` beat), mode-specific feedback filtering, and `fastTanh` saturation.
7. **Pre-FX Master Overdrive (`DRV`):** High-shelf pre-emphasis, asymmetric waveshaping (`pre + 0.32*pre² - 0.09`), soft knee clamp (`+0.74 / -0.78`), post-LPF, and DC blocker.
8. **Stutter & Vinyl Tape Stop (`processStutterAndTapeStop`):** Shared `32,768`-sample circular capture buffer (`capBuf_`).
   * **STOP:** Exponentially brakes read pointer velocity to `0.0`, freezing playback; spins back up over `0.55 s` on release with crossfade back to live audio.
   * **STUT:** Locks a windowed micro-loop (128-sample fade edges) starting at `1/8 note`, auto-halving to `1/16` (`> 0.86 s`) and `1/32` (`> 1.72 s`).
9. **Wash-Out Riser Sweep (`processRiserSweep`):** 2-pole Topology-Preserving Transform (TPT) State-Variable High-Pass Filter sweeping `70 Hz → 2520 Hz` with rising resonance, layered with a key-locked rising octave sine and high-passed air noise. Releasing after `> 16%` triggers a pitch-swept (`153 Hz → 48 Hz`) sub-bass drop boom.
10. **Master Isolator EQ (`IsoEQ3`):** 2nd-order Linkwitz-Riley crossovers at `280 Hz` and `2,400 Hz` with an all-pass phase-alignment filter on the low band for flat summation, smoothed gain slewing, and true `-∞ dB` kill at `≤ 2%`.
11. **Speaker Protection & Master Limiter:** 1st-order `75 Hz` HPF (`HpFilter75`) → `MasterLimiter` (`0.5 ms` peak attack, `75 ms` release, `0.76` threshold, `fastTanh` soft ceiling, DC blocker) → `400 ms` boot anti-pop fade-in → quadratic volume taper.
12. **Telemetry Analyzer (`feedAnalyzer` / `snapshotVisualizer`):**
    * **16-Band Spectrum:** 16 TPT State-Variable Bandpass filters (`65 Hz` to `4,600 Hz`, $k = 0.50$) evaluated at 4× decimation (`11,025 Hz`) with spectral tilt compensation and asymmetric attack/decay smoothing.
    * **Oscilloscope:** 128-sample capture buffer scanned for a rising zero-crossing trigger and decimated to 32 signed 8-bit points (`-100..+100`).