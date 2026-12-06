#pragma once
#include <Arduino.h>
#include <math.h>
#include "dsp_common.h"
#include "protocol.h"
#include "vox_samples.h"

struct FxControl {
    float   shim01    = 0.24f;
    float   echo01    = 0.28f;
    float   pump01    = 0.45f;
    float   ghost01   = 0.0f;
    float   low01     = 0.5f;
    float   mid01     = 0.5f;
    float   high01    = 0.5f;
    float   vol01     = 0.25f;
    float   voxGain   = 1.0f; // 0.40..2.20 (TAP + VOX)
    float   bpm       = 112.0f;
    uint8_t rootNote  = 45;
    uint8_t spaceMode = 0;
    uint8_t fxoff     = 0;
    uint8_t drv       = 0;
    uint8_t btnMask   = 0;
    uint8_t kickSeq   = 0;
    uint8_t voxIdx    = 0;
    uint8_t voxSeq    = 0;
};

class CyberFxEngine {
public:
    static constexpr size_t ECHO_LEN  = 32768;
    static constexpr size_t ECHO_MASK = ECHO_LEN - 1;
    static constexpr size_t CAP_LEN   = 32768;
    static constexpr size_t CAP_MASK  = CAP_LEN - 1;
    static constexpr size_t SHIM_LEN  = 2048;
    static constexpr size_t SHIM_MASK = SHIM_LEN - 1;
    static constexpr size_t WARP_LEN  = 512;
    static constexpr size_t WARP_MASK = WARP_LEN - 1;

    // At 22.05 kHz these yield a spacious 68..108 ms hall instead of a tinny 34..54 ms metallic ring
    static constexpr size_t C1_LEN = 1499, C2_LEN = 1787, C3_LEN = 2089, C4_LEN = 2381;
    static constexpr size_t A1_LEN = 347,  A2_LEN = 521;

    static constexpr float INV_32000 = 1.0f / 32000.0f;

    void init() {
        eq_.init(SAMPLE_RATE);
        hpf_.init(75.0f, SAMPLE_RATE);
        limiter_.init(SAMPLE_RATE);

        memset(echoBuf_, 0, sizeof(echoBuf_));
        memset(capBuf_,  0, sizeof(capBuf_));
        memset(shimBuf_, 0, sizeof(shimBuf_));
        memset(warpBuf_, 0, sizeof(warpBuf_));
        memset(cBuf0_, 0, sizeof(cBuf0_));
        memset(cBuf1_, 0, sizeof(cBuf1_));
        memset(cBuf2_, 0, sizeof(cBuf2_));
        memset(cBuf3_, 0, sizeof(cBuf3_));
        memset(aBuf0_, 0, sizeof(aBuf0_));
        memset(aBuf1_, 0, sizeof(aBuf1_));

        cPtr_[0] = cBuf0_; cLen_[0] = C1_LEN;
        cPtr_[1] = cBuf1_; cLen_[1] = C2_LEN;
        cPtr_[2] = cBuf2_; cLen_[2] = C3_LEN;
        cPtr_[3] = cBuf3_; cLen_[3] = C4_LEN;
        aPtr_[0] = aBuf0_; aLen_[0] = A1_LEN;
        aPtr_[1] = aBuf1_; aLen_[1] = A2_LEN;

        for (int i = 0; i < 256; i++) {
            uint8_t u = (uint8_t)(~i);
            int sign = (u & 0x80);
            int exp  = (u >> 4) & 0x07;
            int mant = u & 0x0F;
            int t = (((mant << 3) + 0x84) << exp) - 0x84;
            int16_t pcm = (int16_t)(sign ? -t : t);
            ulawLut_[i] = (float)pcm * (1.0f / 32768.0f);
        }

        constexpr float VIZ_SR = SAMPLE_RATE * 0.25f;
        static const float BAND_HZ[16] = {
            65.0f, 90.0f, 125.0f, 175.0f,
            240.0f, 330.0f, 450.0f, 620.0f,
            850.0f, 1150.0f, 1550.0f, 2050.0f,
            2650.0f, 3300.0f, 3950.0f, 4600.0f
        };
        for (int b = 0; b < 16; b++) {
            float g = tanf(PI_F * BAND_HZ[b] / VIZ_SR);
            constexpr float k = 0.50f;
            bA1_[b]  = 1.0f / (1.0f + g * (g + k));
            bA2_[b]  = g * bA1_[b];
            bA3_[b]  = g * bA2_[b];
            bIc1_[b] = bIc2_[b] = bAcc_[b] = bSmooth_[b] = 0.0f;
        }
        memset(waveCap_,  0, sizeof(waveCap_));
        memset(lastWave_, 0, sizeof(lastWave_));
        waveWr_  = 0;
        bAccCnt_ = 0;

        shDel1_        = 512.0f;
        shimInPrev_    = 0.0f;
        shimOutPrev_   = 0.0f;
        shimOutCur_    = 0.0f;
        shimPostLp_    = 0.0f;
        echoInPrev_    = 0.0f;
        echoOutPrev_   = 0.0f;
        echoOutCur_    = 0.0f;
        echoInHp_      = 0.0f;
        echoTgtDel_    = 8800.0f;
        echoDelSmooth_ = 8800.0f;
        fxHalfTick_    = false;

        drvInLp_       = 0.0f;
        scDec_         = 0.9994f;
        wetNorm_       = 1.0f;
        bootGain_      = 0.0f;
        fxRamp_        = 1.0f;
        fxMix_         = 1.0f;
        fxSqrt_        = 1.0f;
        drvMix_        = 0.0f;
        voxGainSmooth_ = 1.0f;
        ctrlDiv_       = 0;
        rng_           = 0x12345678u;
    }

    float process(float inL, float inR, const FxControl& c) {
        // Control-rate (every 16 samples): all divisions and sqrtf are moved out of the audio loop!
        if ((ctrlDiv_++ & 15) == 0) {
            constexpr float FX_FADE_STEP = 16.0f / (2.5f * SAMPLE_RATE);
            if (c.fxoff) {
                fxRamp_ = fmaxf(0.0f, fxRamp_ - FX_FADE_STEP);
            } else {
                fxRamp_ = fminf(1.0f, fxRamp_ + FX_FADE_STEP);
            }
            fxMix_  = fxRamp_ * fxRamp_ * (3.0f - 2.0f * fxRamp_);
            fxSqrt_ = (fxMix_ > 0.0001f) ? sqrtf(fxMix_) : 0.0f;

            float tgtDrv = c.drv ? 1.0f : 0.0f;
            drvMix_ += (tgtDrv - drvMix_) * 0.030f;

            voxGainSmooth_ += (clampf(c.voxGain, 0.40f, 2.20f) - voxGainSmooth_) * 0.055f;

            float volCurve = c.vol01 * c.vol01;
            volSmooth_ += (volCurve - volSmooth_) * 0.060f;

            float bpmSafe = clampf(c.bpm, 60.0f, 180.0f);
            float beatSec = 60.0f / bpmSafe;
            scDec_        = clampf(1.0f - (3.5f / (beatSec * 0.62f * SAMPLE_RATE)), 0.9985f, 0.9999f);

            // Dotted eighth (0.75 beat) at half sample rate 22.05 kHz
            float beatSamp22 = (SAMPLE_RATE * 0.5f) * beatSec;
            echoTgtDel_      = clampf(beatSamp22 * 0.75f, 600.0f, (float)(ECHO_LEN - 64));

            wetNorm_ = 1.0f / (1.0f + 0.55f * c.shim01 * c.echo01);
        }

        float effDrvMix = drvMix_ * fxMix_;

        bool stutDown = (c.btnMask & MASK_BTN_STUT) != 0;
        bool stopDown = (c.btnMask & MASK_BTN_STOP) != 0;
        bool riseDown = (c.btnMask & MASK_BTN_RISE) != 0;

        // ---------------- 0. DJ WASH-OUT RISER ENVELOPE ----------------
        if (riseDown && !c.fxoff) {
            wasRise_  = true;
            riseProg_ = fminf(1.0f, riseProg_ + (1.0f / (2.8f * SAMPLE_RATE)));
        } else {
            if (wasRise_ && riseProg_ > 0.16f && !c.fxoff) {
                dropEnv_ = clampf(0.32f + riseProg_ * 0.44f, 0.30f, 0.72f);
                dropPit_ = 1.0f;
                dropPh_  = 0.0f;
            }
            wasRise_  = false;
            riseProg_ = fmaxf(0.0f, riseProg_ - 0.0008f);
        }
        float rEff = riseProg_ * fxMix_;
        float r2   = rEff * rEff;

        // ---------------- 1. SIDECHAIN PUMP (0 divisions per sample) ----------------
        if (c.kickSeq != lastKickSeq_) {
            lastKickSeq_ = c.kickSeq;
            scEnv_  = 1.0f;
            scHold_ = 950;
        }
        if (scHold_ > 0) {
            scHold_--;
        } else if (scEnv_ > 0.0005f) {
            scEnv_ *= scDec_;
        } else {
            scEnv_ = 0.0f;
        }

        float scCurve   = scEnv_ * (1.85f - 0.85f * scEnv_);
        float pumpAmt   = clampf(c.pump01 * 0.96f, 0.0f, 0.96f) * fxMix_;
        float synthDuck = 1.0f - scCurve * pumpAmt;

        // ---------------- 2. GHOST ----------------
        float synthProc = inR;
        if (fxMix_ > 0.002f && c.ghost01 > 0.01f) {
            float gSig = processGhostCrusher(inR, c.ghost01);
            synthProc = inR * (1.0f - fxMix_) + gSig * fxMix_;
        }

        // ---------------- 3. VOX (CLEAN 40..220%, COMPLETELY OUTSIDE DRV) ----------------
        float voxRaw  = processVoxSample(c.voxSeq, c.voxIdx, (c.btnMask & MASK_BTN_VOX) != 0, c.rootNote);
        float voxDry  = 0.0f;
        float voxSend = 0.0f;
        if (voxRaw != 0.0f) {
            voxDry  = fastSoftClip(voxRaw * voxGainSmooth_ * 0.82f) * 0.98f;
            voxSend = fastSoftClip(voxRaw * clampf(voxGainSmooth_, 0.50f, 1.25f)) * 0.34f;
        }
        float absVox = fabsf(voxDry);
        if (absVox > voxActEnv_) {
            voxActEnv_ += (fminf(1.0f, absVox * 1.8f) - voxActEnv_) * 0.04f;
        } else {
            voxActEnv_ *= 0.9996f;
        }

        // ---------------- 4. SHIMMER HALL + ECHO AT 22.05 KHZ (2X LIGHTER AND NO TINNY RING!) ----------------
        float effShim = clampf(c.shim01 + r2 * 0.42f, 0.0f, 1.0f);
        float effEcho = clampf(c.echo01 + r2 * 0.32f, 0.0f, 1.0f);

        float shimFeed = (synthProc * 0.68f + inL * (r2 * 0.40f) + voxSend * 0.80f) * fxSqrt_;
        float echoFeed = (synthProc * 0.68f + inL * (r2 * 0.32f) + voxSend * 0.70f) * fxSqrt_;

        float shimWet, echoWet;
        fxHalfTick_ = !fxHalfTick_;
        if (fxHalfTick_) {
            float sAvg   = (shimFeed + shimInPrev_) * 0.5f;
            float eAvg   = (echoFeed + echoInPrev_) * 0.5f;
            shimInPrev_  = shimFeed;
            echoInPrev_  = echoFeed;

            shimOutPrev_ = shimOutCur_;
            echoOutPrev_ = echoOutCur_;

            shimOutCur_ = (effShim > 0.01f && fxSqrt_ > 0.001f)
                              ? (processShimmerReverb22k(sAvg, effShim) * fxSqrt_)
                              : (shimOutCur_ * 0.96f);

            echoOutCur_ = (effEcho > 0.01f && fxSqrt_ > 0.001f)
                              ? (processEcho22k(eAvg, effEcho) * fxSqrt_)
                              : (echoOutCur_ * 0.96f);

            shimWet = (shimOutPrev_ + shimOutCur_) * 0.5f;
            echoWet = (echoOutPrev_ + echoOutCur_) * 0.5f;
        } else {
            shimInPrev_ = shimFeed;
            echoInPrev_ = echoFeed;
            shimWet     = shimOutCur_;
            echoWet     = echoOutCur_;
        }

        // ---------------- 5. WARM ANALOG DRV (NO HARSH FIZZ OR IMD) ----------------
        float cleanCore = (inL * 0.64f) + (synthProc * synthDuck * 0.68f);
        float dryCore   = cleanCore;
        if (effDrvMix > 0.002f) {
            // Soften harsh highs before the saturator so hats and synth produce warm growl instead of fizz
            drvInLp_   += (cleanCore - drvInLp_) * 0.38f;
            float pre   = clampf(drvInLp_ * 2.45f, -1.8f, 1.8f);
            float asym  = pre + 0.08f * pre * pre - 0.02f;
            float sat   = fastSoftClip(asym);
            drvPostLp_ += (sat - drvPostLp_) * 0.34f;
            drvDc_     += (drvPostLp_ - drvDc_) * 0.002f;
            float driven = (drvPostLp_ - drvDc_) * 0.54f;
            dryCore = cleanCore * (1.0f - effDrvMix) + driven * effDrvMix;
        }

        // When DRV is on, shimmer backs off slightly to avoid muddying the overdrive
        float shimLvl   = 1.0f - effDrvMix * 0.38f;
        float tailDuck  = synthDuck + (1.0f - synthDuck) * fmaxf(voxActEnv_ * 0.68f, rEff * 0.80f);
        float fxWetGain = (0.72f - effDrvMix * 0.14f) + r2 * 0.22f;
        float wetBus    = fastSoftClip((shimWet * shimLvl + echoWet) * wetNorm_ * 0.85f) * tailDuck * fxWetGain;

        // During VOX, music ducks gently -> voice stays clear and punchy even with DRV ON
        float musicDuck = 1.0f - voxActEnv_ * (0.20f + effDrvMix * 0.16f);
        float prePunch  = (dryCore * (1.0f - r2 * 0.35f) + wetBus) * musicDuck + voxDry;

        // ---------------- 6. STUT, STOP + DJ WASH-OUT RISER SWEEP ----------------
        bool effStut = stutDown && (fxMix_ > 0.02f);
        bool effStop = stopDown && (fxMix_ > 0.02f);
        float mix = processStutterAndTapeStop(prePunch, effStut, effStop, c.bpm);
        mix = processRiserSweep(mix, rEff, r2, c.rootNote);
        if (fxMix_ < 0.999f) {
            mix = prePunch * (1.0f - fxMix_) + mix * fxMix_;
        }

        // ---------------- 7. EQ + 75 HZ HPF + LIMITER (CLEAN HEADROOM) ----------------
        eq_.setTargets(c.low01, c.mid01, c.high01);
        float sig = eq_.process(mix * 0.84f);
        sig = hpf_.process(sig);
        sig = limiter_.process(sig);

        float vizIn = (c.vol01 < 0.01f) ? 0.0f : sig;
        feedAnalyzer(vizIn, effStop);

        // ---------------- 8. ANTI-POP FADE-IN + VOLUME ----------------
        if (bootGain_ < 1.0f) {
            bootGain_ = fminf(1.0f, bootGain_ + (1.0f / (0.40f * SAMPLE_RATE)));
        }

        return sanitize(sig * volSmooth_ * bootGain_);
    }

    void snapshotVisualizer(uint8_t outSpec[16], int8_t outWave[32], bool stopFrozen) {
        float invCnt = (bAccCnt_ > 0) ? (1.0f / (float)bAccCnt_) : 0.0f;
        bAccCnt_ = 0;

        for (int b = 0; b < 16; b++) {
            if (!isfinite(bIc1_[b]) || !isfinite(bIc2_[b])) {
                bIc1_[b] = bIc2_[b] = 0.0f;
            }
            float avg  = bAcc_[b] * invCnt;
            bAcc_[b]   = 0.0f;
            float tilt = 1.65f + (float)b * 0.22f;
            float lvl  = clampf(sqrtf(fmaxf(0.0f, avg * tilt)) * 115.0f, 0.0f, 100.0f);
            if (stopFrozen) {
                bSmooth_[b] *= 0.92f;
            } else if (lvl > bSmooth_[b]) {
                bSmooth_[b] = bSmooth_[b] * 0.25f + lvl * 0.75f;
            } else {
                bSmooth_[b] *= 0.78f;
            }
            outSpec[b] = (uint8_t)(bSmooth_[b] + 0.5f);
        }

        if (!stopFrozen) {
            int start = 0;
            for (int i = 1; i < 64; i++) {
                if (waveCap_[i - 1] <= 0.0f && waveCap_[i] > 0.0f) {
                    start = i;
                    break;
                }
            }
            for (int k = 0; k < 32; k++) {
                float s = waveCap_[(start + k * 2) & 127];
                int v = (int)(clampf(s * 1.25f, -1.0f, 1.0f) * 100.0f);
                lastWave_[k] = (int8_t)v;
            }
        }
        memcpy(outWave, lastWave_, 32);
    }

private:
    // Ultra-fast smooth soft-clipper (0 divisions, C1-continuous, exact 1.0 for |x| >= 1.5)
    static inline float fastSoftClip(float x) {
        if (x >  1.5f) return  1.0f;
        if (x < -1.5f) return -1.0f;
        return x * (1.0f - 0.14814815f * x * x);
    }

    inline float nextWhite() {
        rng_ = rng_ * 1664525u + 1013904223u;
        return (float)((int32_t)rng_) * 4.656612e-10f;
    }

    inline void feedAnalyzer(float x, bool stopFrozen) {
        uint32_t w = waveWr_++;
        waveCap_[w & 127] = x;
        if (stopFrozen || (w & 3u) != 0u) return;
        for (int b = 0; b < 16; b++) {
            float v3 = x - bIc2_[b];
            float v1 = bA1_[b] * bIc1_[b] + bA2_[b] * v3;
            float v2 = bIc2_[b] + bA2_[b] * bIc1_[b] + bA3_[b] * v3;
            bIc1_[b] = 2.0f * v1 - bIc1_[b];
            bIc2_[b] = 2.0f * v2 - bIc2_[b];
            bAcc_[b] += fabsf(v1);
        }
        bAccCnt_++;
    }

    float processVoxSample(uint8_t voxSeq, uint8_t voxIdx, bool voxDown, uint8_t rootMidi) {
        if (NUM_VOX_SAMPLES == 0 || VOX_BANK[0].len == 0) {
            return processVoxCyber(voxDown, rootMidi);
        }

        if (voxSeq != lastVoxSeq_) {
            lastVoxSeq_ = voxSeq;
            uint8_t idx = (voxIdx < NUM_VOX_SAMPLES) ? voxIdx : 0;
            if (VOX_BANK[idx].len > 0) {
                voxCurIdx_  = idx;
                voxPhF_     = 0.0f;
                voxPlaying_ = true;
                voxSquelch_ = 480;
                voxTailSq_  = 0;
            }
        }

        float raw = 0.0f;
        if (voxSquelch_ > 0) {
            voxSquelch_--;
            raw += nextWhite() * 0.11f * ((float)voxSquelch_ * (1.0f / 480.0f));
        }

        if (voxPlaying_) {
            const VoxSample& vs = VOX_BANK[voxCurIdx_];
            uint32_t i0 = (uint32_t)voxPhF_;
            if (i0 + 1 >= vs.len) {
                voxPlaying_ = false;
                voxTailSq_  = 520;
            } else {
                float fr = voxPhF_ - (float)i0;
                float s0 = ulawLut_[vs.data[i0]];
                float s1 = ulawLut_[vs.data[i0 + 1]];
                raw += s0 + (s1 - s0) * fr;
                voxPhF_ += (VOX_SAMPLE_RATE / SAMPLE_RATE);
            }
        } else if (voxTailSq_ > 0) {
            voxTailSq_--;
            raw += nextWhite() * 0.08f * ((float)voxTailSq_ * (1.0f / 520.0f));
        } else {
            return 0.0f;
        }

        voxHp_ = sanitize(voxHp_ + (raw - voxHp_) * 0.045f);
        float hp = raw - voxHp_;
        voxLp_ = sanitize(voxLp_ + (hp - voxLp_) * 0.36f);
        return fastSoftClip(voxLp_ * 1.15f) * 0.50f;
    }

    float processGhostCrusher(float in, float amt) {
        warpBuf_[warpWr_] = (int16_t)(clampf(in, -0.96f, 0.96f) * 32000.0f);

        ghLfo_ += (1.6f + amt * 2.2f) / SAMPLE_RATE;
        if (ghLfo_ >= 1.0f) ghLfo_ -= 1.0f;
        float modDel = 140.0f + fastSin01(ghLfo_) * clampf(amt * 130.0f, 0.0f, 85.0f);

        float rdPos = (float)warpWr_ - modDel;
        if (rdPos < 0.0f) rdPos += (float)WARP_LEN;
        size_t iBase = (size_t)rdPos;
        size_t i0 = iBase & WARP_MASK;
        size_t i1 = (i0 + 1) & WARP_MASK;
        float  fr = rdPos - (float)iBase;
        float warbled = ((float)warpBuf_[i0] * (1.0f - fr) + (float)warpBuf_[i1] * fr) * INV_32000;
        warpWr_ = (warpWr_ + 1) & WARP_MASK;

        float out = warbled;

        if (amt > 0.35f) {
            float cNorm = clampf((amt - 0.35f) * (1.0f / 0.65f), 0.0f, 1.0f);
            int ds = 1 + (int)(cNorm * 13.0f);
            if (++crushCnt_ >= ds) {
                crushCnt_ = 0;
                float levels = 20.0f - cNorm * 14.5f;
                int q = (int)(warbled * levels + ((warbled >= 0.0f) ? 0.5f : -0.5f));
                crushHold_ = (float)q / levels;
            }
            float crushMix = clampf(cNorm * 1.15f, 0.0f, 0.92f);
            out = warbled * (1.0f - crushMix) + crushHold_ * crushMix;
        }

        if (amt > 0.75f) {
            float gNorm = (amt - 0.75f) * 4.0f;
            ghRingPh_ += (145.0f + gNorm * 220.0f) / SAMPLE_RATE;
            if (ghRingPh_ >= 1.0f) ghRingPh_ -= 1.0f;
            float ring = out * fastSin01(ghRingPh_);
            out = out * (1.0f - gNorm * 0.35f) + ring * (gNorm * 0.45f);
        }

        return sanitize(out);
    }

    // Spacious warm Shimmer hall (22.05 kHz): 0 divisions, smooth +12 without metallic +19
    float processShimmerReverb22k(float in, float amt) {
        float sens = amt * (1.45f - 0.45f * amt);

        // Cut mud below ~400 Hz before the hall and pitch shifter
        shInHp_ += (in - shInHp_) * 0.11f;
        float hiIn    = in - shInHp_;
        float pitchIn = fastSoftClip(hiIn * 0.75f + lastRev_ * 0.14f);
        shimBuf_[shimWr_] = (int16_t)(pitchIn * 31000.0f);

        // Smooth +12 octave shifter (93 ms window, S-curve crossfade = 0 clicks)
        constexpr float INV_SHIM = 2.0f / (float)SHIM_LEN;
        shDel1_ -= 1.0f;
        if (shDel1_ < 0.0f) shDel1_ += (float)SHIM_LEN;
        float d2 = shDel1_ + (float)(SHIM_LEN / 2);
        if (d2 >= (float)SHIM_LEN) d2 -= (float)SHIM_LEN;

        float u1 = 1.0f - fabsf(shDel1_ * INV_SHIM - 1.0f);
        float u2 = 1.0f - fabsf(d2      * INV_SHIM - 1.0f);
        float w1 = u1 * u1 * (3.0f - 2.0f * u1);
        float w2 = u2 * u2 * (3.0f - 2.0f * u2);

        size_t r1 = (shimWr_ + SHIM_LEN - (size_t)shDel1_) & SHIM_MASK;
        size_t r2 = (shimWr_ + SHIM_LEN - (size_t)d2)      & SHIM_MASK;
        float octUp = ((float)shimBuf_[r1] * w1 + (float)shimBuf_[r2] * w2) * INV_32000;

        shimWr_ = (shimWr_ + 1) & SHIM_MASK;

        float feed = hiIn * 0.56f + octUp * 0.48f;
        float fb   = clampf(0.56f + sens * 0.22f, 0.56f, 0.78f);
        constexpr float damp = 0.42f; // Silky HF damping (no tinny ring!)

        float combSum = 0.0f;
        for (int k = 0; k < 4; k++) {
            float y = (float)cPtr_[k][cIdx_[k]] * INV_32000;
            cLp_[k] = y * (1.0f - damp) + cLp_[k] * damp;
            float nxt = fastSoftClip(feed + cLp_[k] * fb);
            cPtr_[k][cIdx_[k]] = (int16_t)(nxt * 31000.0f);
            if (++cIdx_[k] >= cLen_[k]) cIdx_[k] = 0;
            combSum += y;
        }
        float rev = combSum * 0.26f;

        // 2 diffusers with dense 0.58 smearing -> smooth tail without metallic resonances
        for (int k = 0; k < 2; k++) {
            float bufOut = (float)aPtr_[k][aIdx_[k]] * INV_32000;
            float v = fastSoftClip(rev + bufOut * 0.58f);
            aPtr_[k][aIdx_[k]] = (int16_t)(v * 31000.0f);
            rev = bufOut - v * 0.58f;
            if (++aIdx_[k] >= aLen_[k]) aIdx_[k] = 0;
        }

        // Warm silky LPF ~2.4 kHz + DC blocker
        shimPostLp_ += (rev - shimPostLp_) * 0.42f;
        revDc_      += (shimPostLp_ - revDc_) * 0.008f;
        lastRev_     = sanitize(shimPostLp_ - revDc_);
        return lastRev_ * (sens * 0.92f);
    }

    // Clean analog tempo echo (22.05 kHz, 0 divisions)
    float processEcho22k(float in, float amt) {
        float sens = amt * (1.40f - 0.40f * amt);

        // Low-cut ~300 Hz at the echo input
        echoInHp_ += (in - echoInHp_) * 0.08f;
        float cleanIn = in - echoInHp_;

        echoDelSmooth_ += (echoTgtDel_ - echoDelSmooth_) * 0.003f;

        float rdPos = (float)echoWr_ - echoDelSmooth_;
        if (rdPos < 0.0f) rdPos += (float)ECHO_LEN;
        size_t iBase = (size_t)rdPos;
        size_t i0 = iBase & ECHO_MASK;
        size_t i1 = (i0 + 1) & ECHO_MASK;
        float  fr = rdPos - (float)iBase;

        float delayed = ((float)echoBuf_[i0] * (1.0f - fr) + (float)echoBuf_[i1] * fr) * INV_32000;

        // Analog bandpass filter in the feedback loop (330 Hz .. 2.2 kHz) -> repeats melt smoothly without mud
        echoLp_ += (delayed - echoLp_) * 0.40f;
        echoHp_ += (echoLp_ - echoHp_) * 0.09f;
        float fbSig = echoLp_ - echoHp_;

        float fbGain  = clampf(0.18f + sens * 0.44f, 0.16f, 0.62f);
        float toWrite = fastSoftClip(cleanIn * 0.60f + fbSig * fbGain);
        echoBuf_[echoWr_] = (int16_t)(toWrite * 31000.0f);
        echoWr_ = (echoWr_ + 1) & ECHO_MASK;

        return sanitize(delayed) * (sens * 0.78f);
    }

    float processStutterAndTapeStop(float in, bool stutDown, bool stopDown, float bpm) {
        if (!stutDown && tapeSpeed_ >= 0.99f) {
            capBuf_[capWr_] = (int16_t)(clampf(in, -0.96f, 0.96f) * 32000.0f);
            capWr_ = (capWr_ + 1) & CAP_MASK;
        }

        if (stopDown) {
            if (!wasStop_) {
                wasStop_    = true;
                tapeRd_     = (float)((capWr_ + CAP_LEN - 128) & CAP_MASK);
                tapeBudget_ = CAP_LEN - 512;
            }
            tapeSpeed_ = fmaxf(0.0f, tapeSpeed_ * (1.0f - 0.0000215f) - 0.0000056f);
            if (tapeBudget_ > 0) {
                capBuf_[capWr_] = (int16_t)(clampf(in, -0.96f, 0.96f) * 32000.0f);
                capWr_ = (capWr_ + 1) & CAP_MASK;
                tapeBudget_--;
            }
        } else {
            wasStop_   = false;
            tapeSpeed_ = fminf(1.0f, tapeSpeed_ + (1.0f / (0.55f * SAMPLE_RATE)));
        }

        if (tapeSpeed_ < 0.99f) {
            float tapeSig = 0.0f;
            if (tapeSpeed_ > 0.003f) {
                if (tapeRd_ < 0.0f) tapeRd_ += (float)CAP_LEN;
                size_t iBase = (size_t)tapeRd_;
                size_t i0 = iBase & CAP_MASK;
                size_t i1 = (i0 + 1) & CAP_MASK;
                float  fr = tapeRd_ - (float)iBase;
                float  s  = ((float)capBuf_[i0] * (1.0f - fr) + (float)capBuf_[i1] * fr) * INV_32000;
                tapeRd_ += tapeSpeed_;
                if (tapeRd_ >= (float)CAP_LEN) tapeRd_ -= (float)CAP_LEN;
                tapeSig = s * clampf(tapeSpeed_ * 6.0f, 0.0f, 1.0f);
            }
            if (!stopDown && tapeSpeed_ > 0.80f) {
                float blend = clampf((tapeSpeed_ - 0.80f) * 5.0f, 0.0f, 1.0f);
                return tapeSig * (1.0f - blend) + in * blend;
            }
            return tapeSig;
        }

        if (stutDown) {
            if (!wasStut_) {
                wasStut_      = true;
                stutHoldSamp_ = 0;
                float step16  = (SAMPLE_RATE * 60.0f) / (clampf(bpm, 60.0f, 180.0f) * 4.0f);
                stutLen_      = (size_t)clampf(step16 * 2.0f, 2200.0f, (float)(CAP_LEN - 256));
                stutStart_    = (capWr_ + CAP_LEN - stutLen_) & CAP_MASK;
                stutPos_      = 0;
            }
            stutHoldSamp_++;
            stutMix_ = fminf(1.0f, stutMix_ + 0.0015f);
        } else {
            wasStut_ = false;
            stutMix_ = fmaxf(0.0f, stutMix_ - 0.0009f);
        }

        if (stutMix_ > 0.001f && stutLen_ > 256) {
            size_t idx = (stutStart_ + stutPos_) & CAP_MASK;
            float s = (float)capBuf_[idx] * INV_32000;
            float win = 1.0f;
            if (stutPos_ < 128) win = (float)stutPos_ * (1.0f / 128.0f);
            else if (stutPos_ > stutLen_ - 128) win = (float)(stutLen_ - stutPos_) * (1.0f / 128.0f);

            if (++stutPos_ >= stutLen_) {
                stutPos_ = 0;
                float step16 = (SAMPLE_RATE * 60.0f) / (clampf(bpm, 60.0f, 180.0f) * 4.0f);
                if (stutHoldSamp_ > 38000)      stutLen_ = (size_t)clampf(step16 * 0.5f, 1200.0f, (float)(CAP_LEN - 256));
                else if (stutHoldSamp_ > 18000) stutLen_ = (size_t)clampf(step16,        1600.0f, (float)(CAP_LEN - 256));
            }
            return in * (1.0f - stutMix_) + (s * win) * stutMix_;
        }
        return in;
    }

    float processRiserSweep(float in, float rEff, float r2, uint8_t rootMidi) {
        float out = in;

        if (rEff > 0.004f) {
            if ((riseCoeffCnt_++ & 7) == 0) {
                float fc = 70.0f * powf(36.0f, r2);
                float g  = tanf(PI_F * clampf(fc, 65.0f, 3000.0f) / SAMPLE_RATE);
                riseK_   = 1.15f - r2 * 0.72f;
                riseA1_  = 1.0f / (1.0f + g * (g + riseK_));
                riseA2_  = g * riseA1_;
                riseA3_  = g * riseA2_;
                riseToneHz_ = midiToFreq((float)constrain((int)rootMidi + 12, 48, 66) + r2 * 12.0f);
            }

            float v3 = in - riseIc2_;
            float v1 = riseA1_ * riseIc1_ + riseA2_ * v3;
            float v2 = riseIc2_ + riseA2_ * riseIc1_ + riseA3_ * v3;
            riseIc1_ = sanitize(2.0f * v1 - riseIc1_);
            riseIc2_ = sanitize(2.0f * v2 - riseIc2_);
            float hpSwept = in - riseK_ * v1 - v2;

            float blend = clampf(rEff * 5.0f, 0.0f, 1.0f);
            out = in * (1.0f - blend) + hpSwept * blend;

            riseTonePh_ += riseToneHz_ / SAMPLE_RATE;
            if (riseTonePh_ >= 1.0f) riseTonePh_ -= 1.0f;
            float toneLift = fastSin01(riseTonePh_) * (r2 * 0.065f);

            float w = nextWhite();
            riseAirHp_ = sanitize(riseAirHp_ + (w - riseAirHp_) * 0.42f);
            float softAir = (w - riseAirHp_) * (r2 * 0.055f);

            out += toneLift + softAir;
        } else {
            riseIc1_ *= 0.90f;
            riseIc2_ *= 0.90f;
        }

        if (dropEnv_ > 0.001f) {
            float df = 48.0f + dropPit_ * 105.0f;
            dropPh_ += df / SAMPLE_RATE;
            if (dropPh_ >= 1.0f) dropPh_ -= 1.0f;
            out += fastSoftClip(fastSin01(dropPh_) * 1.35f) * dropEnv_ * 0.50f;
            dropPit_ *= 0.9980f;
            dropEnv_ *= 0.99962f;
        }
        return out;
    }

    float processVoxCyber(bool voxDown, uint8_t rootMidi) {
        if (voxDown && !wasVox_) {
            voxMode_ = (voxMode_ + 1) & 3;
            voxPos_  = 0;
            voxLen_  = (int)(0.70f * SAMPLE_RATE);
            voxSeed_ = rng_;
            voxPh_ = voxPh2_ = 0.0f;
            voxRootHz_ = midiToFreq((float)constrain((int)rootMidi, 36, 54));
        }
        wasVox_ = voxDown;
        if (voxPos_ >= voxLen_) return 0.0f;
        int pos = voxPos_++;
        float norm = (float)pos / (float)voxLen_;
        float env = expf(-norm * 4.5f);
        voxPh_ += (voxRootHz_ * 4.0f) / SAMPLE_RATE;
        if (voxPh_ >= 1.0f) voxPh_ -= 1.0f;
        return fastSin01(voxPh_) * env * 0.16f;
    }

    IsoEQ3        eq_;
    HpFilter75    hpf_;
    MasterLimiter limiter_;

    int16_t echoBuf_[ECHO_LEN];
    int16_t capBuf_[CAP_LEN];
    int16_t shimBuf_[SHIM_LEN];
    int16_t warpBuf_[WARP_LEN];
    int16_t cBuf0_[C1_LEN], cBuf1_[C2_LEN], cBuf2_[C3_LEN], cBuf3_[C4_LEN];
    int16_t aBuf0_[A1_LEN], aBuf1_[A2_LEN];

    int16_t* cPtr_[4] = {};
    int16_t* aPtr_[2] = {};
    size_t   cLen_[4] = {}, aLen_[2] = {};
    size_t   cIdx_[4] = {}, aIdx_[2] = {};
    float    cLp_[4]  = {};

    size_t echoWr_ = 0, capWr_ = 0, shimWr_ = 0, warpWr_ = 0;
    bool   fxHalfTick_ = false;
    float  shDel1_ = 512.0f, shInHp_ = 0.0f, shimPostLp_ = 0.0f, revDc_ = 0.0f, lastRev_ = 0.0f;
    float  shimInPrev_ = 0.0f, shimOutPrev_ = 0.0f, shimOutCur_ = 0.0f;
    float  echoInPrev_ = 0.0f, echoOutPrev_ = 0.0f, echoOutCur_ = 0.0f;
    float  echoTgtDel_ = 8800.0f, echoDelSmooth_ = 8800.0f, echoInHp_ = 0.0f, echoLp_ = 0.0f, echoHp_ = 0.0f;

    uint8_t lastKickSeq_ = 0, ctrlDiv_ = 0;
    int     scHold_ = 0;
    float   scEnv_ = 0.0f, scDec_ = 0.9994f, wetNorm_ = 1.0f;
    float   drvInLp_ = 0.0f, drvPostLp_ = 0.0f, drvDc_ = 0.0f;
    float   volSmooth_ = 0.0f, bootGain_ = 0.0f, fxRamp_ = 1.0f, fxMix_ = 1.0f, fxSqrt_ = 1.0f, drvMix_ = 0.0f;
    float   voxGainSmooth_ = 1.0f;

    int     crushCnt_ = 0;
    float   crushHold_ = 0.0f, ghLfo_ = 0.0f, ghRingPh_ = 0.0f;

    bool     wasStut_ = false, wasStop_ = false, wasRise_ = false, wasVox_ = false;
    size_t   stutStart_ = 0, stutPos_ = 0, stutLen_ = 4096;
    uint32_t stutHoldSamp_ = 0, tapeBudget_ = 0;
    float    stutMix_ = 0.0f, tapeSpeed_ = 1.0f, tapeRd_ = 0.0f;

    uint8_t  riseCoeffCnt_ = 0;
    float    riseProg_ = 0.0f, riseA1_ = 0.0f, riseA2_ = 0.0f, riseA3_ = 0.0f, riseK_ = 1.0f;
    float    riseIc1_ = 0.0f, riseIc2_ = 0.0f, riseAirHp_ = 0.0f, riseTonePh_ = 0.0f, riseToneHz_ = 220.0f;
    float    dropEnv_ = 0.0f, dropPit_ = 0.0f, dropPh_ = 0.0f;

    float    ulawLut_[256];
    uint8_t  lastVoxSeq_ = 0, voxCurIdx_ = 0;
    bool     voxPlaying_ = false;
    float    voxPhF_ = 0.0f, voxHp_ = 0.0f, voxLp_ = 0.0f, voxActEnv_ = 0.0f;
    int      voxSquelch_ = 0, voxTailSq_ = 0;

    uint8_t  voxMode_ = 0;
    int      voxPos_ = 0, voxLen_ = 0;
    uint32_t voxSeed_ = 1u, rng_ = 12345u;
    float    voxPh_ = 0.0f, voxPh2_ = 0.0f, voxRootHz_ = 110.0f;

    float    bA1_[16], bA2_[16], bA3_[16];
    float    bIc1_[16], bIc2_[16], bAcc_[16], bSmooth_[16];
    float    waveCap_[128];
    int8_t   lastWave_[32];
    uint32_t waveWr_  = 0;
    uint16_t bAccCnt_ = 0;
};