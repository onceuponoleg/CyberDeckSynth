#pragma once
#include <Arduino.h>
#include <math.h>
#include "dsp_common.h"
#include "sequencer.h"
#include "drum_samples.h"

// ---------------- 0A. ПСИХОАКУСТИЧЕСКИЙ «ВИРТУАЛЬНЫЙ САБ-БАС» ----------------
class VirtualSubBass {
public:
    void init() {
        lpSub1_ = lpSub2_ = hpDc_ = lpHarm_ = lpRumble_ = 0.0f;
    }

    inline float process(float x, float amount) {
        lpSub1_ = sanitize(lpSub1_ + 0.0148f * (x - lpSub1_));
        lpSub2_ = sanitize(lpSub2_ + 0.0148f * (lpSub1_ - lpSub2_));
        float sub = lpSub2_;

        float h2 = sub * sub * 2.9f;
        float s3 = sub * 2.5f;
        float h3 = (s3 / (1.0f + fabsf(s3))) - sub * 1.12f;
        float rawHarm = h2 * 0.74f + h3 * 0.36f;

        hpDc_   = sanitize(hpDc_ + 0.0128f * (rawHarm - hpDc_));
        float acHarm = rawHarm - hpDc_;
        lpHarm_ = sanitize(lpHarm_ + 0.0363f * (acHarm - lpHarm_));

        lpRumble_ = sanitize(lpRumble_ + 0.0078f * (x - lpRumble_));
        float tightBase = x - lpRumble_ * 0.45f;

        return sanitize(tightBase + lpHarm_ * amount);
    }

private:
    float lpSub1_ = 0.0f, lpSub2_ = 0.0f;
    float hpDc_ = 0.0f, lpHarm_ = 0.0f, lpRumble_ = 0.0f;
};

// ---------------- 0B. КИНЕМАТОГРАФИЧНЫЙ ДРОН (CS-80 / ANALOG BRASS / GLASS AIR) ----------------
class CinematicDrone {
public:
    void init() {
        for (int i = 0; i < 4; i++) {
            ph_[i] = (float)i * 0.21f;
            curFreq_[i] = tgtFreq_[i] = 110.0f;
        }
        subPh_ = 0.0f; curSubFreq_ = tgtSubFreq_ = 55.0f;
        lfoA_ = 0.0f; lfoB_ = 0.29f; lfoC_ = 0.61f; lfoD_ = 0.83f;
        lp1_ = lp2_ = subLp_ = 0.0f;
        starEnv_ = 0.0f; starAtk_ = 0.0f; starPh_ = starModPh_ = 0.0f;
        starFreq_ = 440.0f; starCooldown_ = 32000;
        morphCnt_ = 0; morphNext_ = 1;
        rootMidi_ = 45; chordSemi_ = 0; scaleId_ = 0;
        rng_ = 0x51A2B3C4u;
    }

    void onStep(uint8_t rootMidi, int8_t chordSemi, uint8_t scaleId, uint8_t tens) {
        static const int8_t SCALES[9][8] = {
            {0, 1, 3, 5, 7, 8, 10, 12},
            {0, 1, 4, 5, 7, 8, 10, 12},
            {0, 2, 3, 5, 7, 8, 10, 12},
            {0, 2, 3, 5, 7, 9, 10, 12},
            {0, 2, 3, 7, 8, 12, 14, 15},
            {0, 2, 3, 5, 7, 8, 11, 12},
            {0, 2, 3, 5, 7, 10, 12, 14},
            {0, 2, 3, 5, 7, 8, 10, 12},
            {0, 2, 3, 5, 7, 9, 10, 12}
        };

        rootMidi_  = rootMidi;
        chordSemi_ = chordSemi;
        scaleId_   = scaleId % 9;

        if (++morphCnt_ >= morphNext_) {
            morphCnt_ = 0;
            uint32_t r = nextRand();
            morphNext_ = (uint16_t)(18 + (r % 17));

            int subMidi = (int)rootMidi_ - 12 + (int)chordSemi_;
            while (subMidi < 34) subMidi += 12;
            while (subMidi > 46) subMidi -= 12;
            tgtSubFreq_ = midiToFreq((float)subMidi);

            int base = subMidi + 12;
            const int8_t* sc = SCALES[scaleId_];

            uint8_t colorPool[4] = {1, 4, 5, 6};
            int colorDeg = colorPool[(r >> 8) & 3];
            int colorOct = (tens > 50 || ((r >> 12) & 1)) ? 12 : 0;

            tgtFreq_[0] = midiToFreq((float)base);
            tgtFreq_[1] = midiToFreq((float)(base + sc[4]));
            tgtFreq_[2] = midiToFreq((float)(base + 12 + sc[2]));
            tgtFreq_[3] = midiToFreq((float)(base + colorOct + sc[colorDeg]));
        }
    }

    inline void render(const ControlSnapshot& c, float macroEnergy, float& outSubL, float& outPadR) {
        lfoA_ += 0.061f / SAMPLE_RATE; if (lfoA_ >= 1.0f) lfoA_ -= 1.0f;
        lfoB_ += 0.097f / SAMPLE_RATE; if (lfoB_ >= 1.0f) lfoB_ -= 1.0f;
        lfoC_ += 0.153f / SAMPLE_RATE; if (lfoC_ >= 1.0f) lfoC_ -= 1.0f;
        lfoD_ += 0.241f / SAMPLE_RATE; if (lfoD_ >= 1.0f) lfoD_ -= 1.0f;

        float sA = fastSin01(lfoA_);
        float sB = fastSin01(lfoB_);
        float sC = fastSin01(lfoC_);
        float sD = fastSin01(lfoD_);

        float timb01  = c.timb  * 0.01f;
        float cut01   = c.cut   * 0.01f;
        float growl01 = c.growl * 0.01f;

        // 1. САБ-СЛОЙ (шина L)
        curSubFreq_ += 0.000035f * (tgtSubFreq_ - curSubFreq_);
        subPh_ += curSubFreq_ / SAMPLE_RATE;
        if (subPh_ >= 1.0f) subPh_ -= 1.0f;
        float subSin = fastSin01(subPh_);
        float subTri = 1.0f - 4.0f * fabsf(subPh_ - 0.5f);
        float subRaw = (subSin * 0.72f + subTri * 0.28f) * (0.76f + 0.24f * sA);
        subLp_ = sanitize(subLp_ + (0.018f + cut01 * 0.035f) * (subRaw - subLp_));
        outSubL = fastTanh(subLp_ * (1.25f + growl01 * 0.70f)) * 0.68f;

        // 2. ПЭД / ДРОН (шина R)
        float padOut = 0.0f;

        if (c.eng == 2) {
            // GLASS AIR DRONE (кристальный воздушный пэд)
            float detune = 0.0014f + timb01 * 0.0032f;
            float airSum = 0.0f;
            for (int i = 0; i < 4; i++) {
                curFreq_[i] += 0.000035f * (tgtFreq_[i] - curFreq_[i]);
                float mult = (i >= 2) ? 2.0f : 1.0f;
                float d    = (i & 1) ? detune : -detune;
                ph_[i] += clampf((curFreq_[i] * mult * (1.0f + d)) / SAMPLE_RATE, 0.0001f, 0.42f);
                if (ph_[i] >= 1.0f) ph_[i] -= 1.0f;

                float pureSin = fastSin01(ph_[i]);
                float softTri = 1.0f - 4.0f * fabsf(ph_[i] - 0.5f);
                float v       = pureSin * (0.75f - timb01 * 0.25f) + softTri * (0.25f + timb01 * 0.25f);
                float br      = (i == 0) ? (0.65f + 0.25f * sA)
                              : ((i == 1) ? (0.55f + 0.30f * sB)
                              : ((i == 2) ? (0.35f + 0.35f * sC) : (0.30f + 0.35f * (-sD))));
                airSum += v * br;
            }
            airSum *= 0.28f;
            float alpha = 0.020f + cut01 * cut01 * 0.26f;
            lp1_ = sanitize(lp1_ + alpha * (airSum - lp1_));
            padOut = fastTanh(lp1_ * 1.10f) * 0.68f;
        } else if (c.eng == 1) {
            // ANALOG BRASS DRONE (глубокие духовые квинты без резонаторного свиста)
            float detune = 0.0032f + timb01 * 0.0055f;
            float brsSum = 0.0f;
            for (int i = 0; i < 4; i++) {
                curFreq_[i] += 0.000035f * (tgtFreq_[i] - curFreq_[i]);
                float d = (i & 1) ? detune : -detune;
                ph_[i] += clampf((curFreq_[i] * (1.0f + d)) / SAMPLE_RATE, 0.0001f, 0.42f);
                if (ph_[i] >= 1.0f) ph_[i] -= 1.0f;

                float saw = ph_[i] * 2.0f - 1.0f;
                float sq  = (ph_[i] < (0.32f + 0.14f * sC)) ? 0.80f : -0.80f;
                float v   = saw * 0.65f + sq * 0.35f;
                float br  = (i < 2) ? (0.65f + 0.28f * sA) : (0.40f + 0.42f * sB);
                brsSum += v * br;
            }
            brsSum *= 0.26f;
            float cutNorm = clampf(0.08f + cut01 * 0.48f + 0.16f * sA + 0.08f * macroEnergy, 0.04f, 0.78f);
            float alpha   = 0.010f + cutNorm * cutNorm * 0.20f;
            lp1_ = sanitize(lp1_ + alpha * (brsSum - lp1_));
            lp2_ = sanitize(lp2_ + alpha * (lp1_ - lp2_));
            padOut = fastTanh(lp2_ * (1.25f + growl01 * 0.80f)) * 0.72f;
        } else {
            // Классический CS-80 хор (SAW)
            float detune = 0.0022f + timb01 * 0.0060f;
            float padSum = 0.0f;
            for (int i = 0; i < 4; i++) {
                curFreq_[i] += 0.000032f * (tgtFreq_[i] - curFreq_[i]);
                float d = (i == 0) ? (0.0012f * sD)
                        : ((i & 1) ? detune * (1.0f + 0.35f * sB) : -detune * (1.0f + 0.35f * sC));
                ph_[i] += clampf((curFreq_[i] * (1.0f + d)) / SAMPLE_RATE, 0.0001f, 0.42f);
                if (ph_[i] >= 1.0f) ph_[i] -= 1.0f;

                float pureSin = fastSin01(ph_[i]);
                float softTri = 1.0f - 4.0f * fabsf(ph_[i] - 0.5f);
                float softSaw = (ph_[i] * 2.0f - 1.0f) * 0.72f;
                float baseW   = pureSin * 0.55f + softTri * 0.45f;
                float v       = baseW * (1.0f - timb01 * 0.58f) + softSaw * (timb01 * 0.58f);

                float breath = (i == 0) ? (0.68f + 0.28f * sA)
                             : ((i == 1) ? (0.55f + 0.38f * sB)
                             : ((i == 2) ? (0.42f + 0.44f * sC) : (0.35f + 0.48f * (-sD))));
                padSum += v * breath;
            }
            padSum *= 0.28f;

            float cutNorm = clampf(0.10f + cut01 * 0.56f + 0.14f * sA + 0.08f * macroEnergy, 0.04f, 0.85f);
            float alpha   = 0.008f + cutNorm * cutNorm * 0.22f;
            lp1_ = sanitize(lp1_ + alpha * (padSum - lp1_));
            lp2_ = sanitize(lp2_ + alpha * (lp1_ - lp2_));

            padOut = fastTanh(lp2_ * (1.20f + growl01 * 1.10f)) * 0.78f;
        }

        // 3. АСИНХРОННЫЕ «ЗВЁЗДНЫЕ» ПЕРЕЛИВЫ
        if (starCooldown_ > 0) {
            starCooldown_--;
        } else if (c.dens > 8) {
            triggerStarBell(c);
        }

        if (starEnv_ > 0.0005f) {
            if (starAtk_ < 1.0f) starAtk_ = fminf(1.0f, starAtk_ + 0.0007f);
            starPh_    += starFreq_ / SAMPLE_RATE;            if (starPh_ >= 1.0f) starPh_ -= 1.0f;
            starModPh_ += (starFreq_ * 2.002f) / SAMPLE_RATE; if (starModPh_ >= 1.0f) starModPh_ -= 1.0f;
            float mod   = fastSin01(starModPh_) * (0.22f * starEnv_ * (0.35f + timb01 * 0.65f));
            float bell  = fastSin01(starPh_ + mod) * starEnv_ * starAtk_ * 0.26f;
            starEnv_   *= 0.999935f;
            padOut     += bell;
        }

        outPadR = sanitize(padOut);
    }

private:
    inline uint32_t nextRand() {
        rng_ = rng_ * 1664525u + 1013904223u;
        return rng_ >> 8;
    }

    void triggerStarBell(const ControlSnapshot& c) {
        static const int8_t SCALES[9][8] = {
            {0, 1, 3, 5, 7, 8, 10, 12},
            {0, 1, 4, 5, 7, 8, 10, 12},
            {0, 2, 3, 5, 7, 8, 10, 12},
            {0, 2, 3, 5, 7, 9, 10, 12},
            {0, 2, 3, 7, 8, 12, 14, 15},
            {0, 2, 3, 5, 7, 8, 11, 12},
            {0, 2, 3, 5, 7, 10, 12, 14},
            {0, 2, 3, 5, 7, 8, 10, 12},
            {0, 2, 3, 5, 7, 9, 10, 12}
        };
        uint32_t r = nextRand();
        int deg = (int)(r % 7);
        int note = (int)rootMidi_ + 24 + (int)chordSemi_ + SCALES[scaleId_][deg] + (int)c.oct * 12;
        note = constrain(note, 60, 91);

        starFreq_  = midiToFreq((float)note);
        starPh_    = 0.0f;
        starModPh_ = 0.0f;
        starAtk_   = 0.0f;
        starEnv_   = 0.65f + 0.35f * ((float)((r >> 8) & 255) / 255.0f);

        float dens01 = clampf((float)c.dens * 0.01f, 0.08f, 1.0f);
        float minSec = 0.9f + (1.0f - dens01) * 2.8f;
        float rndSec = ((float)((r >> 16) & 255) / 255.0f) * (1.2f + (1.0f - dens01) * 2.2f);
        starCooldown_ = (uint32_t)((minSec + rndSec) * SAMPLE_RATE);
    }

    float    ph_[4], curFreq_[4], tgtFreq_[4];
    float    subPh_, curSubFreq_, tgtSubFreq_;
    float    lfoA_, lfoB_, lfoC_, lfoD_;
    float    lp1_, lp2_, subLp_;
    float    starEnv_, starAtk_, starPh_, starModPh_, starFreq_;
    uint32_t starCooldown_, rng_;
    uint16_t morphCnt_, morphNext_;
    uint8_t  rootMidi_, scaleId_;
    int8_t   chordSemi_;
};

// ---------------- 1. СБАЛАНСИРОВАННЫЙ МУЛЬТИ-КИТ УДАРНЫХ ----------------
class DrumSynth {
public:
    void init() {
        kAmp_ = kPit_ = kPh_ = kAtk_ = 0.0f;
        sAmp_ = sTone_ = sPh_ = 0.0f;
        hAmp_ = 0.0f;
        tAmp_ = tPit_ = tPh_ = 0.0f;
        pAmp_ = pPh1_ = pPh2_ = 0.0f;
        prevW_ = bp_ = 0.0f;
        snAct_ = clAct_ = htAct_ = crAct_ = false;
        rng_ = 987654321u;
    }

    void triggerKick(float vel, uint8_t genre) {
        kAmp_  = vel;
        kPit_  = 1.0f;
        kPh_   = 0.0f;
        kAtk_  = 0.0f;
        kBase_ = (genre == 2) ? 47.0f : ((genre == 0) ? 52.0f : 49.0f);
        kSwp_  = (genre == 2) ? 125.0f : ((genre == 0) ? 155.0f : 138.0f);
        kDec_  = (genre == 2) ? 0.99960f : ((genre == 0) ? 0.99940f : 0.99948f);
    }

    void triggerSnare(float vel, uint8_t genre) {
        uint8_t slot = (genre == 1) ? 0 : 1;
        if (slot < NUM_DRUM_SAMPLES && DRUM_BANK[slot].len > 0) {
            snSlot_ = slot;
            snPos_  = 0;
            snGain_ = vel * ((genre == 1) ? 0.56f : 0.54f);
            snAct_  = true;
            sAmp_   = vel * 0.14f;
            sTone_  = 0.80f;
            sPh_    = 0.0f;
            sFreq_  = (genre == 2) ? 170.0f : 190.0f;
            sDec_   = 0.9974f;
        } else {
            sAmp_  = vel * 0.64f;
            sTone_ = 1.0f;
            sPh_   = 0.0f;
            sFreq_ = 185.0f;
            sDec_  = 0.9985f;
        }
    }

    void triggerClap(float vel) {
        if (2 < NUM_DRUM_SAMPLES && DRUM_BANK[2].len > 0) {
            clPos_  = 0;
            clGain_ = vel * 0.50f;
            clAct_  = true;
        }
    }

    void triggerHat(float vel, bool open, uint8_t genre) {
        uint8_t slot = open ? 4 : 3;
        if (slot < NUM_DRUM_SAMPLES && DRUM_BANK[slot].len > 0) {
            htSlot_ = slot;
            htPos_  = 0;
            htGain_ = vel * (open ? 0.28f : 0.21f);
            htAct_  = true;
            hAmp_   = 0.0f;
        } else {
            hAmp_ = vel * (open ? 0.26f : 0.19f);
            hDec_ = open ? 0.9988f : ((genre == 2) ? 0.9920f : 0.9930f);
        }
    }

    void triggerCrash(float vel) {
        if (5 < NUM_DRUM_SAMPLES && DRUM_BANK[5].len > 0) {
            crPos_  = 0;
            crGain_ = vel * 0.38f;
            crAct_  = true;
        }
    }

    void triggerTom(float vel, float freqHz) {
        tAmp_  = vel * 0.58f;
        tPit_  = 1.0f;
        tPh_   = 0.0f;
        tBase_ = clampf(freqHz * 0.62f, 75.0f, 240.0f);
        tSwp_  = clampf(freqHz * 0.68f, 45.0f, 190.0f);
    }

    void triggerPerc(float vel, float freqHz, uint8_t genre) {
        pAmp_   = vel * 0.42f;
        pPh1_   = 0.0f;
        pPh2_   = 0.0f;
        pFreq1_ = clampf(freqHz, 180.0f, 1600.0f);
        pFreq2_ = pFreq1_ * ((genre == 2) ? 2.41f : ((genre == 0) ? 1.50f : 2.00f));
        pDec_   = (genre == 2) ? 0.9980f : 0.9972f;
        pGenre_ = genre;
    }

    inline void process(float punch01, float& outKick, float& outPerc) {
        float kickSum = 0.0f;
        float percSum = 0.0f;

        if (kAmp_ > 0.0005f) {
            if (kAtk_ < 1.0f) kAtk_ = fminf(1.0f, kAtk_ + 0.025f);
            float f = kBase_ + kPit_ * kSwp_;
            kPh_ += f / SAMPLE_RATE;
            if (kPh_ >= 1.0f) kPh_ -= 1.0f;
            float k = fastSin01(kPh_) * kAtk_;
            kickSum = fastTanh(k * (1.40f + punch01 * 0.95f)) * kAmp_ * 0.76f;
            kPit_ *= 0.9926f;
            kAmp_ *= kDec_;
        }

        if (snAct_) {
            const DrumSample& ds = DRUM_BANK[snSlot_];
            float smp = (float)ds.data[snPos_++] * (1.0f / 32768.0f);
            percSum += fastTanh(smp * (1.10f + punch01 * 0.45f)) * snGain_;
            if (snPos_ >= ds.len) snAct_ = false;
        }

        if (clAct_) {
            const DrumSample& ds = DRUM_BANK[2];
            float smp = (float)ds.data[clPos_++] * (1.0f / 32768.0f);
            percSum += smp * clGain_;
            if (clPos_ >= ds.len) clAct_ = false;
        }

        if (htAct_) {
            const DrumSample& ds = DRUM_BANK[htSlot_];
            float smp = (float)ds.data[htPos_++] * (1.0f / 32768.0f);
            percSum += smp * htGain_;
            if (htPos_ >= ds.len) htAct_ = false;
        }

        if (crAct_) {
            const DrumSample& ds = DRUM_BANK[5];
            float smp = (float)ds.data[crPos_++] * (1.0f / 32768.0f);
            percSum += smp * crGain_;
            if (crPos_ >= ds.len) crAct_ = false;
        }

        if (sAmp_ > 0.0005f || hAmp_ > 0.0005f) {
            rng_ = rng_ * 1664525u + 1013904223u;
            float w  = (float)((int32_t)rng_) * 4.656612e-10f;
            float hp = w - prevW_;
            prevW_ = w;
            bp_ = bp_ * 0.56f + hp * 0.44f;

            if (sAmp_ > 0.0005f) {
                float body = 0.0f;
                if (sTone_ > 0.005f) {
                    sPh_ += sFreq_ / SAMPLE_RATE;
                    if (sPh_ >= 1.0f) sPh_ -= 1.0f;
                    sFreq_ = fmaxf(110.0f, sFreq_ * 0.9988f);
                    body = fastSin01(sPh_) * sTone_;
                    sTone_ *= 0.9952f;
                }
                float nPart = snAct_ ? 0.08f : 0.50f;
                percSum += (bp_ * nPart + body * 0.72f) * sAmp_;
                sAmp_ *= sDec_;
            }
            if (hAmp_ > 0.0005f) {
                hPh_ += 3420.0f / SAMPLE_RATE;
                if (hPh_ >= 1.0f) hPh_ -= 1.0f;
                float ring = (hPh_ < 0.5f) ? 1.0f : -1.0f;
                percSum += (hp * 0.65f + hp * ring * 0.35f) * hAmp_;
                hAmp_ *= hDec_;
            }
        }

        if (tAmp_ > 0.0005f) {
            float f = tBase_ + tPit_ * tSwp_;
            tPh_ += f / SAMPLE_RATE;
            if (tPh_ >= 1.0f) tPh_ -= 1.0f;
            percSum += fastTanh(fastSin01(tPh_) * 1.30f) * tAmp_;
            tPit_ *= 0.9960f;
            tAmp_ *= 0.99915f;
        }

        if (pAmp_ > 0.0005f) {
            pPh1_ += pFreq1_ / SAMPLE_RATE; if (pPh1_ >= 1.0f) pPh1_ -= 1.0f;
            pPh2_ += pFreq2_ / SAMPLE_RATE; if (pPh2_ >= 1.0f) pPh2_ -= 1.0f;
            float mod = fastSin01(pPh2_) * ((pGenre_ == 2) ? (0.45f * pAmp_) : 0.14f);
            percSum += fastSin01(pPh1_ + mod) * pAmp_;
            pAmp_ *= pDec_;
        }

        outKick = kickSum;
        outPerc = percSum;
    }

private:
    float kPh_ = 0, kAmp_ = 0, kPit_ = 0, kAtk_ = 0, kBase_ = 50, kSwp_ = 140, kDec_ = 0.99945f;
    float sPh_ = 0, sAmp_ = 0, sTone_ = 0, sFreq_ = 195, sDec_ = 0.9985f;
    float hPh_ = 0, hAmp_ = 0, hDec_ = 0.994f;
    float tPh_ = 0, tAmp_ = 0, tPit_ = 0, tBase_ = 120, tSwp_ = 120;
    float pPh1_ = 0, pPh2_ = 0, pAmp_ = 0, pFreq1_ = 440, pFreq2_ = 660, pDec_ = 0.9975f;
    uint8_t pGenre_ = 0;
    float prevW_ = 0, bp_ = 0;
    uint32_t rng_ = 12345u;

    bool     snAct_ = false, clAct_ = false, htAct_ = false, crAct_ = false;
    uint8_t  snSlot_ = 0, htSlot_ = 3;
    uint32_t snPos_ = 0, clPos_ = 0, htPos_ = 0, crPos_ = 0;
    float    snGain_ = 0.54f, clGain_ = 0.50f, htGain_ = 0.24f, crGain_ = 0.38f;
};

// ---------------- 2. БАСОВАЯ МАШИНА (MOOG + ACID 303) ----------------
class BassSynth {
public:
    void init() {
        flt_.init(SAMPLE_RATE);
        env_.init(SAMPLE_RATE);
        fltEnv_.init(SAMPLE_RATE);
        pSaw_ = pSub_ = pFm_ = 0.0f;
        curFreq_ = tgtFreq_ = 55.0f;
        accent_ = false;
    }

    void trigger(float midiNote, float vel, bool slide, bool acc, uint8_t genre) {
        tgtFreq_ = midiToFreq(midiNote);
        slide_   = slide;
        accent_  = acc;
        if (!slide_) curFreq_ = tgtFreq_;

        float dec = (genre == 2) ? (acc ? 0.36f : 0.22f) : ((genre == 0) ? 0.24f : 0.30f);
        env_.setTimes(0.003f, dec);
        env_.trigger(vel, slide);

        fltEnv_.setTimes(0.002f, acc ? 0.19f : 0.12f);
        fltEnv_.trigger(acc ? 1.0f : 0.65f, slide);
    }

    float process(float cut01, float growl01, uint8_t genre) {
        if (slide_) {
            float gSpd = (genre == 2) ? 0.0020f : 0.0025f;
            curFreq_ += (tgtFreq_ - curFreq_) * gSpd;
        }
        float env  = env_.process();
        float fEnv = fltEnv_.process();
        if (env < 0.0003f) return 0.0f;

        float gCurve = growl01 * (1.45f - 0.45f * growl01);
        float dt = clampf(curFreq_ / SAMPLE_RATE, 0.0001f, 0.4f);

        pFm_ += dt * 2.0f; if (pFm_ >= 1.0f) pFm_ -= 1.0f;
        float fm = fastSin01(pFm_) * (gCurve * 0.42f);

        pSaw_ += dt; if (pSaw_ >= 1.0f) pSaw_ -= 1.0f;
        pSub_ += dt; if (pSub_ >= 1.0f) pSub_ -= 1.0f;

        float saw = (2.0f * pSaw_ - 1.0f) - polyBlep(dt, pSaw_);
        float sub = fastSin01(pSub_ + fm);
        float raw = 0.0f;

        if (genre == 2) {
            float pHalf = pSaw_ + 0.5f; if (pHalf >= 1.0f) pHalf -= 1.0f;
            float sq = ((pSaw_ < 0.5f) ? 1.0f : -1.0f) + polyBlep(dt, pSaw_) - polyBlep(dt, pHalf);
            raw = sq * 0.48f + saw * 0.36f + sub * 0.36f;
        } else {
            raw = saw * 0.56f + sub * 0.54f;
        }

        if (gCurve > 0.03f) {
            float fold = fastSin01(raw * (0.20f + gCurve * 0.55f)) * 0.85f;
            float grit = fastTanh(raw * (1.5f + gCurve * 3.0f) + 0.15f * raw * raw);
            raw = raw * (1.0f - gCurve * 0.55f) + (fold * 0.55f + grit * 0.45f) * gCurve;
        }

        if ((cnt_++ & 7) == 0) {
            float baseCut = 80.0f * powf(48.0f, cut01);
            float dynCut, res;
            if (genre == 2) {
                float accBoost = accent_ ? 1400.0f : 550.0f;
                dynCut = clampf(baseCut * 0.65f + gCurve * 550.0f + fEnv * (accBoost + baseCut * 1.45f), 85.0f, 7200.0f);
                res    = clampf(0.42f + gCurve * 0.38f + (accent_ ? 0.08f : 0.0f), 0.35f, 0.85f);
            } else {
                dynCut = clampf(baseCut + gCurve * 680.0f + env * (260.0f + baseCut * 1.15f), 75.0f, 6800.0f);
                res    = clampf(0.18f + gCurve * 0.60f, 0.16f, 0.80f);
            }
            flt_.setParams(dynCut, res);
        }

        return flt_.process(raw) * env;
    }

private:
    MoogLadder flt_;
    AdEnv      env_, fltEnv_;
    float pSaw_ = 0, pSub_ = 0, pFm_ = 0;
    float curFreq_ = 55.0f, tgtFreq_ = 55.0f;
    bool  slide_ = false, accent_ = false;
    uint8_t cnt_ = 0;
};

// ---------------- 3. ОСНОВНОЙ СИНТЕЗАТОР (0: SAW / 1: ACID + HARD-SYNC / 2: MELODIC PLUCK) ----------------
class LeadSynthDuo {
public:
    void init() {
        flt_.init(SAMPLE_RATE);
        envMain_.init(SAMPLE_RATE);
        envFilt_.init(SAMPLE_RATE);
        envResp_.init(SAMPLE_RATE);
        p1_ = p2_ = p3_ = pResp_ = lfoPh_ = 0.0f;
        curFreq_ = tgtFreq_ = 220.0f;
        respFreq_ = 330.0f;
        rng_ = 0x7A319C55u;
        acdHp_ = 0.0f;
        plkHarmEnv_ = plkClickEnv_ = plkHp_ = 0.0f;
    }

    void triggerMain(float midiNote, float vel, bool hold, bool slide, uint8_t eng, uint8_t genre) {
        tgtFreq_ = midiToFreq(midiNote);
        slide_   = slide;
        if (!slide_) curFreq_ = tgtFreq_;

        if (eng == 0) {
            // 0: SUPERSAW
            float dec = (genre == 0) ? 0.28f : ((genre == 1) ? 0.48f : 0.58f);
            if (hold) dec *= 1.45f;
            envMain_.setTimes(0.004f, dec);
            envMain_.trigger(vel, hold);
            envFilt_.setTimes(0.005f, dec * 0.85f);
            envFilt_.trigger(vel, hold);
        } else if (eng == 1) {
            // 1: ACID 303 + HARD-SYNC LEAD
            float dec = (genre == 0) ? 0.24f : ((genre == 1) ? 0.34f : 0.40f);
            if (hold) dec *= 1.50f;
            envMain_.setTimes(0.003f, dec);
            envMain_.trigger(vel, hold || slide);

            float fDec = (genre == 0) ? 0.13f : 0.18f;
            envFilt_.setTimes(0.002f, fDec);
            envFilt_.trigger(vel, slide);
        } else {
            // 2: CLEAN MELODIC PLUCK
            float dec = (genre == 0) ? 0.15f : ((genre == 1) ? 0.22f : 0.25f);
            if (hold) dec *= 1.55f;
            envMain_.setTimes(0.002f, dec);
            envMain_.trigger(vel, false);

            float fDec = (genre == 0) ? 0.085f : 0.125f;
            envFilt_.setTimes(0.0015f, fDec);
            envFilt_.trigger(vel, false);

            plkHarmEnv_  = vel;
            plkClickEnv_ = vel;
        }
    }

    void triggerResp(float midiNote, float vel, uint8_t eng) {
        respFreq_ = midiToFreq(midiNote);
        if (eng == 1) {
            envResp_.setTimes(0.006f, 0.24f);
            envResp_.trigger(vel, false);
        } else if (eng == 2) {
            envResp_.setTimes(0.004f, 0.17f);
            envResp_.trigger(vel, false);
        } else {
            envResp_.setTimes(0.014f, 0.34f);
            envResp_.trigger(vel, false);
        }
    }

    float process(uint8_t eng, float cut01, float timb01, float tens01, float growl01,
                  float leadVol, float respVol) {
        if (eng == 1) {
            return processAcidSync(cut01, timb01, tens01, growl01, leadVol, respVol);
        }
        if (eng == 2) {
            return processPluck(cut01, timb01, tens01, growl01, leadVol, respVol);
        }
        return processSupersaw(cut01, timb01, tens01, leadVol, respVol);
    }

private:
    inline float nextWhite() {
        rng_ = rng_ * 1664525u + 1013904223u;
        return (float)((int32_t)rng_) * 4.656612e-10f;
    }

    // ---------------- ДВИЖОК 0: SUPERSAW ----------------
    float processSupersaw(float cut01, float timb01, float tens01, float leadVol, float respVol) {
        if (slide_) {
            curFreq_ += (tgtFreq_ - curFreq_) * 0.0026f;
        }

        float aMain = envMain_.process();
        float fEnv  = envFilt_.process();
        float aResp = envResp_.process();

        float rawMain = 0.0f;
        if (aMain > 0.0003f && leadVol > 0.001f) {
            float dt  = clampf(curFreq_ / SAMPLE_RATE, 0.0001f, 0.45f);
            float det = 0.0015f + timb01 * 0.012f;
            float dt2 = dt * (1.0f + det);
            float dt3 = dt * (1.0f - det * 0.95f);
            p1_ += dt;  if (p1_ >= 1.0f) p1_ -= 1.0f;
            p2_ += dt2; if (p2_ >= 1.0f) p2_ -= 1.0f;
            p3_ += dt3; if (p3_ >= 1.0f) p3_ -= 1.0f;

            float s1 = (2.0f * p1_ - 1.0f) - polyBlep(dt,  p1_);
            float s2 = (2.0f * p2_ - 1.0f) - polyBlep(dt2, p2_);
            float s3 = (2.0f * p3_ - 1.0f) - polyBlep(dt3, p3_);
            rawMain = (s1 * 0.42f + s2 * 0.30f + s3 * 0.30f) * aMain * 0.85f * leadVol;
        }

        float rawResp = 0.0f;
        if (aResp > 0.0003f && respVol > 0.001f) {
            float dtR = clampf(respFreq_ / SAMPLE_RATE, 0.0001f, 0.45f);
            pResp_ += dtR; if (pResp_ >= 1.0f) pResp_ -= 1.0f;
            float tri  = 1.0f - 4.0f * fabsf(pResp_ - 0.5f);
            float sinv = fastSin01(pResp_);
            rawResp = (tri * 0.48f + sinv * 0.52f) * aResp * 0.40f * respVol;
        }

        if ((cnt_++ & 7) == 0) {
            lfoPh_ += ((0.22f + tens01 * 0.32f) * 8.0f) / SAMPLE_RATE;
            if (lfoPh_ >= 1.0f) lfoPh_ -= 1.0f;
            float lfo = fastSin01(lfoPh_) * (0.12f + tens01 * 0.36f);

            float baseCut = 120.0f * powf(62.0f, cut01);
            float dynCut  = clampf(baseCut * (1.0f + lfo * 0.55f) + fEnv * (340.0f + baseCut * 0.90f), 110.0f, 8600.0f);
            float res     = clampf(0.16f + tens01 * 0.32f, 0.14f, 0.52f);
            flt_.setParams(dynCut, res);
        }

        return flt_.process(rawMain + rawResp);
    }

    // ---------------- ДВИЖОК 1: ACID 303 + HARD-SYNC LEAD ----------------
    // 0% TIMB = булькающий TB-303 Acid; 100% TIMB = выразительный киберпанк Hard-Sync
    float processAcidSync(float cut01, float timb01, float tens01, float growl01,
                          float leadVol, float respVol) {
        if (slide_) {
            curFreq_ += (tgtFreq_ - curFreq_) * 0.0028f;
        }

        float aMain = envMain_.process();
        float fEnv  = envFilt_.process();
        float aResp = envResp_.process();

        if (aMain < 0.0003f && aResp < 0.0003f) {
            acdHp_ *= 0.95f;
            return 0.0f;
        }

        float rawMain = 0.0f;
        if (aMain > 0.0003f && leadVol > 0.001f) {
            float dt       = clampf(curFreq_ / SAMPLE_RATE, 0.0002f, 0.42f);
            float syncMult = 1.0f + timb01 * 2.1f + fEnv * (0.25f + timb01 * 1.55f);
            float dtSync   = clampf(dt * syncMult, 0.0002f, 0.46f);

            p1_ += dt;
            p2_ += dtSync;
            if (p1_ >= 1.0f) {
                p1_ -= 1.0f;
                // Дробный сброс фазы ведомого осциллятора (классический аналоговый Hard-Sync без джиттера)
                float rst = p1_ * syncMult;
                p2_ = rst - (float)((int)rst);
            } else if (p2_ >= 1.0f) {
                p2_ -= 1.0f;
            }

            p3_ += dt * 0.5f;
            if (p3_ >= 1.0f) p3_ -= 1.0f;

            float saw1  = (2.0f * p1_ - 1.0f) - polyBlep(dt, p1_);
            float pHalf = p1_ + 0.5f;
            if (pHalf >= 1.0f) pHalf -= 1.0f;
            float sq1   = ((p1_ < 0.5f) ? 1.0f : -1.0f) + polyBlep(dt, p1_) - polyBlep(dt, pHalf);

            float acidCore = saw1 * 0.56f + sq1 * 0.44f;
            float syncWave = (2.0f * p2_ - 1.0f) * 0.62f + fastSin01(p2_) * 0.38f;
            float subBody  = fastSin01(p3_) * 0.22f;

            float syncMix = clampf(timb01 * 1.10f, 0.0f, 0.84f);
            float osc     = acidCore * (1.0f - syncMix * 0.58f) + syncWave * syncMix + subBody;
            rawMain = osc * aMain * 0.72f * leadVol;
        }

        float rawResp = 0.0f;
        if (aResp > 0.0003f && respVol > 0.001f) {
            float dtR = clampf(respFreq_ / SAMPLE_RATE, 0.0002f, 0.44f);
            pResp_ += dtR; if (pResp_ >= 1.0f) pResp_ -= 1.0f;
            float triR = 1.0f - 4.0f * fabsf(pResp_ - 0.5f);
            rawResp = (triR * 0.52f + fastSin01(pResp_) * 0.48f) * aResp * 0.40f * respVol;
        }

        if ((cnt_++ & 7) == 0) {
            float baseCut = 110.0f * powf(36.0f, cut01); // 110..3960 Гц
            float envSpan = 850.0f + cut01 * 2900.0f + tens01 * 1500.0f;
            float dynCut  = clampf(baseCut + fEnv * envSpan, 100.0f, 8200.0f);
            float res     = clampf(0.28f + tens01 * 0.28f + growl01 * 0.14f, 0.24f, 0.64f);
            flt_.setParams(dynCut, res);
        }

        float filt = flt_.process(rawMain + rawResp);

        // Обрез мути ниже ~170 Гц -> кислотный лид пробивает микс, не конфликтуя с басом
        acdHp_ = sanitize(acdHp_ + (filt - acdHp_) * 0.024f);
        float clean = filt - acdHp_;

        return fastTanh(clean * (1.10f + growl01 * 0.50f)) * 0.80f;
    }

    // ---------------- ДВИЖОК 2: PLK (ЧИСТЫЙ МЕЛОДИЧЕСКИЙ ПЛАК) ----------------
    float processPluck(float cut01, float timb01, float tens01, float growl01,
                       float leadVol, float respVol) {
        if (slide_) {
            curFreq_ += (tgtFreq_ - curFreq_) * 0.0030f;
        }

        float aMain = envMain_.process();
        float fEnv  = envFilt_.process();
        float aResp = envResp_.process();

        if (aMain < 0.0003f && aResp < 0.0003f) {
            plkHp_ *= 0.95f;
            return 0.0f;
        }

        float rawMain = 0.0f;
        if (aMain > 0.0003f && leadVol > 0.001f) {
            float dt  = clampf(curFreq_ / SAMPLE_RATE, 0.0002f, 0.44f);
            float det = 0.0015f + timb01 * 0.0055f;
            float dt2 = dt * (1.0f + det);
            float dt3 = clampf(dt * ((timb01 > 0.65f) ? 3.0f : 2.0f), 0.0002f, 0.46f);

            p1_ += dt;  if (p1_ >= 1.0f) p1_ -= 1.0f;
            p2_ += dt2; if (p2_ >= 1.0f) p2_ -= 1.0f;
            p3_ += dt3; if (p3_ >= 1.0f) p3_ -= 1.0f;

            float tri1 = 1.0f - 4.0f * fabsf(p1_ - 0.5f);
            float saw1 = (2.0f * p1_ - 1.0f) - polyBlep(dt,  p1_);
            float saw2 = (2.0f * p2_ - 1.0f) - polyBlep(dt2, p2_);
            float harm = fastSin01(p3_) * plkHarmEnv_;

            float sawBlend = clampf(timb01 * 1.4f, 0.0f, 1.0f);
            float body  = tri1 * (1.0f - sawBlend * 0.65f) + (saw1 * 0.55f + saw2 * 0.45f) * (sawBlend * 0.65f);
            float spark = harm * (0.14f + timb01 * 0.40f);

            float click = 0.0f;
            if (plkClickEnv_ > 0.002f) {
                click = nextWhite() * plkClickEnv_ * (0.05f + cut01 * 0.06f);
                plkClickEnv_ *= 0.955f;
            }
            plkHarmEnv_ *= 0.99935f;

            rawMain = (body * 0.72f + spark + click) * aMain * leadVol;
        }

        float rawResp = 0.0f;
        if (aResp > 0.0003f && respVol > 0.001f) {
            float dtR = clampf(respFreq_ / SAMPLE_RATE, 0.0002f, 0.44f);
            pResp_ += dtR; if (pResp_ >= 1.0f) pResp_ -= 1.0f;
            float triR = 1.0f - 4.0f * fabsf(pResp_ - 0.5f);
            rawResp = (triR * 0.50f + fastSin01(pResp_) * 0.50f) * aResp * 0.36f * respVol;
        }

        if ((cnt_++ & 7) == 0) {
            float baseCut = 180.0f * powf(24.0f, cut01);
            float envSpan = 900.0f + cut01 * 3800.0f + timb01 * 1600.0f;
            float dynCut  = clampf(baseCut + fEnv * envSpan, 160.0f, 8400.0f);
            float res     = clampf(0.14f + tens01 * 0.24f + growl01 * 0.16f, 0.12f, 0.48f);
            flt_.setParams(dynCut, res);
        }

        float filt = flt_.process(rawMain + rawResp);

        plkHp_ = sanitize(plkHp_ + (filt - plkHp_) * 0.030f);
        float clean = filt - plkHp_;

        return fastTanh(clean * (1.05f + growl01 * 0.35f)) * 0.78f;
    }

    MoogLadder flt_;
    AdEnv      envMain_, envFilt_, envResp_;
    float p1_ = 0, p2_ = 0, p3_ = 0, pResp_ = 0, lfoPh_ = 0;
    float curFreq_ = 220.0f, tgtFreq_ = 220.0f, respFreq_ = 330.0f;
    bool  slide_ = false;
    uint8_t  cnt_ = 0;
    uint32_t rng_ = 12345u;

    float acdHp_ = 0.0f;
    float plkHarmEnv_ = 0.0f, plkClickEnv_ = 0.0f, plkHp_ = 0.0f;
};

// ---------------- 4. ПОЛИФОНИЧЕСКИЙ 3-НОТНЫЙ СТАБ (4-Й ГОЛОС) ----------------
class ChordStabSynth {
public:
    void init() {
        env_.init(SAMPLE_RATE);
        for (int k = 0; k < 3; k++) {
            ph_[k] = 0.0f;
            dt_[k] = 220.0f / SAMPLE_RATE;
        }
        lp1_ = lp2_ = 0.0f;
    }

    void trigger(const float midi[3], float vel, uint8_t genre) {
        static const float DETUNE[3] = {0.9982f, 1.0000f, 1.0022f};
        for (int k = 0; k < 3; k++) {
            dt_[k] = clampf((midiToFreq(midi[k]) * DETUNE[k]) / SAMPLE_RATE, 0.0001f, 0.42f);
        }
        float atk = (genre == 1) ? 0.022f : 0.007f;
        float dec = (genre == 0) ? 0.34f : ((genre == 1) ? 0.85f : 0.55f);
        env_.setTimes(atk, dec);
        env_.trigger(vel, false);
    }

    float process(float cut01) {
        float a = env_.process();
        if (a < 0.0003f) return 0.0f;

        float sum = 0.0f;
        for (int k = 0; k < 3; k++) {
            ph_[k] += dt_[k];
            if (ph_[k] >= 1.0f) ph_[k] -= 1.0f;
            float tri = 1.0f - 4.0f * fabsf(ph_[k] - 0.5f);
            float saw = 2.0f * ph_[k] - 1.0f;
            sum += tri * 0.62f + saw * 0.38f;
        }
        sum *= 0.333f;

        float alpha = clampf(0.035f + cut01 * 0.22f + a * 0.14f, 0.03f, 0.45f);
        lp1_ = sanitize(lp1_ + (sum - lp1_) * alpha);
        lp2_ = sanitize(lp2_ + (lp1_ - lp2_) * alpha);
        return lp2_ * a * 0.44f;
    }

private:
    AdEnv env_;
    float ph_[3] = {0, 0, 0};
    float dt_[3] = {0.005f, 0.006f, 0.0075f};
    float lp1_ = 0.0f, lp2_ = 0.0f;
};

// ---------------- ОБЪЕДИНЕННЫЙ ДВИЖОК ESP #1 ----------------
class SoundEngineEsp1 {
public:
    void init() {
        drums_.init();
        bass_.init();
        synth_.init();
        chord_.init();
        subBass_.init();
        drone_.init();
        droneMix_          = 0.0f;
        macroCutTarget_    = 0.0f;
        macroCutSmooth_    = 0.0f;
        macroEnergyTarget_ = 0.55f;
        macroEnergySmooth_ = 0.55f;
        dropBoostEnv_      = 0.0f;
    }

    void applyStep(const StepTriggers& tr, const ControlSnapshot& c, volatile uint8_t& kickSeq) {
        macroCutTarget_    = tr.macroCutMod;
        macroEnergyTarget_ = tr.macroEnergy;

        if (tr.dropImpact) {
            dropBoostEnv_ = 1.0f;
        }

        if (tr.droneActive) {
            drone_.onStep(tr.droneRootMidi, tr.droneChordSemi, tr.droneScaleId, (uint8_t)c.tens);
        }

        if (tr.kick) {
            drums_.triggerKick(tr.kickVel, c.genre);
            kickSeq = kickSeq + 1;
        }
        if (tr.snare)     drums_.triggerSnare(tr.snareVel, c.genre);
        if (tr.clap)      drums_.triggerClap(tr.clapVel);
        if (tr.hatClosed) drums_.triggerHat(tr.hatVel, false, c.genre);
        if (tr.hatOpen)   drums_.triggerHat(tr.hatVel, true,  c.genre);
        if (tr.crash)     drums_.triggerCrash(tr.dropImpact ? 1.0f : 0.92f);
        if (tr.tom)       drums_.triggerTom(tr.tomVel, tr.tomPitch);
        if (tr.perc)      drums_.triggerPerc(tr.percVel, tr.percPitch, c.genre);

        if (tr.bassTrig)  bass_.trigger(tr.bassMidi, tr.bassVel, tr.bassSlide, tr.bassAcc, c.genre);

        if (tr.leadTrig) {
            synth_.triggerMain(tr.leadMidi, tr.leadVel, tr.leadHold, tr.leadSlide, c.eng, c.genre);
        }
        if (tr.respTrig) {
            synth_.triggerResp(tr.respMidi, tr.respVel, c.eng);
        }
        if (tr.chordTrig) {
            chord_.trigger(tr.chordMidi, tr.chordVel, c.genre);
        }
    }

    void renderSample(const ControlSnapshot& c, float& outL, float& outR) {
        macroCutSmooth_    += (macroCutTarget_    - macroCutSmooth_)    * 0.0005f;
        macroEnergySmooth_ += (macroEnergyTarget_ - macroEnergySmooth_) * 0.0005f;
        if (dropBoostEnv_ > 0.0005f) dropBoostEnv_ *= 0.99990f;
        else dropBoostEnv_ = 0.0f;

        bool isDrone = (c.dkill != 0 && c.shim >= 25);
        float targetDrone = isDrone ? 1.0f : 0.0f;
        droneMix_ += (isDrone ? 0.000035f : 0.00028f) * (targetDrone - droneMix_);

        float cut01   = clampf(c.cut * 0.01f + macroCutSmooth_ + dropBoostEnv_ * 0.24f, 0.0f, 1.0f);
        float growl01 = c.growl * 0.01f;
        float timb01  = c.timb  * 0.01f;
        float tens01  = c.tens  * 0.01f;

        // Индивидуальные громкости всех дорожек (0..200% через TAP + энкодер)
        float drumVol  = clampf((float)c.drumGain  * 0.01f, 0.0f, 2.00f) * (1.0f + dropBoostEnv_ * 0.22f);
        float bassVol  = clampf((float)c.bassGain  * 0.01f, 0.0f, 2.00f);
        float leadVol  = clampf((float)c.leadGain  * 0.01f, 0.0f, 2.00f);
        float chordVol = clampf((float)c.chordGain * 0.01f, 0.0f, 2.00f);
        float respVol  = clampf((float)c.respGain  * 0.01f, 0.0f, 2.00f);
        float droneVol = clampf((float)c.droneGain * 0.01f, 0.0f, 2.00f);

        float kickSig = 0.0f, percSig = 0.0f;
        drums_.process(growl01, kickSig, percSig);

        float bSig = c.soloHold ? 0.0f : bass_.process(cut01, growl01, c.genre);
        float sSig = c.soloHold ? 0.0f : synth_.process(c.eng, cut01, timb01, tens01, growl01, leadVol, respVol);
        float cSig = c.soloHold ? 0.0f : chord_.process(cut01);

        float droneSubL = 0.0f, dronePadR = 0.0f;
        if (droneMix_ > 0.001f && !c.soloHold) {
            drone_.render(c, macroEnergySmooth_, droneSubL, dronePadR);
        }

        // ШИНА L: Бочка + Бас + Саб дрона + Перкуссия
        float dryBass = bSig * 0.84f * bassVol * (1.0f - droneMix_ * 0.92f) +
                        droneSubL * droneVol * droneMix_;
        float lowRaw  = kickSig * drumVol * 0.84f + dryBass;
        float subAmt  = 0.48f + growl01 * 0.38f + dropBoostEnv_ * 0.28f;
        float lowBus  = subBass_.process(lowRaw, subAmt);

        float drumTop = percSig * drumVol * 0.82f;
        outL = fastTanh((lowBus + drumTop) * 0.88f);

        // ШИНА R: Лид + Ответ + Аккордовые стабы <-> Пэд дрона
        float synthKeep  = c.arpHold ? 0.85f : (1.0f - droneMix_ * 0.92f);
        float chordScale = (c.eng == 2) ? 0.42f : ((c.eng == 1) ? 0.46f : 0.56f);
        float normR      = sSig * 0.86f * synthKeep +
                           cSig * chordVol * (chordScale + 0.10f * macroEnergySmooth_) * (1.0f - droneMix_ * 0.92f);
        outR = fastTanh((normR + dronePadR * droneVol * droneMix_) * 0.88f);
    }

private:
    DrumSynth      drums_;
    BassSynth      bass_;
    LeadSynthDuo   synth_;
    ChordStabSynth chord_;
    VirtualSubBass subBass_;
    CinematicDrone drone_;

    float droneMix_          = 0.0f;
    float macroCutTarget_    = 0.0f;
    float macroCutSmooth_    = 0.0f;
    float macroEnergyTarget_ = 0.55f;
    float macroEnergySmooth_ = 0.55f;
    float dropBoostEnv_      = 0.0f;
};