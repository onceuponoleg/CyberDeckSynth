#include <Arduino.h>
#include <Preferences.h>
#include <math.h>
#include <driver/i2s.h>
#include <esp_timer.h>
#include <esp_system.h>
#include "pins_esp2.h"
#include "protocol.h"
#include "dsp_common.h"
#include "fx_engine.h"

Preferences prefs;
PacketParser<Msg1To2, 0xAA, 0x55> rxParser;
static CyberFxEngine fxEngine;

// RTC-флаги переживают программный ESP.restart(), но сбрасываются при полном снятии питания
RTC_NOINIT_ATTR static uint32_t gRtcHealMagic;
RTC_NOINIT_ATTR static uint8_t  gRtcHealCount;
constexpr uint32_t RTC_HEAL_MAGIC = 0xC2D3E4F5u;

static portMUX_TYPE fxMux = portMUX_INITIALIZER_UNLOCKED;
static FxControl    gFxShared;
static FxControl    fxCtrl;

static uint8_t gSpecShared[16] = {0};
static int8_t  gWaveShared[32] = {0};

struct FxState {
    int16_t timb  = 50;
    int16_t shim  = 24;
    int16_t echo  = 28;
    int16_t pump  = 45;
    int16_t ghost = 0;
    uint8_t eqLow  = 50;
    uint8_t eqMid  = 50;
    uint8_t eqHigh = 50;
    uint8_t volume = 25;
    uint8_t btnMask = 0;
    uint8_t spaceMode = 0;
    uint8_t fxoff = 0;
    uint8_t lastEvId = EV2_NONE;
    uint8_t lastEvVal = 0;
    uint8_t evSeq = 0;
    uint8_t voxIdx = 255;
    uint8_t voxSeq = 0;
    char    voxTag[10] = "READY";
};

FxState fx;
Msg1To2 e1 = {};
volatile uint8_t gI2sOk  = 0;
volatile uint8_t gVuPeak = 0;
static uint32_t  gBootMs = 0;

struct SavedFx {
    uint32_t magic;
    int16_t  timb;
    int16_t  shim;
    int16_t  echo;
    int16_t  pump;
    int16_t  ghost;
};

constexpr uint32_t FX_MAGIC = 0xCD020001u;
static bool     nvsDirty     = false;
static uint32_t nvsLastModMs = 0;

void loadFxPrefs() {
    prefs.begin("cd_e2", false);
    SavedFx sf = {};
    if (prefs.getBytes("st", &sf, sizeof(sf)) == sizeof(sf) && sf.magic == FX_MAGIC) {
        fx.timb  = constrain(sf.timb,  0, 100);
        fx.shim  = constrain(sf.shim,  0, 100);
        fx.echo  = constrain(sf.echo,  0, 100);
        fx.pump  = constrain(sf.pump,  0, 100);
        fx.ghost = constrain(sf.ghost, 0, 100);
    }
    fxCtrl.shim01  = fx.shim  * 0.01f;
    fxCtrl.echo01  = fx.echo  * 0.01f;
    fxCtrl.pump01  = fx.pump  * 0.01f;
    fxCtrl.ghost01 = fx.ghost * 0.01f;
}

void saveFxPrefs() {
    SavedFx sf = {};
    sf.magic = FX_MAGIC;
    sf.timb  = fx.timb;
    sf.shim  = fx.shim;
    sf.echo  = fx.echo;
    sf.pump  = fx.pump;
    sf.ghost = fx.ghost;
    prefs.putBytes("st", &sf, sizeof(sf));
    nvsDirty = false;
}

inline void markNvsDirty() {
    nvsDirty     = true;
    nvsLastModMs = millis();
}

inline void publishFxCtrl() {
    taskENTER_CRITICAL(&fxMux);
    gFxShared = fxCtrl;
    taskEXIT_CRITICAL(&fxMux);
}

void openUartBridge() {
    rxParser.reset();
    Serial1.end();
    delay(5);
    pinMode(UART_RX_PIN, INPUT_PULLUP);
    Serial1.begin(UART_BRIDGE_BAUD, SERIAL_8N1, UART_RX_PIN, UART_TX_PIN);
    while (Serial1.available()) Serial1.read();
}

static const int8_t QUAD_LUT[16] = {
     0, -1,  1,  0,
     1,  0,  0, -1,
    -1,  0,  0,  1,
     0,  1, -1,  0
};

struct EncRuntime {
    EncPinDef def;
    uint8_t   evId;
    volatile uint8_t lastAB;
    volatile int32_t acc;
    uint32_t  lastStepMs;
};

EncRuntime encs[5] = {
    {ENC_TIMB,  EV2_TIMB,  3, 0, 0},
    {ENC_SHIM,  EV2_SHIM,  3, 0, 0},
    {ENC_ECHO,  EV2_ECHO,  3, 0, 0},
    {ENC_PUMP,  EV2_PUMP,  3, 0, 0},
    {ENC_GHOST, EV2_GHOST, 3, 0, 0}
};

void pollEncodersCb(void*) {
    for (int i = 0; i < 5; i++) {
        uint8_t ab = (digitalRead(encs[i].def.pinA) ? 2 : 0) |
                     (digitalRead(encs[i].def.pinB) ? 1 : 0);
        uint8_t prev = encs[i].lastAB;
        if (ab != prev) {
            encs[i].acc += QUAD_LUT[(prev << 2) | ab] * encs[i].def.dir;
            encs[i].lastAB = ab;
        }
    }
}

int16_t consumeEncDelta(int idx) {
    int32_t a = encs[idx].acc;
    int16_t steps = a / 2;
    if (steps == 0) return 0;
    encs[idx].acc = a - (steps * 2);

    uint32_t now = millis();
    uint32_t dt  = now - encs[idx].lastStepMs;
    encs[idx].lastStepMs = now;

    int16_t mul = (dt < 45) ? 3 : ((dt < 95) ? 2 : 1);
    return constrain((int16_t)(steps * 2 * mul), (int16_t)-8, (int16_t)8);
}

// Буферы вынесены в static (0 нагрузки на стек задачи), блок 256 сэмплов (5.8 мс) ->
// в 2 раза меньше накладных расходов I2S и огромный запас CPU на Core 0 без зависаний
static int16_t gAudioRxBuf[512];
static int16_t gAudioTxBuf[512];

void audioTaskEsp2(void*) {
    uint8_t locSpec[16];
    int8_t  locWave[32];

    fxEngine.init();

    uint32_t silenceBlocks = 0;
    uint8_t  vizDiv        = 0;
    float    vuDecay       = 0.0f;

    memset(gAudioTxBuf, 0, sizeof(gAudioTxBuf));
    for (int p = 0; p < 4; p++) {
        size_t w0 = 0;
        i2s_write(I2S_NUM_0, gAudioTxBuf, sizeof(gAudioTxBuf), &w0, pdMS_TO_TICKS(50));
    }

    while (true) {
        size_t bytesRead = 0;
        esp_err_t err = i2s_read(I2S_NUM_0, gAudioRxBuf, sizeof(gAudioRxBuf), &bytesRead, pdMS_TO_TICKS(100));
        if (err != ESP_OK || bytesRead == 0) {
            i2s_zero_dma_buffer(I2S_NUM_0);
            gI2sOk = 0;
            vTaskDelay(1);
            continue;
        }
        if (bytesRead < sizeof(gAudioRxBuf)) {
            memset(((uint8_t*)gAudioRxBuf) + bytesRead, 0, sizeof(gAudioRxBuf) - bytesRead);
        }

        FxControl c;
        taskENTER_CRITICAL(&fxMux);
        c = gFxShared;
        taskEXIT_CRITICAL(&fxMux);

        int16_t rxPeak  = 0;
        float   outPeak = 0.0f;

        for (int i = 0; i < 256; i++) {
            int16_t sL = gAudioRxBuf[i * 2];
            int16_t sR = gAudioRxBuf[i * 2 + 1];

            int16_t aL = (sL < 0) ? -sL : sL;
            int16_t aR = (sR < 0) ? -sR : sR;
            if (aL > rxPeak) rxPeak = aL;
            if (aR > rxPeak) rxPeak = aR;

            float inL  = (float)sL * (1.0f / 32768.0f);
            float inR  = (float)sR * (1.0f / 32768.0f);
            float outF = fxEngine.process(inL, inR, c);

            float absOut = fabsf(outF);
            if (absOut > outPeak) outPeak = absOut;

            int16_t out16 = (int16_t)(clampf(outF, -0.96f, 0.96f) * 31500.0f);
            gAudioTxBuf[i * 2]     = out16;
            gAudioTxBuf[i * 2 + 1] = out16;
        }

        // Обновляем спектр и осциллограф ~43 раза/сек вместо 344 раз/сек (экономия CPU в 8 раз!)
        if ((++vizDiv & 3) == 0) {
            bool stopFrozen = ((c.btnMask & MASK_BTN_STOP) != 0) && !c.fxoff;
            fxEngine.snapshotVisualizer(locSpec, locWave, stopFrozen);
            taskENTER_CRITICAL(&fxMux);
            memcpy(gSpecShared, locSpec, 16);
            memcpy(gWaveShared, locWave, 32);
            taskEXIT_CRITICAL(&fxMux);
        }

        if (rxPeak >= 2) {
            silenceBlocks = 0;
            gI2sOk = 1;
        } else if (silenceBlocks < 260) {
            silenceBlocks++;
            if (silenceBlocks >= 260) gI2sOk = 0;
        }

        if (outPeak > vuDecay) vuDecay = outPeak;
        else vuDecay *= 0.85f;
        int vuPct = (int)(vuDecay * 145.0f);
        gVuPeak = (uint8_t)((vuPct > 100) ? 100 : vuPct);

        size_t written = 0;
        i2s_write(I2S_NUM_0, gAudioTxBuf, sizeof(gAudioTxBuf), &written, pdMS_TO_TICKS(100));
    }
}

void setupI2SMasterFullDuplex() {
    i2s_config_t cfg = {};
    cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_RX);
    cfg.sample_rate = (uint32_t)SAMPLE_RATE;
    cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    cfg.dma_buf_count = 6;
    cfg.dma_buf_len = 256;
    cfg.use_apll = false;
    cfg.tx_desc_auto_clear = true;

    i2s_pin_config_t pins = {};
    pins.bck_io_num   = I2S_BCK_PIN;
    pins.ws_io_num    = I2S_WS_PIN;
    pins.data_out_num = I2S_DOUT_PIN;
    pins.data_in_num  = I2S_DIN_PIN;

    i2s_driver_install(I2S_NUM_0, &cfg, 0, NULL);
    i2s_set_pin(I2S_NUM_0, &pins);
    i2s_zero_dma_buffer(I2S_NUM_0);
    xTaskCreatePinnedToCore(audioTaskEsp2, "AudioE2", 8192, NULL, 5, NULL, 0);
}

void pushEvent(uint8_t id, uint8_t val) {
    fx.lastEvId  = id;
    fx.lastEvVal = val;
    fx.evSeq++;
}

float readPotRawAvg(uint8_t pin, int samples = 12) {
    uint32_t sum = 0;
    for (int i = 0; i < samples; i++) sum += analogRead(pin);
    float raw = (float)sum / (float)samples;
    if (POTS_INV) raw = 4095.0f - raw;
    return raw;
}

uint8_t rawToPotPct(float raw) {
    float pct = (raw * 100.0f) / 4095.0f;
    if (pct < 2.0f)  pct = 0.0f;
    if (pct > 98.0f) pct = 100.0f;
    return (uint8_t)(pct + 0.5f);
}

uint8_t readPotPct(uint8_t pin, float& emaState) {
    float raw = readPotRawAvg(pin, 12);
    emaState += (raw - emaState) * 0.14f;
    return rawToPotPct(emaState);
}

void sendToEsp1() {
    Msg2To1 msg = {};
    msg.magic0     = 0x55;
    msg.magic1     = 0xAA;
    msg.timb       = (uint8_t)fx.timb;
    msg.shim       = (uint8_t)fx.shim;
    msg.echo       = (uint8_t)fx.echo;
    msg.pump       = (uint8_t)fx.pump;
    msg.ghost      = (uint8_t)fx.ghost;
    msg.eq_low     = fx.eqLow;
    msg.eq_mid     = fx.eqMid;
    msg.eq_high    = fx.eqHigh;
    msg.volume     = fx.volume;
    msg.btn_mask   = fx.btnMask;
    msg.space_mode = fx.spaceMode;
    msg.fxoff      = fx.fxoff;
    msg.i2s_ok     = gI2sOk;
    msg.vu_peak    = gVuPeak;
    msg.ev_id      = fx.lastEvId;
    msg.ev_val     = fx.lastEvVal;
    msg.ev_seq     = fx.evSeq;

    taskENTER_CRITICAL(&fxMux);
    memcpy(msg.spec, gSpecShared, 16);
    memcpy(msg.wave, gWaveShared, 32);
    taskEXIT_CRITICAL(&fxMux);

    strncpy(msg.vox_tag, fx.voxTag, sizeof(msg.vox_tag) - 1);
    msg.vox_tag[sizeof(msg.vox_tag) - 1] = '\0';

    msg.crc = calcCrc8((const uint8_t*)&msg, sizeof(msg) - 1);
    Serial1.write((const uint8_t*)&msg, sizeof(msg));
}

void setup() {
    esp_reset_reason_t rr = esp_reset_reason();
    if (rr == ESP_RST_POWERON || gRtcHealMagic != RTC_HEAL_MAGIC) {
        gRtcHealMagic = RTC_HEAL_MAGIC;
        gRtcHealCount = 0;
    }

    delay(700);
    gBootMs = millis();

    initDspTables();
    Serial.begin(115200);
    Serial.printf("[ESP2] Boot V3.1 | rst=%d heal=%u | VOX: %u | Heap: %u KB\n",
                  (int)rr, gRtcHealCount, NUM_VOX_SAMPLES, ESP.getFreeHeap() / 1024);

    loadFxPrefs();

    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);

    pinMode(BTN_STUT_PIN,   INPUT_PULLUP);
    pinMode(BTN_RISE_PIN,   INPUT_PULLUP);
    pinMode(BTN_STOP_PIN,   INPUT_PULLUP);
    pinMode(BTN_VOX_PIN,    INPUT_PULLUP);
    pinMode(TOG_FXOFF_PIN,  INPUT_PULLUP);
    pinMode(TOG_SPACE1_PIN, INPUT_PULLUP);
    pinMode(TOG_SPACE2_PIN, INPUT_PULLUP);

    for (int i = 0; i < 5; i++) {
        pinMode(encs[i].def.pinA, INPUT_PULLUP);
        pinMode(encs[i].def.pinB, INPUT_PULLUP);
        encs[i].lastAB = (digitalRead(encs[i].def.pinA) ? 2 : 0) |
                         (digitalRead(encs[i].def.pinB) ? 1 : 0);
    }

    esp_timer_handle_t encTimer;
    esp_timer_create_args_t tArgs = {};
    tArgs.callback = &pollEncodersCb;
    tArgs.name = "enc2";
    esp_timer_create(&tArgs, &encTimer);
    esp_timer_start_periodic(encTimer, 1000);

    pinMode(UART_RX_PIN, INPUT_PULLUP);
    Serial1.begin(UART_BRIDGE_BAUD, SERIAL_8N1, UART_RX_PIN, UART_TX_PIN);
    while (Serial1.available()) Serial1.read();
    rxParser.reset();

    publishFxCtrl();
    setupI2SMasterFullDuplex();
    Serial.println("[ESP2] Ready");
}

void loop() {
    static float emaL = 2048, emaM = 2048, emaH = 2048, emaV = 1024;
    static uint32_t potActiveMs[4] = {0, 0, 0, 0};
    static bool  potsInit = false, resetSyncInit = false;
    static uint8_t prevBtns = 0, prevFxOff = 255, prevSpace = 255, lastResetSeq = 0;
    static uint32_t lastPotMs = 0, lastTxMs = 0;

    static bool     e1EverSeen        = false;
    static bool     e1Online          = false;
    static bool     bootUartHealed    = false;
    static uint32_t lastE1Ms          = 0;
    static uint32_t lastUartRecoverMs = 0;

    bool fxDirty = false;
    bool txDirty = false;
    uint32_t now = millis();

    while (Serial1.available()) {
        Msg1To2 pkt;
        if (rxParser.feed((uint8_t)Serial1.read(), pkt)) {
            e1            = pkt;
            e1EverSeen    = true;
            e1Online      = true;
            lastE1Ms      = now;
            gRtcHealCount = 0;

            fxCtrl.bpm      = (float)e1.bpm_x10 * 0.1f;
            fxCtrl.drv      = e1.drv;
            fxCtrl.kickSeq  = e1.kick_seq;
            fxCtrl.rootNote = e1.root_note;
            fxCtrl.voxGain  = (e1.vox_gain >= 40 && e1.vox_gain <= 220)
                                  ? ((float)e1.vox_gain * 0.01f)
                                  : 1.0f;
            fxDirty = true;

            if (!resetSyncInit) {
                lastResetSeq  = e1.reset_seq;
                resetSyncInit = true;
            } else if (e1.reset_seq != lastResetSeq) {
                lastResetSeq = e1.reset_seq;
                fx.timb  = 50;
                fx.shim  = 24;
                fx.echo  = 28;
                fx.pump  = 45;
                fx.ghost = 0;
                saveFxPrefs();
                txDirty = true;
            }
        }
    }

    if (!e1EverSeen) {
        uint32_t up = now - gBootMs;
        if (!bootUartHealed && up >= 2500) {
            bootUartHealed = true;
            Serial.println("[ESP2] Cold-boot UART1 reinit");
            openUartBridge();
            txDirty = true;
        } else if (up >= 4000 && gRtcHealCount == 0) {
            gRtcHealCount = 1;
            Serial.println("[ESP2] Auto-Heal: no ESP1 packet in 4s -> single restart");
            Serial.flush();
            delay(30);
            ESP.restart();
        }
    } else {
        if (e1Online && (now - lastE1Ms > 2500)) {
            e1Online = false;
            rxParser.reset();
        }
        if (!e1Online && (now - lastUartRecoverMs >= 3000)) {
            lastUartRecoverMs = now;
            openUartBridge();
        }
    }

    int16_t* targets[5] = {&fx.timb, &fx.shim, &fx.echo, &fx.pump, &fx.ghost};
    for (int i = 0; i < 5; i++) {
        int16_t d = consumeEncDelta(i);
        if (d != 0) {
            int16_t nv = constrain((int16_t)(*targets[i] + d), 0, 100);
            if (nv != *targets[i]) {
                *targets[i] = nv;
                pushEvent(encs[i].evId, (uint8_t)nv);
                markNvsDirty();
                fxDirty = true;
                txDirty = true;
            }
        }
    }
    fxCtrl.shim01  = fx.shim  * 0.01f;
    fxCtrl.echo01  = fx.echo  * 0.01f;
    fxCtrl.pump01  = fx.pump  * 0.01f;
    fxCtrl.ghost01 = fx.ghost * 0.01f;

    uint8_t bm = 0;
    if (digitalRead(BTN_STUT_PIN) == LOW) bm |= MASK_BTN_STUT;
    if (digitalRead(BTN_STOP_PIN) == LOW) bm |= MASK_BTN_STOP;
    if (digitalRead(BTN_RISE_PIN) == LOW) bm |= MASK_BTN_RISE;
    if (digitalRead(BTN_VOX_PIN)  == LOW) bm |= MASK_BTN_VOX;
    if (bm != prevBtns) {
        uint8_t diff = bm ^ prevBtns;
        prevBtns = bm;
        fx.btnMask = bm;
        fxCtrl.btnMask = bm;
        if (diff & MASK_BTN_STUT) pushEvent(EV2_STUT, (bm & MASK_BTN_STUT) ? 100 : 0);
        if (diff & MASK_BTN_STOP) pushEvent(EV2_STOP, (bm & MASK_BTN_STOP) ? 100 : 0);
        if (diff & MASK_BTN_RISE) pushEvent(EV2_RISE, (bm & MASK_BTN_RISE) ? 100 : 0);
        if (diff & MASK_BTN_VOX) {
            if (bm & MASK_BTN_VOX) {
                if (NUM_VOX_SAMPLES > 0) {
                    fx.voxIdx = (uint8_t)((fx.voxIdx + 1) % NUM_VOX_SAMPLES);
                    fx.voxSeq++;
                    fxCtrl.voxIdx = fx.voxIdx;
                    fxCtrl.voxSeq = fx.voxSeq;
                    strncpy(fx.voxTag, VOX_BANK[fx.voxIdx].tag, sizeof(fx.voxTag) - 1);
                    fx.voxTag[sizeof(fx.voxTag) - 1] = '\0';
                }
                pushEvent(EV2_VOX, 100);
            } else {
                pushEvent(EV2_VOX, 0);
            }
        }
        fxDirty = true;
        txDirty = true;
    }

    bool rawFxOff = (digitalRead(TOG_FXOFF_PIN) == LOW);
    uint8_t curFxOff = (TOG_FXOFF_INV ? !rawFxOff : rawFxOff) ? 1 : 0;
    if (curFxOff != prevFxOff) {
        prevFxOff = curFxOff;
        fx.fxoff = curFxOff;
        fxCtrl.fxoff = curFxOff;
        pushEvent(EV2_FXOFF, curFxOff ? 100 : 0);
        fxDirty = true;
        txDirty = true;
    }

    uint8_t curSpace = (digitalRead(TOG_SPACE1_PIN) == LOW) ? 0 :
                       ((digitalRead(TOG_SPACE2_PIN) == LOW) ? 2 : 1);
    if (curSpace != prevSpace) {
        prevSpace = curSpace;
        fx.spaceMode = curSpace;
        fxCtrl.spaceMode = curSpace;
        pushEvent(EV2_SPACE, curSpace * 50);
        fxDirty = true;
        txDirty = true;
    }

    if (now - lastPotMs >= 15) {
        lastPotMs = now;
        if (!potsInit) {
            emaL = readPotRawAvg(POT_LOW_PIN,  16);
            emaM = readPotRawAvg(POT_MID_PIN,  16);
            emaH = readPotRawAvg(POT_HIGH_PIN, 16);
            emaV = readPotRawAvg(POT_VOL_PIN,  16);
            fx.eqLow  = rawToPotPct(emaL);
            fx.eqMid  = rawToPotPct(emaM);
            fx.eqHigh = rawToPotPct(emaH);
            fx.volume = rawToPotPct(emaV);
            fxCtrl.low01  = fx.eqLow  * 0.01f;
            fxCtrl.mid01  = fx.eqMid  * 0.01f;
            fxCtrl.high01 = fx.eqHigh * 0.01f;
            fxCtrl.vol01  = fx.volume * 0.01f;
            potsInit = true;
            fxDirty  = true;
        } else {
            uint8_t nL = readPotPct(POT_LOW_PIN,  emaL);
            uint8_t nM = readPotPct(POT_MID_PIN,  emaM);
            uint8_t nH = readPotPct(POT_HIGH_PIN, emaH);
            uint8_t nV = readPotPct(POT_VOL_PIN,  emaV);

            auto updatePot = [&](int idx, uint8_t& dst, float& ctrlDst, uint8_t val, uint8_t evId) {
                int diff = abs((int)val - (int)dst);
                bool active = (potActiveMs[idx] != 0) && ((now - potActiveMs[idx]) < 900);
                int thresh = active ? 1 : 3;
                if (diff >= thresh) {
                    dst = val;
                    ctrlDst = val * 0.01f;
                    potActiveMs[idx] = now;
                    pushEvent(evId, val);
                    fxDirty = true;
                    txDirty = true;
                }
            };
            updatePot(0, fx.eqLow,  fxCtrl.low01,  nL, EV2_LOW);
            updatePot(1, fx.eqMid,  fxCtrl.mid01,  nM, EV2_MID);
            updatePot(2, fx.eqHigh, fxCtrl.high01, nH, EV2_HIGH);
            updatePot(3, fx.volume, fxCtrl.vol01,  nV, EV2_VOL);
        }
    }

    if (fxDirty) publishFxCtrl();

    if (nvsDirty && (now - nvsLastModMs >= 4500)) {
        saveFxPrefs();
    }

    if (txDirty || (now - lastTxMs >= 25)) {
        lastTxMs = now;
        sendToEsp1();
    }
    delay(1);
}