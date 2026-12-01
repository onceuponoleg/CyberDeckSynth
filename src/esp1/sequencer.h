#pragma once
#include <Arduino.h>
#include <esp_system.h>
#include "dsp_common.h"

struct StepTriggers {
    bool  kick      = false;
    float kickVel   = 1.0f;
    bool  snare     = false;
    float snareVel  = 1.0f;
    bool  clap      = false;
    float clapVel   = 0.85f;
    bool  hatClosed = false;
    bool  hatOpen   = false;
    float hatVel    = 0.80f;
    bool  crash     = false;
    bool  tom       = false;
    float tomPitch  = 200.0f;
    float tomVel    = 0.85f;
    bool  perc      = false;
    float percPitch = 440.0f;
    float percVel   = 0.70f;

    bool  bassTrig  = false;
    bool  bassSlide = false;
    bool  bassAcc   = false;
    float bassMidi  = 33.0f;
    float bassVel   = 0.9f;

    bool  leadTrig  = false;
    bool  leadHold  = false;
    bool  leadSlide = false;
    float leadMidi  = 57.0f;
    float leadVel   = 0.9f;

    bool  respTrig  = false;
    float respMidi  = 64.0f;
    float respVel   = 0.6f;

    bool  chordTrig     = false;
    float chordMidi[3]  = {57.0f, 60.0f, 64.0f};
    float chordVel      = 0.55f;

    // Auto-Drop, Кинематографичный Дрон и 8-тактовое «Авто-дыхание»
    bool    dropImpact     = false;
    bool    droneActive    = false;
    uint8_t droneRootMidi  = 45;
    int8_t  droneChordSemi = 0;
    uint8_t droneScaleId   = 0;
    uint8_t macroBar       = 0;     // 0..7 (8 тактов)
    float   macroEnergy    = 0.55f; // 0.0..1.0
    float   macroCutMod    = 0.0f;  // -0.05..+0.40
};

struct ControlSnapshot {
    int16_t bpm        = 112;
    int16_t tens       = 45;
    int16_t deja       = 10;
    int16_t dens       = 58;
    int16_t beat       = 58;
    int16_t cut        = 72;
    int16_t growl      = 25;
    int16_t timb       = 50;
    int16_t shim       = 24;
    int16_t drumGain   = 135; // 20..200%, управляется TAP + BEAT
    int8_t  oct        = 0;
    uint8_t genre      = 1;
    uint8_t mood       = 0;
    uint8_t eng        = 0;
    uint8_t dkill      = 0;
    uint8_t dropArmSeq = 0;   // Инкремент при отпускании FILL / RISE / STOP / STUT / Дрона
    bool    arpHold    = false;
    bool    soloHold   = false;
    bool    fillHold   = false;
};

inline const char* dnaArchetypeName(uint8_t idx) {
    static const char* NAMES[8] = {
        "DRONE CALL",
        "BLADE CALL",
        "CATHEDRAL",
        "80S OSTIN",
        "NIGHTCALL",
        "TRANCE 3",
        "FUNK RIFF",
        "OCT HOOK"
    };
    return NAMES[idx & 7];
}

class CyberSequencer {
public:
    void init() {
        rng_ = esp_random() ^ 0xA53C91E7u;
        if (rng_ == 0) rng_ = 1234567u;
        dnaIdx_ = 7;
        reseedTrack();
    }

    void reseedTrack() {
        static const uint8_t ROOTS[7] = {41, 43, 45, 46, 48, 50, 52}; // F2..E3
        uint8_t nextRoot = ROOTS[nextRand() % 7];
        if (nextRoot == rootMidi_) nextRoot = ROOTS[(nextRand() + 1) % 7];
        rootMidi_     = nextRoot;
        progIdx_      = (progIdx_ + 1 + (nextRand() % 3)) & 3;
        drumVar_      = (drumVar_ + 1) & 3;
        macroBar_     = 0;
        pendingCrash_ = true;
        mutateMelody();
    }

    void mutateMelody() {
        dnaIdx_ = (dnaIdx_ + 1) & 7;

        uint8_t nA = (nextRand() % 100 < 65) ? 0 : (1 + (nextRand() % 3));
        uint8_t nB = 1 + (nextRand() % 5);
        if (nB == nA) nB = (nA + 2) % 7;
        uint8_t nC = 2 + (nextRand() % 5);
        if (nC == nB) nC = (nB + 2) % 7;
        uint8_t nD = nextRand() % 6;
        uint8_t octHi = (nextRand() % 100 < 55) ? 1 : 0;

        for (int i = 0; i < 16; i++) {
            baseDeg_[i]   = 0;
            baseOct_[i]   = 0;
            baseGate_[i]  = false;
            baseHold_[i]  = false;
            baseSlide_[i] = false;
            baseAcc_[i]   = false;
        }

        if (dnaIdx_ == 0) {
            for (int i = 0; i < 16; i++) {
                baseDeg_[i]   = (i < 8) ? nA : nB;
                baseOct_[i]   = (i >= 8) ? octHi : 0;
                baseGate_[i]  = (i == 0 || i == 8);
                baseHold_[i]  = true;
                baseSlide_[i] = (i == 8);
                baseAcc_[i]   = (i == 0 || i == 8);
            }
        } else if (dnaIdx_ == 1) {
            const uint8_t pts[3]  = {0, 3, 6};
            const uint8_t degs[3] = {nA, nB, nC};
            for (int k = 0; k < 3; k++) {
                uint8_t i = pts[k];
                baseDeg_[i]   = degs[k];
                baseOct_[i]   = (k == 2) ? octHi : 0;
                baseGate_[i]  = true;
                baseHold_[i]  = true;
                baseSlide_[i] = (k > 0);
                baseAcc_[i]   = (k == 0 || k == 2);
            }
            baseDeg_[9] = nD;
        } else if (dnaIdx_ == 2) {
            const uint8_t m4[4] = {nA, nB, nC, nD};
            for (int i = 0; i < 16; i++) {
                int b = i >> 2;
                baseDeg_[i]   = m4[b];
                baseOct_[i]   = (b == 2) ? octHi : 0;
                baseGate_[i]  = ((i & 3) == 0);
                baseHold_[i]  = true;
                baseSlide_[i] = (b == 2);
                baseAcc_[i]   = ((i & 3) == 0);
            }
        } else if (dnaIdx_ == 3) {
            const uint8_t arp4[4] = {nA, nB, nC, nB};
            for (int i = 0; i < 16; i++) {
                int idx = (i >> 1) & 3;
                baseDeg_[i]   = arp4[idx];
                baseOct_[i]   = (idx == 2) ? octHi : 0;
                baseGate_[i]  = ((i & 1) == 0);
                baseHold_[i]  = false;
                baseSlide_[i] = (idx == 2 && (i & 1) == 0);
                baseAcc_[i]   = ((i & 7) == 0 || idx == 2);
            }
        } else if (dnaIdx_ == 4) {
            for (int half = 0; half < 2; half++) {
                int b = half * 8;
                uint8_t tail = (half == 0) ? nC : nD;
                uint8_t pos[3] = {0, 3, 6};
                uint8_t deg[3] = {nA, nB, tail};
                for (int k = 0; k < 3; k++) {
                    int i = b + pos[k];
                    baseDeg_[i]   = deg[k];
                    baseOct_[i]   = (k == 2) ? octHi : 0;
                    baseGate_[i]  = true;
                    baseHold_[i]  = (k < 2);
                    baseSlide_[i] = (k == 2);
                    baseAcc_[i]   = (k == 0 || k == 1);
                }
            }
        } else if (dnaIdx_ == 5) {
            const uint8_t loop3[3] = {nA, nB, nC};
            int stride = (nextRand() & 1) ? 1 : 2;
            for (int i = 0; i < 16; i++) {
                int m = (i / stride) % 3;
                baseDeg_[i]   = loop3[m];
                baseOct_[i]   = (m == 2) ? octHi : 0;
                baseGate_[i]  = (stride == 1) ? ((i % 3 != 2) || (i > 11)) : ((i & 1) == 0);
                baseHold_[i]  = (stride == 2);
                baseSlide_[i] = (m == 2);
                baseAcc_[i]   = (m == 0);
            }
        } else if (dnaIdx_ == 6) {
            const uint8_t mask8 = 0b10011010;
            const uint8_t notes8[8] = {nA, nA, nB, nB, nC, nA, nB, nD};
            for (int i = 0; i < 16; i++) {
                int k = i & 7;
                baseDeg_[i]   = notes8[k];
                baseOct_[i]   = (k == 4 || k == 6) ? octHi : 0;
                baseGate_[i]  = (((mask8 >> (7 - k)) & 1) != 0);
                baseHold_[i]  = false;
                baseSlide_[i] = (k == 4);
                baseAcc_[i]   = (k == 0 || k == 3 || k == 6);
            }
        } else {
            for (int i = 0; i < 16; i++) {
                int k = i & 7;
                baseDeg_[i]   = (k >= 5) ? nB : nA;
                baseOct_[i]   = (k == 2 || k == 6) ? 1 : 0;
                baseGate_[i]  = (k == 0 || k == 2 || k == 4 || k == 5 || k == 6);
                baseHold_[i]  = (k == 0);
                baseSlide_[i] = (k == 2 || k == 6);
                baseAcc_[i]   = (k == 0 || k == 2 || k == 5);
            }
        }
        varSalt_ = nextRand();
    }

    void armAutoDrop() { dropArmed_ = true; }

    uint32_t stepLengthSamples(int16_t bpm, uint8_t genre, uint8_t step) const {
        float base  = (SAMPLE_RATE * 60.0f) / ((float)bpm * 4.0f);
        float swing = (genre == 2) ? 0.09f : ((genre == 1) ? 0.05f : 0.01f);
        float mul   = (step & 1) ? (1.0f - swing) : (1.0f + swing);
        return (uint32_t)(base * mul);
    }

    StepTriggers advanceStep(const ControlSnapshot& c) {
        StepTriggers out;
        uint8_t st = step_;
        bool isAutoDrone = (c.dkill != 0 && c.shim >= 25);

        // 0. УМНЫЙ КВАНТОВАННЫЙ AUTO-DROP ПО ОТПУСКАНИЮ
        // Срабатывает ровно на 1-й доле такта (или мгновенно, если отпустили на шагах 0..2)
        if (dropArmed_ && (st == 0 || st <= 2)) {
            dropArmed_     = false;
            st             = 0;
            step_          = 0;
            macroBar_      = 0; // Сброс 8-тактового квадрата в тонику (такт 1/8)
            pendingCrash_  = false;
            out.dropImpact = true;
            out.crash      = true;
        }

        uint8_t bar4 = macroBar_ & 3;

        // 0.5 ЖИВОЙ 8-ТАКТОВЫЙ «АВТО-ДЫХАНИЕ» АРАНЖИРОВЩИК (MACRO EVOLUTION)
        static const float BAR_CUT[8]    = {-0.05f, 0.00f, 0.06f, 0.12f, 0.18f, 0.22f, 0.25f, 0.30f};
        static const float BAR_ENERGY[8] = { 0.52f, 0.60f, 0.72f, 0.80f, 0.94f, 1.00f, 0.90f, 0.96f};
        float stepFrac = (float)st / 16.0f;

        out.macroBar    = macroBar_;
        out.macroEnergy = BAR_ENERGY[macroBar_];
        out.macroCutMod = BAR_CUT[macroBar_] + ((macroBar_ >= 6) ? (stepFrac * 0.11f) : 0.0f);

        uint8_t scaleIdx = (uint8_t)((c.genre % 3) * 2 + (c.mood ? 1 : 0));
        static const int8_t SCALES[6][8] = {
            {0, 1, 3, 5, 7, 8, 10, 12},
            {0, 2, 3, 5, 7, 9, 10, 12},
            {0, 2, 3, 5, 7, 8, 10, 12},
            {0, 2, 4, 7, 9, 11, 12, 14},
            {0, 2, 3, 7, 8, 12, 14, 15},
            {0, 2, 4, 6, 7, 9, 11, 12}
        };
        static const int8_t CHORD_TRIADS[6][3] = {
            {0, 3, 7}, {0, 3, 7}, {0, 3, 7},
            {0, 4, 7}, {0, 3, 7}, {0, 4, 7}
        };
        static const int8_t PROGS_DARK[4][4] = {
            {0, -4, -2, -5}, {0, -2, -4, -5},
            {0,  3, -2, -4}, {0,  0, -4, -2}
        };
        static const int8_t PROGS_BRIGHT[4][4] = {
            {0, -3, -7, -5}, {0,  5,  2,  7},
            {0,  5, -3,  7}, {0,  2,  5,  7}
        };

        uint8_t effBar = (c.tens < 20) ? 0 : ((c.tens < 45) ? (bar4 & 1) : bar4);
        int8_t chordSemi = c.mood ? PROGS_BRIGHT[progIdx_][effBar] : PROGS_DARK[progIdx_][effBar];
        lastChordSemi_ = chordSemi;
        lastScaleId_   = scaleIdx;

        auto scaleHz = [&](int deg, int octShift) -> float {
            int m = (int)rootMidi_ + (int)chordSemi + SCALES[scaleIdx][deg & 7] + octShift * 12;
            return midiToFreq((float)constrain(m, 38, 76));
        };

        if (c.fillHold && !wasFill_) {
            fillStyle_ = (fillStyle_ + 1) & 3;
        }
        if (wasFill_ && !c.fillHold) {
            pendingCrash_ = true;
        }
        wasFill_ = c.fillHold;

        // ====================================================================
        // 1. МУЗЫКАЛЬНЫЙ ГЕНЕРАТОР УДАРНЫХ (9 УРОВНЕЙ BEAT + 4 FILL + 8-Й ТАКТ)
        // ====================================================================
        if (!c.dkill && c.beat > 0) {
            uint8_t beat = (uint8_t)c.beat;
            bool autoMacroFill = (macroBar_ == 7 && st >= 12 && beat >= 24);
            bool inFill = c.fillHold || (beat >= 78 && bar4 == 3 && st >= 12);

            if (st == 0 && !c.fillHold && beat >= 16) {
                if (pendingCrash_ || (macroBar_ == 0 && beat >= 32)) {
                    out.crash = true;
                    pendingCrash_ = false;
                }
            }

            if (inFill) {
                uint8_t fs = c.fillHold ? fillStyle_ : (drumVar_ & 3);
                if (fs == 0) {
                    out.kick = (st == 0 || st == 4);
                    out.kickVel = 0.85f;
                    if (st == 6 || st == 8 || st == 10 || st == 12 || st == 13 || st == 14) {
                        static const uint8_t DEG[6] = {6, 5, 4, 3, 2, 0};
                        int k = (st == 6) ? 0 : (st == 8 ? 1 : (st == 10 ? 2 : (st - 9)));
                        out.tom      = true;
                        out.tomPitch = scaleHz(DEG[constrain(k, 0, 5)], 0) * 1.15f;
                        out.tomVel   = 0.65f + (float)k * 0.07f;
                    }
                    if (st == 4 || st == 12 || st == 15) {
                        out.snare    = true;
                        out.snareVel = (st == 15) ? 0.95f : 0.72f;
                    }
                    if (st == 15) { out.clap = true; out.clapVel = 0.85f; out.hatOpen = true; out.hatVel = 0.75f; }
                } else if (fs == 1) {
                    out.kick = (st == 0 || st == 4);
                    out.kickVel = 0.80f;
                    bool roll = (st == 4 || st == 8 || st == 10 || st >= 12);
                    if (roll) {
                        out.snare    = true;
                        out.snareVel = 0.38f + (float)st * 0.038f;
                    }
                    if (st == 12 || st == 14 || st == 15) {
                        out.clap    = true;
                        out.clapVel = 0.55f + (float)(st - 12) * 0.14f;
                    }
                    if (st == 15) { out.hatOpen = true; out.hatVel = 0.80f; }
                } else if (fs == 2) {
                    out.kick     = (st == 0 || st == 6);
                    out.kickVel  = 0.85f;
                    out.snare    = (st == 4 || st == 10 || st == 14);
                    out.snareVel = (st == 14) ? 0.95f : 0.78f;
                    out.clap     = (st == 12 || st == 15);
                    out.clapVel  = 0.82f;
                    if (st == 3 || st == 7 || st == 9 || st == 11) {
                        out.perc      = true;
                        out.percPitch = scaleHz((st == 3) ? 4 : ((st == 7) ? 2 : 5), 1);
                        out.percVel   = 0.75f;
                    }
                    if (st == 13 || st == 15) {
                        out.tom      = true;
                        out.tomPitch = scaleHz((st == 13) ? 3 : 0, 0);
                        out.tomVel   = 0.88f;
                    }
                } else {
                    out.kick = (st == 0);
                    out.kickVel = 0.85f;
                    if ((st % 3 == 0) || st == 14) {
                        out.perc      = true;
                        out.percPitch = scaleHz((st / 3) % 5, 1);
                        out.percVel   = 0.55f + (float)st * 0.025f;
                    }
                    if (st == 8 || st == 12 || st == 15) {
                        out.clap    = true;
                        out.clapVel = 0.50f + (float)st * 0.03f;
                    }
                    if (st == 11 || st == 14) {
                        out.tom      = true;
                        out.tomPitch = scaleHz((st == 11) ? 4 : 1, 0);
                        out.tomVel   = 0.80f;
                    }
                    if (st == 15) { out.hatOpen = true; out.hatVel = 0.85f; }
                }
            } else {
                uint8_t v = drumVar_ & 3;
                float lowFade = clampf((float)beat / 14.0f, 0.35f, 1.0f);

                if (c.genre == 0) {
                    bool kBase = (beat >= 13) ? ((st & 3) == 0) : (st == 0 || st == 8);
                    bool kSync = (beat >= 72) && (
                        (v == 0 && st == 14) ||
                        (v == 1 && st == 11) ||
                        (v == 2 && (st == 7 || st == 14)) ||
                        (v == 3 && st == 15 && (bar4 & 1))
                    );
                    out.kick    = kBase || kSync;
                    out.kickVel = kBase ? (0.95f * lowFade) : 0.62f;

                    bool clBase = (beat >= 24) && (st == 4 || st == 12);
                    bool clVar  = (beat >= 88) && ((v & 1) ? (st == 15 && bar4 == 3) : (st == 11 && (bar4 & 1)));
                    out.clap    = clBase || clVar;
                    out.clapVel = clBase ? 0.88f : 0.58f;

                    bool snGhost = (beat >= 54) && (
                        (st == 7 && v != 2) ||
                        (st == 15 && (bar4 & 1)) ||
                        (beat >= 80 && st == 9 && (v == 1 || v == 3))
                    );
                    bool snLayer = (beat >= 68) && (st == 12) && ((bar4 & 1) == 1);
                    out.snare    = snGhost || snLayer;
                    out.snareVel = snLayer ? 0.72f : 0.40f;

                    out.hatOpen = (beat >= 34) && ((st & 3) == 2) && (beat >= 46 || st == 2 || st == 10);
                    bool chCore = (beat >= 18 && (st == 2 || st == 10)) ||
                                  (beat >= 40 && ((st & 1) == 1)) ||
                                  (beat >= 82 && ((st & 3) == 0));
                    out.hatClosed = !out.hatOpen && chCore;
                    out.hatVel    = out.hatOpen ? 0.78f : (((st & 3) == 2) ? 0.82f : 0.48f);

                    if (beat >= 60) {
                        static const uint16_t PMASK[4] = {0b0010000100100010, 0b0001001000010100,
                                                          0b0010010000100001, 0b0001000010010010};
                        if ((PMASK[v] >> (15 - st)) & 1) {
                            out.perc      = true;
                            out.percPitch = scaleHz((st + bar4) % 5, 1);
                            out.percVel   = (beat >= 85) ? 0.74f : 0.52f;
                        }
                    }
                    if (beat >= 78 && ((st == 6 && (bar4 & 1)) || (st == 14 && v >= 2))) {
                        out.tom      = true;
                        out.tomPitch = scaleHz((st == 6) ? 2 : 0, 0);
                        out.tomVel   = 0.72f;
                    }
                } else if (c.genre == 1) {
                    static const uint16_t KPAT[4] = {
                        0b1000000010100000,
                        0b1000001010000010,
                        0b1010000010000010,
                        0b1000000010001000
                    };
                    bool kMain = (st == 0) || (beat >= 12 && st == 8);
                    bool kFull = (beat >= 30) && (((KPAT[v] >> (15 - st)) & 1) != 0);
                    out.kick    = kMain || kFull;
                    out.kickVel = (st == 0 || st == 8) ? (0.95f * lowFade) : 0.74f;

                    bool snMain  = (beat >= 20) && (st == 4 || st == 12);
                    bool snGhost = (beat >= 64) && ((st == 15 && (bar4 & 1)) || (beat >= 86 && st == 7 && v == 1));
                    out.snare    = snMain || snGhost;
                    out.snareVel = snMain ? 0.92f : 0.42f;

                    out.clap    = (beat >= 48 && st == 12 && ((bar4 & 1) == 1 || beat >= 74)) ||
                                  (beat >= 88 && st == 4 && bar4 == 3);
                    out.clapVel = 0.70f;

                    out.hatOpen = (beat >= 42) && ((st == 14) || (beat >= 70 && st == 6));
                    bool ch8    = (beat >= 28) && ((st & 1) == 0);
                    bool ch16   = (beat >= 58) && ((st == 3 || st == 7 || st == 11 || (beat >= 82 && st == 15)));
                    bool chMin  = (beat >= 10) && ((st & 3) == 2);
                    out.hatClosed = !out.hatOpen && (chMin || ch8 || ch16);
                    out.hatVel    = out.hatOpen ? 0.72f : (((st & 1) == 0) ? 0.74f : 0.44f);

                    if (beat >= 62 && (bar4 == 1 || bar4 == 3)) {
                        if ((st == 11 && beat >= 76) || st == 13 || (st == 15 && beat >= 84)) {
                            int deg = (st == 11) ? 5 : ((st == 13) ? 3 : 0);
                            out.tom      = true;
                            out.tomPitch = scaleHz(deg, 0) * 1.15f;
                            out.tomVel   = 0.78f;
                        }
                    }
                    if (beat >= 54 && ((st == 2 && (v & 1)) || (st == 10 && beat >= 72))) {
                        out.perc      = true;
                        out.percPitch = scaleHz((st == 2) ? 4 : 2, 1);
                        out.percVel   = 0.56f;
                    }
                } else {
                    static const uint16_t KCYB[4] = {
                        0b1000001000100000,
                        0b1001000000100010,
                        0b1000001010000010,
                        0b1000000000101000
                    };
                    bool kCore = (st == 0) || (beat >= 14 && st == 10);
                    bool kFull = (beat >= 26) && (((KCYB[v] >> (15 - st)) & 1) != 0);
                    out.kick    = kCore || kFull;
                    out.kickVel = (st == 0) ? (0.98f * lowFade) : 0.80f;

                    bool snMain  = (beat >= 20) && (st == 4 || st == 12);
                    bool snGhost = (beat >= 56) && ((st == 9) || (st == 15 && beat >= 74));
                    out.snare    = snMain || snGhost;
                    out.snareVel = snMain ? 0.94f : 0.44f;

                    out.clap    = (beat >= 44 && st == 12) || (beat >= 70 && st == 7 && (bar4 & 1)) ||
                                  (beat >= 88 && st == 15 && bar4 == 3);
                    out.clapVel = (st == 12) ? 0.65f : 0.72f;

                    out.hatOpen   = (beat >= 40) && ((st == 2 && beat >= 66) || st == 14);
                    bool chPat    = (beat >= 12 && (st == 2 || st == 6 || st == 10)) ||
                                    (beat >= 34 && ((st & 1) == 0)) ||
                                    (beat >= 62 && (st == 3 || st == 7 || st == 11)) ||
                                    (beat >= 86 && st == 13);
                    out.hatClosed = !out.hatOpen && chPat;
                    out.hatVel    = out.hatOpen ? 0.76f : (((st & 3) == 2) ? 0.78f : 0.46f);

                    if (beat >= 52) {
                        bool pHit = (st == 3 && v != 1) || (st == 8 && beat >= 68) ||
                                    (st == 11 && (bar4 & 1)) || (st == 15 && beat >= 82);
                        if (pHit) {
                            out.perc      = true;
                            out.percPitch = scaleHz((st * 2 + v) % 6, 1);
                            out.percVel   = 0.68f;
                        }
                    }
                    if (beat >= 76 && ((st == 13 && (bar4 & 1)) || (st == 5 && bar4 == 3))) {
                        out.tom      = true;
                        out.tomPitch = scaleHz((st == 5) ? 3 : 0, 0);
                        out.tomVel   = 0.80f;
                    }
                }

                // 8-тактовая кульминация: такты 5–6 слегка оживляют хэты, 8-й такт (12..15) делает сбивку
                if ((macroBar_ == 4 || macroBar_ == 5) && !out.hatOpen && (st & 1) && beat >= 36) {
                    out.hatClosed = true;
                    out.hatVel    = fmaxf(out.hatVel, 0.56f);
                }
                if (autoMacroFill) {
                    if (st == 14 || st == 15) out.kick = false; // Микро-пауза перед дропом нового цикла
                    if (st == 12 || st == 14 || st == 15) {
                        out.snare    = true;
                        out.snareVel = (st == 15) ? 0.96f : (0.68f + (st - 12) * 0.08f);
                    }
                    if (st == 13) {
                        out.tom      = true;
                        out.tomPitch = scaleHz(3, 0);
                        out.tomVel   = 0.80f;
                    }
                    if (st == 15) {
                        out.clap    = true;
                        out.clapVel = 0.82f;
                        out.hatOpen = true;
                        out.hatVel  = 0.78f;
                        pendingCrash_ = true;
                    }
                }
            }

            // При срабатывании Auto-Drop гарантируем мощную первую бочку!
            if (out.dropImpact) {
                out.kick    = true;
                out.kickVel = 1.0f;
            }
        }

        if (!c.soloHold) {
            if (isAutoDrone) {
                // ====================================================================
                // КИНЕМАТОГРАФИЧНЫЙ ДРОН: полностью отвязан от 16-шагового ритма!
                // Все слои дрона живут в CinematicDrone (sound_engine.h), а ARP при
                // зажатии позволяет наигрывать кристальные арпеджио поверх пэда.
                // ====================================================================
                out.droneActive    = true;
                out.droneRootMidi  = rootMidi_;
                out.droneChordSemi = chordSemi;
                out.droneScaleId   = scaleIdx;

                if (c.arpHold) {
                    static const uint8_t ARP_SEQ[8] = {0, 2, 4, 5, 7, 5, 4, 2};
                    uint8_t deg = ARP_SEQ[arpIdx_ & 7];
                    arpIdx_++;
                    int note = (int)rootMidi_ + 12 + (int)chordSemi + SCALES[scaleIdx][deg] + c.oct * 12;
                    note = constrain(note, 52, 84);
                    out.leadTrig  = true;
                    out.leadHold  = false;
                    out.leadSlide = false;
                    out.leadMidi  = (float)note;
                    out.leadVel   = (st % 4 == 0) ? 0.88f : 0.70f;
                }
            } else {
                // ---------------- 2. БАСОВАЯ ПАРТИЯ ----------------
                int baseBass = (int)rootMidi_ - 12 + (int)chordSemi;
                while (baseBass < 34) baseBass += 12;
                while (baseBass > 45) baseBass -= 12;

                bool bHit = false;
                int  bOff = 0;

                if (c.genre == 0) {
                    bHit = (st == 0) || (st % 4 == 2) || (c.tens > 55 && (st % 2 == 1));
                    bOff = (st == 14 || st == 15) ? SCALES[scaleIdx][4] : 0;
                } else if (c.genre == 1) {
                    bHit = (st % 2 == 0) || (c.tens > 70 && (st == 15 || st == 7));
                    bOff = (st % 4 == 2 && c.tens > 35) ? 12 : 0;
                } else {
                    bHit = (st == 0 || st == 2 || st == 3 || st == 6 || st == 8 || st == 10 || st == 14) ||
                           (c.tens > 50 && (st == 11 || st == 15));
                    if (st == 3 || st == 11) bOff = SCALES[scaleIdx][2];
                    else if (st == 6 || st == 14) bOff = 12;
                    else if (st == 15) bOff = SCALES[scaleIdx][4];
                    out.bassAcc = (st == 3 || st == 6 || st == 10 || st == 14);
                }
                if (out.dropImpact) bHit = true;

                if (bHit) {
                    out.bassTrig  = true;
                    out.bassMidi  = (float)(baseBass + bOff);
                    out.bassSlide = (c.genre == 2 && (st == 3 || st == 11 || st == 15)) ||
                                    (c.genre == 0 && (st == 15 || st == 7));
                    out.bassVel   = out.dropImpact ? 1.0f : (out.bassAcc ? 1.0f : ((st % 4 == 0) ? 0.94f : 0.76f));
                }

                // ---------------- 3. ПОЛИФОНИЧЕСКИЕ АККОРДОВЫЕ СТАБЫ ----------------
                bool chordHit = false;
                if (st == 0) {
                    chordHit = (c.tens >= 18) || (c.genre == 1) || (macroBar_ >= 4) || out.dropImpact;
                } else if (c.tens >= 48 || macroBar_ == 4 || macroBar_ == 5) {
                    if (c.genre == 0)      chordHit = (st == 6) || (c.tens >= 78 && st == 12);
                    else if (c.genre == 1) chordHit = (st == 8);
                    else                   chordHit = (st == 10);
                }
                if (chordHit) {
                    int cRoot = (int)rootMidi_ + (int)chordSemi;
                    while (cRoot < 48) cRoot += 12;
                    while (cRoot > 59) cRoot -= 12;
                    int8_t iv1 = CHORD_TRIADS[scaleIdx][1];
                    int8_t iv2 = CHORD_TRIADS[scaleIdx][2];
                    if (c.tens > 70 && st != 0) iv2 = (c.mood ? 11 : 10);
                    out.chordMidi[0] = (float)cRoot;
                    out.chordMidi[1] = (float)(cRoot + iv1);
                    out.chordMidi[2] = (float)(cRoot + iv2);
                    out.chordTrig = true;
                    float macroChordBoost = 0.80f + 0.28f * out.macroEnergy;
                    out.chordVel  = clampf((0.38f + c.tens * 0.0046f) * macroChordBoost, 0.35f, 0.90f);
                }

                // ---------------- 4. МЕЛОДИЯ ----------------
                if (c.arpHold) {
                    static const uint8_t ARP_SEQ[8] = {0, 2, 4, 5, 7, 5, 4, 2};
                    uint8_t deg = ARP_SEQ[arpIdx_ & 7];
                    arpIdx_++;
                    int note = (int)rootMidi_ + 12 + (int)chordSemi + SCALES[scaleIdx][deg] + c.oct * 12;
                    note = constrain(note, 48, 82);
                    out.leadTrig  = true;
                    out.leadHold  = false;
                    out.leadSlide = false;
                    out.leadMidi  = (float)note;
                    out.leadVel   = (st % 4 == 0) ? 1.0f : 0.84f;
                } else if (c.dens > 2) {
                    uint8_t srcStep = st;
                    if (c.deja > 65) {
                        uint8_t loopLen = (c.deja > 85) ? 6 : ((c.deja > 75) ? 8 : 12);
                        srcStep = (uint8_t)((bar4 * 16 + st) % loopLen);
                    }

                    uint32_t h = (uint32_t)(st * 73 + bar4 * 199 + varSalt_) * 2654435761u;
                    bool gateOn = baseGate_[srcStep];

                    if (c.dens < 45 && gateOn && !baseAcc_[srcStep]) {
                        if (((h >> 22) % 45) >= (uint32_t)c.dens) gateOn = false;
                    } else if (c.dens > 78 && !gateOn && dnaIdx_ >= 2) {
                        if (((h >> 20) % 100) < (uint32_t)((c.dens - 74) * 2)) gateOn = true;
                    }

                    int deg  = baseDeg_[srcStep];
                    int mOct = baseOct_[srcStep];

                    if (c.deja > 15 && c.deja <= 65 && (st % 4 != 0)) {
                        uint8_t varProb = (uint8_t)((c.deja - 15) * 2);
                        if (((h >> 24) % 100) < varProb) {
                            int8_t delta = ((h >> 16) & 1) ? 1 : -1;
                            if (c.deja > 45 && ((h >> 17) & 1)) delta *= 2;
                            deg = constrain(deg + delta, 0, 7);
                        }
                    }

                    if (c.tens < 25) {
                        if (deg > 4) deg = 4;
                        mOct = 0;
                    } else if (c.tens > 65) {
                        if (bar4 >= 2 && (st % 4 == 2 || st == 14)) {
                            deg = constrain(deg + 1, 0, 7);
                            if (c.tens > 80 && bar4 == 3) mOct = 1;
                        }
                    }

                    if (gateOn) {
                        int note = (int)rootMidi_ + 12 + (int)chordSemi + SCALES[scaleIdx][deg]
                                   + mOct * 12 + (int)c.oct * 12;
                        note = constrain(note, 48, 82);
                        out.leadTrig  = true;
                        out.leadHold  = baseHold_[srcStep];
                        out.leadSlide = baseSlide_[srcStep] || (c.genre == 2 && (st % 4 == 2));
                        out.leadMidi  = (float)note;
                        float tVel = 0.74f + (c.tens * 0.0026f);
                        out.leadVel   = clampf((baseAcc_[srcStep] ? 1.0f : 0.80f) * tVel, 0.58f, 1.0f);
                    } else if (c.dens > 52 && (st % 2 == 1) && dnaIdx_ >= 2) {
                        uint8_t respDeg = (uint8_t)((deg + 2) % 8);
                        int rNote = (int)rootMidi_ + 12 + (int)chordSemi + SCALES[scaleIdx][respDeg]
                                    + (int)c.oct * 12;
                        rNote = constrain(rNote, 52, 84);
                        out.respTrig = true;
                        out.respMidi = (float)rNote;
                        out.respVel  = clampf((float)(c.dens - 48) / 52.0f, 0.2f, 0.74f);
                    }
                }
            }
        }

        step_ = (step_ + 1) & 15;
        if (step_ == 0 && !c.arpHold) macroBar_ = (macroBar_ + 1) & 7;
        return out;
    }

    uint8_t     currentStep() const { return step_; }
    uint8_t     currentBar()  const { return macroBar_; }
    uint8_t     rootMidi()    const { return rootMidi_; }
    int8_t      chordSemi()   const { return lastChordSemi_; }
    uint8_t     scaleId()     const { return lastScaleId_; }
    uint8_t     dnaIdx()      const { return dnaIdx_; }
    const char* dnaName()     const { return dnaArchetypeName(dnaIdx_); }

private:
    uint32_t nextRand() {
        rng_ = rng_ * 1664525u + 1013904223u;
        return rng_ >> 8;
    }

    uint32_t rng_ = 123456u, varSalt_ = 777u;
    uint8_t  step_ = 0, macroBar_ = 0, arpIdx_ = 0;
    uint8_t  rootMidi_ = 45, progIdx_ = 0, drumVar_ = 0, fillStyle_ = 0, dnaIdx_ = 0;
    int8_t   lastChordSemi_ = 0;
    uint8_t  lastScaleId_ = 0;
    bool     wasFill_ = false, pendingCrash_ = false, dropArmed_ = false;

    uint8_t  baseDeg_[16]   = {0};
    uint8_t  baseOct_[16]   = {0};
    bool     baseGate_[16]  = {false};
    bool     baseHold_[16]  = {false};
    bool     baseSlide_[16] = {false};
    bool     baseAcc_[16]   = {false};
};