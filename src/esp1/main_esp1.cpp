#include <Arduino.h>
#include <Preferences.h>
#include <driver/i2s.h>
#include <esp_timer.h>
#include "pins_esp1.h"
#include "protocol.h"
#include "dsp_common.h"
#include "tft_st7789.h"
#include "sequencer.h"
#include "sound_engine.h"
#include "display_hud.h"

TftST7789   tft;
SmartHud    hud;
Preferences prefs;
PacketParser<Msg2To1, 0x55, 0xAA> rxParser;

static CyberSequencer  seq;
static SoundEngineEsp1 engine;

static portMUX_TYPE    ctrlMux = portMUX_INITIALIZER_UNLOCKED;
static ControlSnapshot gCtrlShared;
static ControlSnapshot ctrl;

static volatile uint32_t gSeedReq     = 0;
static volatile uint32_t gMutReq      = 0;
static volatile uint8_t  gDropFireSeq = 0;

static volatile uint8_t gStep      = 0;
static volatile uint8_t gBar       = 0;
static volatile uint8_t gKickSeq   = 0;
static volatile uint8_t gRootMidi  = 45;
static volatile int8_t  gChordSemi = 0;
static volatile uint8_t gScaleId   = 0;
static volatile uint8_t gDnaIdx    = 0;

uint8_t  gDrv       = 0;
uint8_t  gResetSeq  = 0;
Msg2To1  e2         = {};
bool     e2Online   = false;
uint32_t lastE2Ms   = 0;
uint8_t  lastEvSeq  = 0;

// ---------------- NVS АВТОСОХРАНЕНИЕ ПАРАМЕТРОВ ESP #1 ----------------
struct SavedBrain {
    uint32_t magic;
    int16_t  bpm;
    int16_t  tens;
    int16_t  deja;
    int16_t  dens;
    int16_t  beat;
    int16_t  cut;
    int16_t  growl;
    int16_t  drumGain;
    int8_t   oct;
    uint8_t  genre;
};

constexpr uint32_t BRAIN_MAGIC = 0xCD010002u;
static bool     nvsLoaded     = false;
static uint8_t  nvsSavedGenre = 255;
static bool     nvsDirty      = false;
static uint32_t nvsLastModMs  = 0;

void loadBrainPrefs() {
    prefs.begin("cd_e1", false);
    SavedBrain sb = {};
    if (prefs.getBytes("st", &sb, sizeof(sb)) == sizeof(sb) && sb.magic == BRAIN_MAGIC) {
        ctrl.bpm      = constrain(sb.bpm,      60, 180);
        ctrl.tens     = constrain(sb.tens,     0, 100);
        ctrl.deja     = constrain(sb.deja,     0, 100);
        ctrl.dens     = constrain(sb.dens,     0, 100);
        ctrl.beat     = constrain(sb.beat,     0, 100);
        ctrl.cut      = constrain(sb.cut,      0, 100);
        ctrl.growl    = constrain(sb.growl,    0, 100);
        ctrl.drumGain = constrain(sb.drumGain, 20, 200);
        ctrl.oct      = constrain(sb.oct,     -1, 1);
        nvsSavedGenre = sb.genre;
        nvsLoaded = true;
    } else {
        ctrl.drumGain = 135;
    }
}

void saveBrainPrefs() {
    SavedBrain sb = {};
    sb.magic    = BRAIN_MAGIC;
    sb.bpm      = ctrl.bpm;
    sb.tens     = ctrl.tens;
    sb.deja     = ctrl.deja;
    sb.dens     = ctrl.dens;
    sb.beat     = ctrl.beat;
    sb.cut      = ctrl.cut;
    sb.growl    = ctrl.growl;
    sb.drumGain = ctrl.drumGain;
    sb.oct      = ctrl.oct;
    sb.genre    = ctrl.genre;
    prefs.putBytes("st", &sb, sizeof(sb));
    nvsDirty = false;
}

inline void markNvsDirty() {
    nvsDirty     = true;
    nvsLastModMs = millis();
}

inline void publishCtrl() {
    taskENTER_CRITICAL(&ctrlMux);
    gCtrlShared = ctrl;
    taskEXIT_CRITICAL(&ctrlMux);
}

inline void armSmartDrop() {
    ctrl.dropArmSeq++;
    publishCtrl();
}

// ---------------- ФОНОВЫЙ ОПРОС 7 ЭНКОДЕРОВ + УСКОРЕНИЕ ----------------
static const int8_t QUAD_LUT[16] = {
     0, -1,  1,  0,
     1,  0,  0, -1,
    -1,  0,  0,  1,
     0,  1, -1,  0
};

struct EncRuntime {
    const char* name;
    const char* cat;
    const char* hint;
    uint16_t    col;
    EncPinDef   def;
    volatile uint8_t lastAB;
    volatile int32_t acc;
    uint32_t    lastStepMs;
};

EncRuntime encs[7] = {
    {"BPM",   "01 BRAIN", "MASTER TEMPO",      COL_GREEN,  ENC_BPM,   3, 0, 0},
    {"TENS",  "01 BRAIN", "CHORD + DRAMA",     COL_GREEN,  ENC_TENS,  3, 0, 0},
    {"DEJA",  "01 BRAIN", "RIFF VARIATION",    COL_GREEN,  ENC_DEJA,  3, 0, 0},
    {"DENS",  "01 BRAIN", "PHRASE DENSITY",    COL_GREEN,  ENC_DENS,  3, 0, 0},
    {"BEAT",  "02 SOUND", "HYBRID DRUMS",      COL_CYAN,   ENC_BEAT,  3, 0, 0},
    {"CUT",   "02 SOUND", "MOOG FILTER",       COL_CYAN,   ENC_CUT,   3, 0, 0},
    {"GROWL", "02 SOUND", "BASS FOLD + SUB",   COL_ORANGE, ENC_GROWL, 3, 0, 0}
};

void pollEncodersCb(void*) {
    for (int i = 0; i < 7; i++) {
        uint8_t ab = (digitalRead(encs[i].def.pinA) ? 2 : 0) |
                     (digitalRead(encs[i].def.pinB) ? 1 : 0);
        uint8_t prev = encs[i].lastAB;
        if (ab != prev) {
            encs[i].acc += QUAD_LUT[(prev << 2) | ab] * encs[i].def.dir;
            encs[i].lastAB = ab;
        }
    }
}

int16_t consumeEncDelta(int idx, bool isBpm) {
    int32_t a = encs[idx].acc;
    int16_t steps = a / 2;
    if (steps == 0) return 0;
    encs[idx].acc = a - (steps * 2);

    uint32_t now = millis();
    uint32_t dt  = now - encs[idx].lastStepMs;
    encs[idx].lastStepMs = now;

    int16_t base = isBpm ? 1 : 2;
    int16_t mul  = (dt < 45) ? 3 : ((dt < 95) ? 2 : 1);
    int16_t maxD = isBpm ? 6 : 8;
    return constrain((int16_t)(steps * base * mul), (int16_t)-maxD, maxD);
}

uint16_t readMuxRaw() {
    uint16_t mask = 0;
    for (uint8_t ch = 0; ch < 16; ch++) {
        if (ch == MUX_UNUSED_CH) continue;
        digitalWrite(MUX_S0_PIN, (ch & 1) ? HIGH : LOW);
        digitalWrite(MUX_S1_PIN, (ch & 2) ? HIGH : LOW);
        digitalWrite(MUX_S2_PIN, (ch & 4) ? HIGH : LOW);
        digitalWrite(MUX_S3_PIN, (ch & 8) ? HIGH : LOW);
        delayMicroseconds(150);
        if (digitalRead(MUX_SIG_PIN) == LOW) mask |= (1 << ch);
    }
    return mask;
}

// ---------------- АУДИОЯДРО CORE 0 (I2S SLAVE TX) ----------------
void audioTaskEsp1(void*) {
    int16_t buf[256];
    uint32_t sampleCnt   = 0;
    uint32_t stepLen     = 5512;
    uint32_t lastSeed    = 0;
    uint32_t lastMut     = 0;
    uint8_t  lastDropArm = 0;
    uint8_t  pilotTog    = 0;

    seq.init();
    engine.init();

    ControlSnapshot c;
    taskENTER_CRITICAL(&ctrlMux);
    c = gCtrlShared;
    taskEXIT_CRITICAL(&ctrlMux);
    lastDropArm = c.dropArmSeq;

    StepTriggers tr = seq.advanceStep(c);
    engine.applyStep(tr, c, gKickSeq);
    gStep      = (seq.currentStep() + 15) & 15;
    gBar       = tr.macroBar;
    gRootMidi  = seq.rootMidi();
    gChordSemi = seq.chordSemi();
    gScaleId   = seq.scaleId();
    gDnaIdx    = seq.dnaIdx();
    stepLen    = seq.stepLengthSamples(c.bpm, c.genre, seq.currentStep());

    while (true) {
        taskENTER_CRITICAL(&ctrlMux);
        c = gCtrlShared;
        taskEXIT_CRITICAL(&ctrlMux);

        if (c.dropArmSeq != lastDropArm) {
            lastDropArm = c.dropArmSeq;
            seq.armAutoDrop();
        }

        uint32_t sReq = gSeedReq;
        if (sReq != lastSeed) {
            lastSeed = sReq;
            seq.reseedTrack();
            gRootMidi = seq.rootMidi();
            gDnaIdx   = seq.dnaIdx();
        }
        uint32_t mReq = gMutReq;
        if (mReq != lastMut) {
            lastMut = mReq;
            seq.mutateMelody();
            gDnaIdx = seq.dnaIdx();
        }

        for (int i = 0; i < 128; i++) {
            sampleCnt++;
            if (sampleCnt >= stepLen) {
                sampleCnt = 0;
                StepTriggers nextTr = seq.advanceStep(c);
                engine.applyStep(nextTr, c, gKickSeq);

                if (nextTr.dropImpact) {
                    gDropFireSeq = (uint8_t)(gDropFireSeq + 1);
                }

                gStep      = (seq.currentStep() + 15) & 15;
                gBar       = nextTr.macroBar;
                gRootMidi  = seq.rootMidi();
                gChordSemi = seq.chordSemi();
                gScaleId   = seq.scaleId();

                stepLen = seq.stepLengthSamples(c.bpm, c.genre, seq.currentStep());
            }

            float outL = 0.0f, outR = 0.0f;
            engine.renderSample(c, outL, outR);
            int16_t sL = (int16_t)(clampf(outL, -0.96f, 0.96f) * 26000.0f);
            int16_t sR = (int16_t)(clampf(outR, -0.96f, 0.96f) * 26000.0f);

            if (i == 0 && sL == 0 && sR == 0) {
                sL = (pilotTog ^= 1) ? 4 : -4;
            }
            buf[i * 2]     = sL;
            buf[i * 2 + 1] = sR;
        }

        size_t written = 0;
        i2s_write(I2S_NUM_0, buf, sizeof(buf), &written, pdMS_TO_TICKS(40));
    }
}

void setupI2SSlave() {
    i2s_config_t cfg = {};
    cfg.mode = (i2s_mode_t)(I2S_MODE_SLAVE | I2S_MODE_TX);
    cfg.sample_rate = (uint32_t)SAMPLE_RATE;
    cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    cfg.dma_buf_count = 8;
    cfg.dma_buf_len = 128;
    cfg.use_apll = false;
    cfg.tx_desc_auto_clear = true;

    i2s_pin_config_t pins = {};
    pins.bck_io_num   = I2S_BCK_PIN;
    pins.ws_io_num    = I2S_WS_PIN;
    pins.data_out_num = I2S_DOUT_PIN;
    pins.data_in_num  = I2S_PIN_NO_CHANGE;

    i2s_driver_install(I2S_NUM_0, &cfg, 0, NULL);
    i2s_set_pin(I2S_NUM_0, &pins);
    i2s_zero_dma_buffer(I2S_NUM_0);
    xTaskCreatePinnedToCore(audioTaskEsp1, "AudioE1", 8192, NULL, 5, NULL, 0);
}

void sendToEsp2() {
    Msg1To2 msg = {};
    msg.magic0    = 0xAA;
    msg.magic1    = 0x55;
    msg.bpm_x10   = (uint16_t)(ctrl.bpm * 10);
    msg.step      = gStep;
    msg.genre     = ctrl.genre;
    msg.mood      = ctrl.mood;
    msg.drv       = gDrv;
    msg.dkill     = ctrl.dkill;
    msg.kick_seq  = gKickSeq;
    msg.root_note = gRootMidi;
    msg.scale_id  = gScaleId;
    msg.reset_seq = gResetSeq;
    msg.crc       = calcCrc8((const uint8_t*)&msg, sizeof(msg) - 1);
    Serial1.write((const uint8_t*)&msg, sizeof(msg));
}

void resetDefaultsBothBoards() {
    static const int16_t GENRE_BPM[3] = {128, 112, 96};
    ctrl.bpm      = GENRE_BPM[ctrl.genre % 3];
    ctrl.tens     = 45;
    ctrl.deja     = 10;
    ctrl.dens     = 58;
    ctrl.beat     = 58;
    ctrl.cut      = 72;
    ctrl.growl    = 25;
    ctrl.drumGain = 135;
    ctrl.oct      = 0;
    publishCtrl();

    gResetSeq++;
    sendToEsp2();
    saveBrainPrefs();
    hud.showPopup("MEMORY", "RESET", "DEF", "SWEET-SPOT DEFAULTS", 100, COL_YELLOW);
}

void handleTapTempo(uint32_t tapTimestampMs) {
    static uint32_t lastTapMs = 0;
    static float    avgIntMs  = 500.0f;
    uint32_t dt = tapTimestampMs - lastTapMs;
    lastTapMs = tapTimestampMs;

    if (dt >= 310 && dt <= 1100) {
        avgIntMs = (fabsf((float)dt - avgIntMs) > 220.0f) ? (float)dt : (avgIntMs * 0.55f + (float)dt * 0.45f);
        ctrl.bpm = constrain((int16_t)(60000.0f / avgIntMs + 0.5f), 60, 180);
        publishCtrl();
        markNvsDirty();
        char vbuf[8];
        snprintf(vbuf, sizeof(vbuf), "%3d", ctrl.bpm);
        uint8_t pct = (uint8_t)(((ctrl.bpm - 60) * 100) / 120);
        hud.showPopup("01 BRAIN", "TAP BPM", vbuf, "SYNCED TO TAP", pct, COL_MAGENTA);
    } else {
        hud.showPopup("01 BRAIN", "TAP BPM", "WAIT", "TAP 1-2-3-4", 50, COL_MAGENTA);
    }
}

void showEsp2Popup(const Msg2To1& p) {
    char vbuf[8];
    snprintf(vbuf, sizeof(vbuf), "%3u%%", p.ev_val);

    switch (p.ev_id) {
        case EV2_TIMB:
            hud.showPopup("02 SOUND", "TIMBRE", vbuf, "WAVE MORPH", p.ev_val, COL_CYAN);
            break;
        case EV2_SHIM:
            hud.showPopup("03 WARP FX", "SHIMMER", vbuf,
                          (ctrl.dkill && p.ev_val >= 25) ? "CINEMA DRONE ACTIVE" : "OCTAVE SPACE",
                          p.ev_val, COL_CYAN);
            break;
        case EV2_ECHO:
            hud.showPopup("03 WARP FX", "ECHO", vbuf, "TEMPO DELAY", p.ev_val, COL_GREEN);
            break;
        case EV2_PUMP:
            hud.showPopup("03 WARP FX", "PUMP", vbuf, "KICK SIDECHAIN", p.ev_val, COL_YELLOW);
            break;
        case EV2_GHOST: {
            const char* sub = (p.ev_val == 0) ? "BYPASS OFF"
                            : ((p.ev_val <= 35) ? "TAPE WARBLE"
                            : ((p.ev_val <= 75) ? "8BIT BITCRUSH" : "CYBER RING GLITCH"));
            hud.showPopup("03 WARP FX", "GHOST", vbuf, sub, p.ev_val, COL_MAGENTA);
            break;
        }
        case EV2_SPACE: {
            static const char* SP_V[3] = {"BRT", "DRK", "DUB"};
            static const char* SP_S[3] = {"SHIMMER +12 +19", "DARK TECHNO HALL", "DUB TAPE DELAY"};
            uint8_t m = p.space_mode % 3;
            hud.showPopup("03 WARP FX", "SPACE", SP_V[m], SP_S[m], m * 50, COL_YELLOW);
            break;
        }
        case EV2_FXOFF:
            hud.showPopup("03 WARP FX", "FX KILL", p.fxoff ? "DRY" : "ON",
                          p.fxoff ? "RAW DRY DROP" : "FX BUS ACTIVE", p.fxoff ? 100 : 0, COL_ORANGE);
            break;
        case EV2_STUT:
            hud.showPopup("03 PUNCH FX", "STUTTER", p.ev_val ? "HOLD" : "DROP",
                          p.ev_val ? "BEAT REPEAT ROLL" : "AUTO-DROP ARMED", p.ev_val, COL_RED);
            break;
        case EV2_STOP:
            hud.showPopup("03 PUNCH FX", "STOP", p.ev_val ? "BRAK" : "DROP",
                          p.ev_val ? "VINYL TAPE STOP" : "AUTO-DROP ARMED", p.ev_val, COL_RED);
            break;
        case EV2_RISE:
            hud.showPopup("03 PUNCH FX", "RISER", p.ev_val ? "UP" : "DROP",
                          p.ev_val ? "WASH BUILD UP" : "AUTO-DROP ARMED", p.ev_val, COL_RED);
            break;
        case EV2_VOX: {
            const char* tag = (p.vox_tag[0] != '\0') ? p.vox_tag : "RADIO VOX";
            hud.showPopup("03 PUNCH FX", "VOX", p.ev_val ? "SEND" : "IDLE",
                          tag, p.ev_val, COL_RED);
            break;
        }
        case EV2_LOW:
            hud.showPopup("MASTER EQ", "EQ LOW", vbuf, "ISOLATOR 280HZ", p.ev_val, COL_ORANGE);
            break;
        case EV2_MID:
            hud.showPopup("MASTER EQ", "EQ MID", vbuf, "ISOLATOR MID", p.ev_val, COL_YELLOW);
            break;
        case EV2_HIGH:
            hud.showPopup("MASTER EQ", "EQ HIGH", vbuf, "ISOLATOR 2.4KHZ", p.ev_val, COL_CYAN);
            break;
        case EV2_VOL:
            hud.showPopup("MASTER", "VOLUME", vbuf, "OUTPUT LEVEL", p.ev_val, COL_GREEN);
            break;
        default:
            break;
    }
}

void setup() {
    delay(100);
    initDspTables();
    Serial.begin(115200);
    Serial.println("[ESP1] Boot V2.2 PRO");

    // 1. Экран запускается самым первым
    hud.begin(&tft);
    Serial.println("[ESP1] TFT OK");

    // 2. Память и органы управления
    loadBrainPrefs();

    pinMode(MUX_S0_PIN, OUTPUT);
    pinMode(MUX_S1_PIN, OUTPUT);
    pinMode(MUX_S2_PIN, OUTPUT);
    pinMode(MUX_S3_PIN, OUTPUT);
    pinMode(MUX_SIG_PIN, INPUT_PULLUP);

    for (int i = 0; i < 7; i++) {
        pinMode(encs[i].def.pinA, INPUT_PULLUP);
        pinMode(encs[i].def.pinB, INPUT_PULLUP);
        encs[i].lastAB = (digitalRead(encs[i].def.pinA) ? 2 : 0) |
                         (digitalRead(encs[i].def.pinB) ? 1 : 0);
    }

    esp_timer_handle_t encTimer;
    esp_timer_create_args_t tArgs = {};
    tArgs.callback = &pollEncodersCb;
    tArgs.name = "enc1";
    esp_timer_create(&tArgs, &encTimer);
    esp_timer_start_periodic(encTimer, 1000);

    // Штатный буфер UART1
    Serial1.begin(UART_BRIDGE_BAUD, SERIAL_8N1, UART_RX_PIN, UART_TX_PIN);

    publishCtrl();
    setupI2SSlave();
    Serial.println("[ESP1] Ready");
}

void loop() {
    static uint16_t stableMux = 0, candMux = 0;
    static uint8_t  candCnt = 0;
    static bool     muxInit = false;
    static uint32_t lastMuxMs = 0, lastTxMs = 0, lastUiMs = 0;
    static uint8_t  lastSentKick     = 0;
    static uint8_t  lastDropFireSeq  = 0;
    static uint32_t resetComboStartMs = 0;
    static bool     resetComboFired   = false;

    // TAP как Shift-кнопка (для TAP + BEAT и TAP + OCT+)
    static bool     tapShiftUsed = false;
    static uint32_t tapDownMs    = 0;

    // Таймеры удержания кнопок перформанса для умного Auto-Drop по отпусканию
    static uint32_t fillDownMs     = 0;
    static uint8_t  prevE2DropMask = 0;
    static uint32_t e2DropDownMs   = 0;

    // 1. Прием бинарных пакетов от ESP #2 + детектор отпускания RISE / STOP / STUT
    while (Serial1.available()) {
        Msg2To1 pkt;
        if (rxParser.feed((uint8_t)Serial1.read(), pkt)) {
            e2 = pkt;
            e2Online = true;
            lastE2Ms = millis();

            uint8_t dropMask = e2.btn_mask & (MASK_BTN_RISE | MASK_BTN_STOP | MASK_BTN_STUT);
            if (dropMask != 0 && prevE2DropMask == 0) {
                e2DropDownMs = lastE2Ms;
            } else if (dropMask == 0 && prevE2DropMask != 0) {
                if (lastE2Ms - e2DropDownMs >= 260) {
                    armSmartDrop();
                }
            }
            prevE2DropMask = dropMask;

            if (ctrl.timb != e2.timb || ctrl.shim != e2.shim) {
                ctrl.timb = e2.timb;
                ctrl.shim = e2.shim;
                publishCtrl();
            }
            if (e2.ev_seq != lastEvSeq && e2.ev_id != EV2_NONE) {
                lastEvSeq = e2.ev_seq;
                showEsp2Popup(e2);
            }
        }
    }
    if (e2Online && (millis() - lastE2Ms > 1200)) {
        e2Online       = false;
        e2.i2s_ok      = 0;
        e2.vu_peak     = 0;
        prevE2DropMask = 0;
    }

    // 2. Опрос 7 энкодеров ESP #1 (+ TAP + BEAT = Громкость ударных)
    bool tapHeldNow = muxInit && ((stableMux & (1 << MUX_BTN_TAP)) != 0);
    int16_t* targets[7] = {&ctrl.bpm, &ctrl.tens, &ctrl.deja, &ctrl.dens, &ctrl.beat, &ctrl.cut, &ctrl.growl};
    int16_t  mins[7]    = {60,  0,   0,   0,   0,   0,   0};
    int16_t  maxs[7]    = {180, 100, 100, 100, 100, 100, 100};
    bool ctrlDirty = false;

    for (int i = 0; i < 7; i++) {
        int16_t d = consumeEncDelta(i, i == 0);
        if (d == 0) continue;

        // Зажатый TAP + кручение BEAT -> громкость ударных (20..200%)
        if (i == 4 && tapHeldNow) {
            tapShiftUsed = true;
            int16_t nv = constrain((int16_t)(ctrl.drumGain + d * 2), 20, 200);
            if (nv != ctrl.drumGain) {
                ctrl.drumGain = nv;
                ctrlDirty = true;
                markNvsDirty();

                char vbuf[8];
                snprintf(vbuf, sizeof(vbuf), "%3d%%", nv);
                const char* sub = (nv < 85) ? "SOFT DRUMS"
                                : ((nv <= 145) ? "BALANCED PUNCH" : "CLUB DRUM BOOST");
                uint8_t pct = (uint8_t)(((nv - 20) * 100) / 180);
                hud.showPopup("02 SOUND", "DRM VOL", vbuf, sub, pct, COL_ORANGE);
            }
            continue;
        }

        int16_t nv = constrain((int16_t)(*targets[i] + d), mins[i], maxs[i]);
        if (nv != *targets[i]) {
            *targets[i] = nv;
            ctrlDirty = true;
            markNvsDirty();

            char vbuf[8];
            const char* sub = encs[i].hint;
            if (i == 0) {
                snprintf(vbuf, sizeof(vbuf), "%3d", nv);
            } else {
                snprintf(vbuf, sizeof(vbuf), "%3d%%", nv);
                if (i == 2) {
                    sub = (nv <= 15) ? "LOCKED RIFF" : ((nv <= 65) ? "SOFT VARIATION" : "POLYRHYTHM LOOP");
                }
            }
            uint8_t pct = (uint8_t)(((nv - mins[i]) * 100) / (maxs[i] - mins[i]));
            hud.showPopup(encs[i].cat, encs[i].name, vbuf, sub, pct, encs[i].col);
        }
    }
    if (ctrlDirty) publishCtrl();

    // 3. Опрос мультиплексора CD74HC4067
    if (millis() - lastMuxMs >= 8) {
        lastMuxMs = millis();
        uint16_t cur = readMuxRaw();

        auto applyToggles = [&](uint16_t m, bool showPopups) {
            uint8_t newGenre = (m & (1 << MUX_TOG_GENRE1)) ? 0 : ((m & (1 << MUX_TOG_GENRE2)) ? 2 : 1);
            if (showPopups && newGenre != ctrl.genre) {
                static const int16_t  GENRE_BPM[3] = {128, 112, 96};
                static const char*    GENRE_TTL[3] = {"TECHNO", "SYNTH", "CYBER"};
                static const char*    GENRE_SUB[3] = {"909 + PHRYGIAN", "LINNDRUM 80S", "808 + ACID 303"};
                static const uint16_t GENRE_COL[3] = {COL_ORANGE, COL_MAGENTA, COL_CYAN};
                ctrl.bpm = GENRE_BPM[newGenre];
                markNvsDirty();
                char bStr[8]; snprintf(bStr, sizeof(bStr), "%3d", ctrl.bpm);
                hud.showPopup("01 BRAIN", GENRE_TTL[newGenre], bStr, GENRE_SUB[newGenre],
                              (uint8_t)(((ctrl.bpm - 60) * 100) / 120), GENRE_COL[newGenre]);
            }
            ctrl.genre = newGenre;

            uint8_t newEng = (m & (1 << MUX_TOG_ENG1)) ? 0 : ((m & (1 << MUX_TOG_ENG2)) ? 2 : 1);
            if (showPopups && newEng != ctrl.eng) {
                static const char* E_V[3] = {"SAW", "PLS", "FM"};
                static const char* E_S[3] = {"3X SUPERSAW LEAD", "JUNO PWM + FIFTH", "GLASS DX7 BELL"};
                hud.showPopup("02 SOUND", "ENGINE", E_V[newEng], E_S[newEng], newEng * 50, COL_CYAN);
            }
            ctrl.eng = newEng;

            bool rawMood  = (m & (1 << MUX_TOG_MOOD))  != 0;
            bool rawDrv   = (m & (1 << MUX_TOG_DRV))   != 0;
            bool rawDkill = (m & (1 << MUX_TOG_DKILL)) != 0;
            uint8_t nMood  = TOG_MOOD_INV  ? !rawMood  : rawMood;
            uint8_t nDrv   = TOG_DRV_INV   ? !rawDrv   : rawDrv;
            uint8_t nDkill = TOG_DKILL_INV ? !rawDkill : rawDkill;

            if (showPopups && nMood != ctrl.mood) {
                hud.showPopup("01 BRAIN", "MOOD", nMood ? "BRT" : "DRK",
                              nMood ? "BRIGHT HARMONY" : "DARK HARMONY", nMood ? 100 : 0, COL_YELLOW);
            }
            if (showPopups && nDrv != gDrv) {
                hud.showPopup("MASTER", "DRIVE", nDrv ? "ON" : "OFF",
                              nDrv ? "PRE-FX OVERDRIVE" : "CLEAN HEADROOM", nDrv ? 100 : 0, COL_RED);
            }
            if (showPopups && nDkill != ctrl.dkill) {
                bool wasDrone = (ctrl.dkill != 0 && ctrl.shim >= 25);
                bool droneOn  = (nDkill != 0 && ctrl.shim >= 25);
                if (wasDrone && !nDkill) {
                    // Выход из эмбиент-дрона обратно в трек -> кинематографичный дроп!
                    ctrl.dropArmSeq++;
                }
                hud.showPopup("02 SOUND", droneOn ? "DRONE" : "DRUMS",
                              nDkill ? (droneOn ? "EVOL" : "MUTE") : "DROP",
                              droneOn ? "CINEMA PAD DRONE" : (nDkill ? "NO DRUMS BREAK" : "BEAT RETURN"),
                              nDkill ? 0 : 100, droneOn ? COL_CYAN : COL_ORANGE);
            }

            ctrl.mood     = nMood;
            gDrv          = nDrv;
            ctrl.dkill    = nDkill;
            ctrl.arpHold  = (m & (1 << MUX_BTN_ARP))  != 0;
            ctrl.soloHold = (m & (1 << MUX_BTN_SOLO)) != 0;
            ctrl.fillHold = (m & (1 << MUX_BTN_FILL)) != 0;
        };

        if (!muxInit) {
            stableMux = candMux = cur;
            muxInit = true;
            applyToggles(cur, false);
            if (!nvsLoaded || nvsSavedGenre != ctrl.genre) {
                static const int16_t GENRE_BPM[3] = {128, 112, 96};
                ctrl.bpm = GENRE_BPM[ctrl.genre];
            }
            publishCtrl();
        } else if (cur == candMux) {
            if (candCnt < 3) candCnt++;
            if (candCnt == 3 && cur != stableMux) {
                uint16_t diff = cur ^ stableMux;
                stableMux = cur;
                applyToggles(cur, true);

                auto hitDown = [&](uint8_t ch) { return (diff & (1 << ch)) && (cur & (1 << ch)); };
                auto hitUp   = [&](uint8_t ch) { return (diff & (1 << ch)) && !(cur & (1 << ch)); };

                if (hitDown(MUX_BTN_SEED)) {
                    gSeedReq = gSeedReq + 1;
                    uint8_t nextDna = (gDnaIdx + 1) & 7;
                    hud.showPopup("01 BRAIN", "SEED", "NEW", dnaArchetypeName(nextDna), 100, COL_MAGENTA);
                }
                if (hitDown(MUX_BTN_MUT)) {
                    gMutReq = gMutReq + 1;
                    uint8_t nextDna = (gDnaIdx + 1) & 7;
                    char dStr[8]; snprintf(dStr, sizeof(dStr), "D%u/8", nextDna + 1);
                    hud.showPopup("01 BRAIN", "DNA RIFF", dStr, dnaArchetypeName(nextDna),
                                  (uint8_t)(((nextDna + 1) * 100) / 8), COL_MAGENTA);
                }

                // TAP нажатие / Shift-комбинации (TAP + OCT+, TAP + BEAT) / Tap Tempo на отпускании
                bool tapHeld   = (cur & (1 << MUX_BTN_TAP)) != 0;
                bool octUpHeld = (cur & (1 << MUX_BTN_OCT_UP)) != 0;

                if (hitDown(MUX_BTN_TAP)) {
                    tapDownMs    = millis();
                    tapShiftUsed = false;
                }

                bool viewCombo = (hitDown(MUX_BTN_OCT_UP) && tapHeld) ||
                                 (hitDown(MUX_BTN_TAP) && octUpHeld);

                if (viewCombo) {
                    tapShiftUsed = true;
                    uint8_t vm = hud.cycleViewMode();
                    static const char* VM_V[3] = {"1/3", "2/3", "3/3"};
                    static const char* VM_S[3] = {"SYNTH COCKPIT", "16-BAND SPECTRUM", "CYBER OSCILLOSCOPE"};
                    hud.showPopup("DISPLAY", "VIEW", VM_V[vm], VM_S[vm], (uint8_t)(vm * 50), COL_CYAN, 900);
                } else {
                    if (hitDown(MUX_BTN_OCT_UP)) {
                        if (ctrl.oct < 1) { ctrl.oct++; markNvsDirty(); }
                        char vbuf[8]; snprintf(vbuf, sizeof(vbuf), "%+d", ctrl.oct);
                        hud.showPopup("02 SOUND", "OCTAVE", vbuf, "MELODY SHIFT",
                                      (uint8_t)((ctrl.oct + 1) * 50), COL_CYAN);
                    }
                }

                if (hitUp(MUX_BTN_TAP)) {
                    if (!tapShiftUsed && (millis() - tapDownMs < 700)) {
                        handleTapTempo(tapDownMs);
                    }
                }

                if (diff & (1 << MUX_BTN_ARP)) {
                    hud.showPopup("01 BRAIN", "ARP", ctrl.arpHold ? "HOLD" : "OFF",
                                  "CHORD ARPEGGIO", ctrl.arpHold ? 100 : 0, COL_MAGENTA);
                }
                if (diff & (1 << MUX_BTN_SOLO)) {
                    hud.showPopup("02 SOUND", "SOLO", ctrl.soloHold ? "BEAT" : "FULL",
                                  "DRUMS ONLY BREAK", ctrl.soloHold ? 100 : 0, COL_CYAN);
                }
                if (diff & (1 << MUX_BTN_FILL)) {
                    if (ctrl.fillHold) {
                        fillDownMs = millis();
                    } else if (millis() - fillDownMs >= 260) {
                        ctrl.dropArmSeq++;
                    }
                    hud.showPopup("02 SOUND", "FILL", ctrl.fillHold ? "ROLL" : "DROP",
                                  ctrl.fillHold ? "DRUM TRANSITION" : "AUTO-DROP ARMED",
                                  ctrl.fillHold ? 100 : 0, COL_ORANGE);
                }
                if (hitDown(MUX_BTN_OCT_DN)) {
                    if (ctrl.oct > -1) { ctrl.oct--; markNvsDirty(); }
                    char vbuf[8]; snprintf(vbuf, sizeof(vbuf), "%+d", ctrl.oct);
                    hud.showPopup("02 SOUND", "OCTAVE", vbuf, "MELODY SHIFT",
                                  (uint8_t)((ctrl.oct + 1) * 50), COL_CYAN);
                }

                publishCtrl();
                sendToEsp2();
            }
        } else {
            candMux = cur;
            candCnt = 0;
        }

        // Комбинация сброса в дефолты: удерживать SEED + MUT 1.2 сек
        bool comboHeld = (stableMux & (1 << MUX_BTN_SEED)) && (stableMux & (1 << MUX_BTN_MUT));
        if (comboHeld) {
            if (resetComboStartMs == 0) resetComboStartMs = millis();
            if (!resetComboFired && (millis() - resetComboStartMs >= 1200)) {
                resetComboFired = true;
                resetDefaultsBothBoards();
            }
        } else {
            resetComboStartMs = 0;
            resetComboFired   = false;
        }
    }

    // 4. Фоновое автосохранение в NVS
    if (nvsDirty && (millis() - nvsLastModMs >= 4500)) {
        saveBrainPrefs();
    }

    // 5. Синхра на ESP #2
    uint8_t curKick = gKickSeq;
    if (curKick != lastSentKick || (millis() - lastTxMs >= 10)) {
        lastSentKick = curKick;
        lastTxMs = millis();
        sendToEsp2();
    }

    // 6. Неоновая вспышка HUD Strobe ровно на ударе Auto-Drop
    uint8_t curDrop = gDropFireSeq;
    if (curDrop != lastDropFireSeq) {
        lastDropFireSeq = curDrop;
        static const uint16_t G_COL[3] = {COL_ORANGE, COL_MAGENTA, COL_CYAN};
        hud.triggerDropStrobe(G_COL[ctrl.genre % 3]);
    }
    hud.tickStrobe();

    // 7. Обновление Smart HUD (Кокпит / Спектр 16 / Осциллограф)
    hud.updateStep(gStep, ctrl);
    if (millis() - lastUiMs >= 40) {
        lastUiMs = millis();
        hud.updateTopBar(ctrl, gRootMidi, gChordSemi, gBar, e2Online, (e2.i2s_ok != 0));
        hud.tickViewport(ctrl, gDrv, e2);
        hud.updateBottomStrip(e2);
    }
    delay(1);
}