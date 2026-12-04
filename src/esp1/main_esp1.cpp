#include <Arduino.h>
#include <Preferences.h>
#include <driver/i2s.h>
#include <esp_timer.h>
#include <esp_system.h>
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
uint8_t  gVoxGain   = 100; // 40..220%, цикличный шаг по TAP + VOX
uint8_t  gResetSeq  = 0;
Msg2To1  e2         = {};
bool     e2Online   = false;
uint32_t lastE2Ms   = 0;
uint8_t  lastEvSeq  = 0;

// 10 классических темпов для зажатого TAP + кручение BPM
static constexpr uint8_t NUM_CLASSIC_BPMS = 10;
static const int16_t CLASSIC_BPMS[NUM_CLASSIC_BPMS] = {
    75, 85, 92, 100, 110, 118, 124, 128, 136, 145
};
static const char* CLASSIC_BPM_HINT[NUM_CLASSIC_BPMS] = {
    "AMBIENT / CHILL",
    "LO-FI / TRIP-HOP",
    "DOWNTEMPO GROOVE",
    "CYBERPUNK MID",
    "SYNTHWAVE 80S",
    "DEEP / ETHNO HOUSE",
    "TECH HOUSE GROOVE",
    "CLASSIC TECHNO",
    "PEAK ACID RAVE",
    "HARD / INDUSTRIAL"
};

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
    int16_t  bassGain;
    int16_t  leadGain;
    int16_t  chordGain;
    int16_t  respGain;
    int16_t  droneGain;
    int8_t   oct;
    uint8_t  genre;
    uint8_t  flavor;
    uint8_t  voxGain;
};

constexpr uint32_t BRAIN_MAGIC = 0xCD010006u;
static bool     nvsLoaded     = false;
static uint8_t  nvsSavedGenre = 255;
static bool     nvsDirty      = false;
static uint32_t nvsLastModMs  = 0;

void loadBrainPrefs() {
    prefs.begin("cd_e1", false);
    SavedBrain sb = {};
    if (prefs.getBytes("st", &sb, sizeof(sb)) == sizeof(sb) && sb.magic == BRAIN_MAGIC) {
        ctrl.bpm       = constrain(sb.bpm,       60, 180);
        ctrl.tens      = constrain(sb.tens,      0, 100);
        ctrl.deja      = constrain(sb.deja,      0, 100);
        ctrl.dens      = constrain(sb.dens,      0, 100);
        ctrl.beat      = constrain(sb.beat,      0, 100);
        ctrl.cut       = constrain(sb.cut,       0, 100);
        ctrl.growl     = constrain(sb.growl,     0, 100);
        ctrl.drumGain  = constrain(sb.drumGain,  0, 200);
        ctrl.bassGain  = constrain(sb.bassGain,  0, 200);
        ctrl.leadGain  = constrain(sb.leadGain,  0, 200);
        ctrl.chordGain = constrain(sb.chordGain, 0, 200);
        ctrl.respGain  = constrain(sb.respGain,  0, 200);
        ctrl.droneGain = constrain(sb.droneGain, 0, 200);
        ctrl.oct       = constrain(sb.oct,      -1, 1);
        ctrl.flavor    = (sb.flavor < 3) ? sb.flavor : 0;
        gVoxGain       = (sb.voxGain >= 40 && sb.voxGain <= 220) ? sb.voxGain : 100;
        nvsSavedGenre  = sb.genre;
        nvsLoaded      = true;
    } else {
        ctrl.drumGain  = 135;
        ctrl.bassGain  = 100;
        ctrl.leadGain  = 100;
        ctrl.chordGain = 100;
        ctrl.respGain  = 100;
        ctrl.droneGain = 100;
        ctrl.flavor    = 0;
        gVoxGain       = 100;
    }
}

void saveBrainPrefs() {
    SavedBrain sb = {};
    sb.magic     = BRAIN_MAGIC;
    sb.bpm       = ctrl.bpm;
    sb.tens      = ctrl.tens;
    sb.deja      = ctrl.deja;
    sb.dens      = ctrl.dens;
    sb.beat      = ctrl.beat;
    sb.cut       = ctrl.cut;
    sb.growl     = ctrl.growl;
    sb.drumGain  = ctrl.drumGain;
    sb.bassGain  = ctrl.bassGain;
    sb.leadGain  = ctrl.leadGain;
    sb.chordGain = ctrl.chordGain;
    sb.respGain  = ctrl.respGain;
    sb.droneGain = ctrl.droneGain;
    sb.oct       = ctrl.oct;
    sb.genre     = ctrl.genre;
    sb.flavor    = ctrl.flavor;
    sb.voxGain   = gVoxGain;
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
    msg.vox_gain  = gVoxGain;
    msg.crc       = calcCrc8((const uint8_t*)&msg, sizeof(msg) - 1);
    Serial1.write((const uint8_t*)&msg, sizeof(msg));
}

void resetDefaultsBothBoards() {
    static const int16_t GENRE_BPM[3] = {128, 112, 96};
    ctrl.bpm       = GENRE_BPM[ctrl.genre % 3];
    ctrl.tens      = 45;
    ctrl.deja      = 10;
    ctrl.dens      = 58;
    ctrl.beat      = 58;
    ctrl.cut       = 72;
    ctrl.growl     = 25;
    ctrl.drumGain  = 135;
    ctrl.bassGain  = 100;
    ctrl.leadGain  = 100;
    ctrl.chordGain = 100;
    ctrl.respGain  = 100;
    ctrl.droneGain = 100;
    ctrl.oct       = 0;
    ctrl.flavor    = 0;
    gVoxGain       = 100;
    publishCtrl();

    gResetSeq++;
    sendToEsp2();
    saveBrainPrefs();
    hud.showPopup("MEMORY", "RESET", "DEF", "ALL MIX + DEFAULTS", 100, COL_YELLOW);
}

void showEsp2Popup(const Msg2To1& p) {
    char vbuf[8];
    snprintf(vbuf, sizeof(vbuf), "%3u%%", p.ev_val);

    switch (p.ev_id) {
        case EV2_TIMB: {
            const char* sub = "SAW DETUNE";
            if (ctrl.eng == 1) {
                sub = (p.ev_val < 30) ? "TB-303 ACID"
                    : ((p.ev_val < 70) ? "ACID + HARD SYNC" : "CYBER HARD SYNC");
            } else if (ctrl.eng == 2) {
                sub = (p.ev_val < 30) ? "WOODEN PLUCK"
                    : ((p.ev_val < 70) ? "ANALOG PLUCK" : "CRYSTAL PLUCK");
            }
            hud.showPopup("02 SOUND", "TIMBRE", vbuf, sub, p.ev_val, COL_CYAN);
            break;
        }
        case EV2_SHIM:
            hud.showPopup("03 WARP FX", "SHIMMER", vbuf,
                          (ctrl.dkill && p.ev_val >= 25) ? "AUTO DRONE ACTIVE" : "HALL +12 SPACE",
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
        case EV2_SPACE:
            break;
        case EV2_FXOFF:
            hud.showPopup("03 WARP FX", "FX KILL", p.fxoff ? "FADE" : "ON",
                          p.fxoff ? "2.5S DRY FADE (EQ ON)" : "2.5S FX RETURN",
                          p.fxoff ? 100 : 0, COL_ORANGE);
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
    delay(350);
    initDspTables();
    Serial.begin(115200);
    Serial.printf("[ESP1] Boot V3.4 MIXER | rst=%d\n", (int)esp_reset_reason());

    pinMode(UART_RX_PIN, INPUT_PULLUP);
    Serial1.begin(UART_BRIDGE_BAUD, SERIAL_8N1, UART_RX_PIN, UART_TX_PIN);
    while (Serial1.available()) Serial1.read();
    rxParser.reset();

    hud.begin(&tft);
    Serial.println("[ESP1] TFT OK");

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

    publishCtrl();
    setupI2SSlave();
    Serial.println("[ESP1] Ready");
}

void loop() {
    static uint16_t stableMux = 0, candMux = 0;
    static uint8_t  candCnt = 0;
    static bool     muxInit = false;
    static uint32_t lastMuxMs = 0, lastTxMs = 0, lastUiMs = 0;
    static uint32_t lastUartRecoverMs = 0;
    static uint32_t lastPresetBpmMs   = 0;
    static uint8_t  lastSentKick      = 0;
    static uint8_t  lastDropFireSeq   = 0;
    static uint32_t resetComboStartMs = 0;
    static bool     resetComboFired   = false;

    static bool     spaceInit    = false;
    static uint8_t  lastRawSpace = 0;

    // Цикличный шаг громкости голоса VOX (40% -> 220% -> 40%) по TAP + VOX
    static bool     prevVoxDown  = false;
    static int8_t   voxGainDir   = 1;

    static uint32_t fillDownMs     = 0;
    static uint8_t  prevE2DropMask = 0;
    static uint32_t e2DropDownMs   = 0;

    bool tapHeldNow = muxInit && ((stableMux & (1 << MUX_BTN_TAP)) != 0);

    // 1. Прием бинарных пакетов от ESP #2 + SPACE + TAP+VOX + Auto-Drop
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

            bool ctrlChanged = false;
            if (ctrl.timb != e2.timb || ctrl.shim != e2.shim) {
                ctrl.timb = e2.timb;
                ctrl.shim = e2.shim;
                ctrlChanged = true;
            }

            uint8_t rawSp = e2.space_mode % 3;
            if (!spaceInit) {
                lastRawSpace  = rawSp;
                ctrl.arpStyle = rawSp;
                spaceInit     = true;
                ctrlChanged   = true;
            } else if (rawSp != lastRawSpace) {
                lastRawSpace = rawSp;
                if (tapHeldNow) {
                    ctrl.flavor = rawSp;
                    ctrlChanged = true;
                    markNvsDirty();

                    static const char*    FL_V[3] = {"STD", "ETH", "BRN"};
                    static const char*    FL_S[3] = {"STANDARD HARMONY", "ETHNO PENTATONIC", "STRICT BOURDON"};
                    static const uint16_t FL_C[3] = {COL_YELLOW, COL_CYAN, COL_ORANGE};
                    hud.showPopup("01 BRAIN", "FLAVOR", FL_V[rawSp], FL_S[rawSp], rawSp * 50, FL_C[rawSp]);
                } else {
                    ctrl.arpStyle = rawSp;
                    ctrlChanged   = true;

                    static const char* AR_V[3] = {"MEL", "POL", "TRM"};
                    static const char* AR_S[3] = {"GENRE MELODIC ARP", "3-STEP POLYRHYTHM", "16TH TREMOLO TRILL"};
                    hud.showPopup("01 BRAIN", "ARP MODE", AR_V[rawSp], AR_S[rawSp], rawSp * 50, COL_MAGENTA);
                }
            }

            if (ctrlChanged) publishCtrl();

            // Зажатый TAP + нажатие VOX -> цикличная громкость голоса 40% <-> 220% (шаг 20%)
            bool voxDownNow = (e2.btn_mask & MASK_BTN_VOX) != 0;
            bool suppressVoxPopup = false;
            if (voxDownNow && !prevVoxDown && tapHeldNow) {
                int16_t ng = (int16_t)gVoxGain + (int16_t)voxGainDir * 20;
                if (ng >= 220) {
                    ng = 220;
                    voxGainDir = -1;
                } else if (ng <= 40) {
                    ng = 40;
                    voxGainDir = 1;
                }
                gVoxGain = (uint8_t)ng;
                markNvsDirty();
                sendToEsp2();
                suppressVoxPopup = true;

                char vbuf[8];
                snprintf(vbuf, sizeof(vbuf), "%3u%%", gVoxGain);
                uint8_t pct = (uint8_t)(((uint16_t)(gVoxGain - 40) * 100) / 180);
                const char* sub = (voxGainDir > 0) ? "CYCLE UP 40-220%" : "CYCLE DN 220-40%";
                hud.showPopup("MIXER", "VOX GAIN", vbuf, sub, pct, COL_RED);
            }
            prevVoxDown = voxDownNow;

            if (e2.ev_seq != lastEvSeq && e2.ev_id != EV2_NONE) {
                lastEvSeq = e2.ev_seq;
                if (!suppressVoxPopup && !(tapHeldNow && e2.ev_id == EV2_VOX)) {
                    showEsp2Popup(e2);
                }
            }
        }
    }
    if (e2Online && (millis() - lastE2Ms > 1200)) {
        e2Online       = false;
        e2.i2s_ok      = 0;
        e2.vu_peak     = 0;
        prevE2DropMask = 0;
        prevVoxDown    = false;
    }
    if (!e2Online && (millis() - lastUartRecoverMs >= 1500)) {
        lastUartRecoverMs = millis();
        rxParser.reset();
        Serial1.end();
        delay(5);
        pinMode(UART_RX_PIN, INPUT_PULLUP);
        Serial1.begin(UART_BRIDGE_BAUD, SERIAL_8N1, UART_RX_PIN, UART_TX_PIN);
        while (Serial1.available()) Serial1.read();
    }

    // 2. Опрос 7 энкодеров ESP #1 (+ TAP + энкодер = 10 темпов и микшер всех 6 дорожек)
    int16_t* targets[7] = {&ctrl.bpm, &ctrl.tens, &ctrl.deja, &ctrl.dens, &ctrl.beat, &ctrl.cut, &ctrl.growl};
    int16_t  mins[7]    = {60,  0,   0,   0,   0,   0,   0};
    int16_t  maxs[7]    = {180, 100, 100, 100, 100, 100, 100};
    bool ctrlDirty = false;

    auto adjustTrackGain = [&](int16_t& gainDst, int16_t delta, const char* title,
                               const char* sMute, const char* sLow, const char* sMid, const char* sHigh,
                               uint16_t col) {
        int16_t nv = constrain((int16_t)(gainDst + delta * 2), 0, 200);
        if (nv != gainDst) {
            gainDst   = nv;
            ctrlDirty = true;
            markNvsDirty();

            char vbuf[8];
            snprintf(vbuf, sizeof(vbuf), "%3d%%", nv);
            const char* sub = (nv == 0) ? sMute : ((nv < 75) ? sLow : ((nv <= 135) ? sMid : sHigh));
            uint8_t pct = (uint8_t)(nv / 2);
            hud.showPopup("MIXER", title, vbuf, sub, pct, col);
        }
    };

    for (int i = 0; i < 7; i++) {
        int16_t d = consumeEncDelta(i, i == 0);
        if (d == 0) continue;

        if (tapHeldNow) {
            if (i == 0) {
                // TAP + BPM -> 10 классических темпов
                uint32_t now = millis();
                if (now - lastPresetBpmMs < 90) continue;
                lastPresetBpmMs = now;

                int8_t pick = 0;
                if (d > 0) {
                    pick = NUM_CLASSIC_BPMS - 1;
                    for (int8_t k = 0; k < NUM_CLASSIC_BPMS; k++) {
                        if (CLASSIC_BPMS[k] > ctrl.bpm) { pick = k; break; }
                    }
                } else {
                    pick = 0;
                    for (int8_t k = NUM_CLASSIC_BPMS - 1; k >= 0; k--) {
                        if (CLASSIC_BPMS[k] < ctrl.bpm) { pick = k; break; }
                    }
                }

                ctrl.bpm  = CLASSIC_BPMS[pick];
                ctrlDirty = true;
                markNvsDirty();

                char vbuf[8];
                snprintf(vbuf, sizeof(vbuf), "%3d", ctrl.bpm);
                uint8_t pct = (uint8_t)(((uint16_t)pick * 100) / (NUM_CLASSIC_BPMS - 1));
                hud.showPopup("01 BRAIN", "BPM PRESET", vbuf, CLASSIC_BPM_HINT[pick], pct, COL_MAGENTA);
            } else if (i == 1) {
                // TAP + TENS -> громкость аккордовых стабов (0..200%)
                adjustTrackGain(ctrl.chordGain, d, "CHD VOL",
                                "CHORDS MUTED", "SOFT CHORDS", "BALANCED CHORDS", "FULL CHORD BOOST", COL_CYAN);
            } else if (i == 2) {
                // TAP + DEJA -> громкость авто-дрона (0..200%)
                adjustTrackGain(ctrl.droneGain, d, "DRN VOL",
                                "DRONE MUTED", "SOFT DRONE", "BALANCED DRONE", "DEEP DRONE BOOST", COL_MAGENTA);
            } else if (i == 3) {
                // TAP + DENS -> громкость 2-го голоса Call & Response (0..200%)
                adjustTrackGain(ctrl.respGain, d, "RSP VOL",
                                "RESP MUTED", "SOFT RESPONSE", "BALANCED RESPONSE", "LOUD RESPONSE", COL_GREEN);
            } else if (i == 4) {
                // TAP + BEAT -> громкость ударных (0..200%)
                adjustTrackGain(ctrl.drumGain, d, "DRM VOL",
                                "DRUMS MUTED", "SOFT DRUMS", "BALANCED PUNCH", "CLUB DRUM BOOST", COL_ORANGE);
            } else if (i == 5) {
                // TAP + CUT -> громкость основной мелодии / лида (0..200%)
                adjustTrackGain(ctrl.leadGain, d, "LED VOL",
                                "LEAD MUTED", "SOFT LEAD", "BALANCED LEAD", "FRONT LEAD BOOST", COL_YELLOW);
            } else if (i == 6) {
                // TAP + GROWL -> громкость басовой дорожки (0..200%)
                adjustTrackGain(ctrl.bassGain, d, "BAS VOL",
                                "BASS MUTED", "SOFT BASS", "BALANCED BASS", "HEAVY SUB BOOST", COL_ORANGE);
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
                static const char* E_V[3] = {"SAW", "ACD", "PLK"};
                static const char* E_S[3] = {"3X SUPERSAW LEAD", "ACID 303 + SYNC", "CLEAN MELODIC PLUCK"};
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
                hud.showPopup("01 BRAIN", "MOOD", nMood ? "MYS" : "DRK",
                              nMood ? "MYSTIC / ACID MODAL" : "DARK MINOR HARMONY",
                              nMood ? 100 : 0, COL_YELLOW);
            }
            if (showPopups && nDrv != gDrv) {
                hud.showPopup("MASTER", "DRIVE", nDrv ? "ON" : "OFF",
                              nDrv ? "PRE-FX OVERDRIVE" : "CLEAN HEADROOM", nDrv ? 100 : 0, COL_RED);
            }
            if (showPopups && nDkill != ctrl.dkill) {
                bool wasDrone = (ctrl.dkill != 0 && ctrl.shim >= 25);
                bool droneOn  = (nDkill != 0 && ctrl.shim >= 25);
                if (wasDrone && !nDkill) {
                    ctrl.dropArmSeq++;
                }
                const char* droneSub = (ctrl.eng == 1) ? "ANALOG BRASS DRONE"
                                     : ((ctrl.eng == 2) ? "GLASS AIR DRONE" : "CINEMA PAD DRONE");
                hud.showPopup("02 SOUND", droneOn ? "DRONE" : "DRUMS",
                              nDkill ? (droneOn ? "EVOL" : "MUTE") : "DROP",
                              droneOn ? droneSub : (nDkill ? "NO DRUMS BREAK" : "BEAT RETURN"),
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

                bool tapHeld   = (cur & (1 << MUX_BTN_TAP)) != 0;
                bool octUpHeld = (cur & (1 << MUX_BTN_OCT_UP)) != 0;
                bool viewCombo = (hitDown(MUX_BTN_OCT_UP) && tapHeld) ||
                                 (hitDown(MUX_BTN_TAP) && octUpHeld);

                if (viewCombo) {
                    uint8_t vm = hud.cycleViewMode();
                    static const char* VM_V[3] = {"1/3", "2/3", "3/3"};
                    static const char* VM_S[3] = {"SYNTH COCKPIT", "16-BAND SPECTRUM", "CYBER OSCILLOSCOPE"};
                    hud.showPopup("DISPLAY", "VIEW", VM_V[vm], VM_S[vm], (uint8_t)(vm * 50), COL_CYAN, 900);
                } else if (hitDown(MUX_BTN_OCT_UP)) {
                    if (ctrl.oct < 1) { ctrl.oct++; markNvsDirty(); }
                    char vbuf[8]; snprintf(vbuf, sizeof(vbuf), "%+d", ctrl.oct);
                    hud.showPopup("02 SOUND", "OCTAVE", vbuf, "MELODY SHIFT",
                                  (uint8_t)((ctrl.oct + 1) * 50), COL_CYAN);
                }

                if (diff & (1 << MUX_BTN_ARP)) {
                    static const char* AR_V[3] = {"MEL", "POL", "TRM"};
                    static const char* AR_S[3] = {"GENRE MELODIC ARP", "3-STEP POLYRHYTHM", "16TH TREMOLO TRILL"};
                    uint8_t stIdx = ctrl.arpStyle % 3;
                    hud.showPopup("01 BRAIN", "ARP", ctrl.arpHold ? AR_V[stIdx] : "OFF",
                                  AR_S[stIdx], ctrl.arpHold ? 100 : 0, COL_MAGENTA);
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

    // 7. Обновление Smart HUD
    hud.updateStep(gStep, ctrl);
    if (millis() - lastUiMs >= 40) {
        lastUiMs = millis();
        hud.updateTopBar(ctrl, gRootMidi, gChordSemi, gBar, e2Online, (e2.i2s_ok != 0));
        hud.tickViewport(ctrl, gDrv, e2);
        hud.updateBottomStrip(e2);
    }
    delay(1);
}