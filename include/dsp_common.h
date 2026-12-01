#pragma once
#include <math.h>
#include <stdint.h>

constexpr float SAMPLE_RATE = 44100.0f;
constexpr float PI_F        = 3.14159265359f;
constexpr float TWO_PI_F    = 6.28318530718f;

inline float clampf(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

inline float sanitize(float x) {
    return isfinite(x) ? x : 0.0f;
}

// Табличный синус (LUT 1024 + линейная интерполяция)
inline float* getSinLut() {
    static float lut[1024];
    return lut;
}

inline void initDspTables() {
    float* lut = getSinLut();
    for (int i = 0; i < 1024; i++) {
        lut[i] = sinf(((float)i / 1024.0f) * TWO_PI_F);
    }
}

inline float fastSin01(float ph) {
    const float* lut = getSinLut();
    float f = ph * 1024.0f;
    int32_t i0 = (int32_t)f;
    if (f < 0.0f) i0--;
    float frac = f - (float)i0;
    float s0 = lut[i0 & 1023];
    float s1 = lut[(i0 + 1) & 1023];
    return s0 + (s1 - s0) * frac;
}

inline float fastTanh(float x) {
    if (x < -3.0f) return -1.0f;
    if (x >  3.0f) return  1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline float midiToFreq(float midiNote) {
    return 440.0f * powf(2.0f, (midiNote - 69.0f) * 0.0833333333f);
}

inline float polyBlep(float dt, float t) {
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

class MoogLadder {
public:
    void init(float sr = SAMPLE_RATE) {
        sr_ = sr;
        s0_ = s1_ = s2_ = s3_ = 0.0f;
        setParams(1400.0f, 0.25f);
    }

    void setParams(float freqHz, float res01) {
        float f = clampf(freqHz, 60.0f, 9200.0f);
        float w = TWO_PI_F * f / sr_;
        g_ = clampf(w * (1.0f - 0.36f * w), 0.002f, 0.76f);
        res_ = clampf(res01, 0.0f, 0.90f);
        fb_  = res_ * 3.60f;
    }

    float process(float in) {
        float x = fastTanh(in * (1.0f + res_ * 0.75f) - fb_ * (s3_ - 0.14f * s1_));
        s0_ += g_ * (x   - s0_);
        s1_ += g_ * (s0_ - s1_);
        s2_ += g_ * (s1_ - s2_);
        s3_ += g_ * (s2_ - s3_);
        if (!isfinite(s3_)) { s0_ = s1_ = s2_ = s3_ = 0.0f; }
        return s3_ + (s1_ - s3_) * (res_ * 0.65f);
    }

private:
    float sr_ = SAMPLE_RATE, g_ = 0.15f, res_ = 0.25f, fb_ = 0.9f;
    float s0_ = 0.0f, s1_ = 0.0f, s2_ = 0.0f, s3_ = 0.0f;
};

class AdEnv {
public:
    void init(float sr = SAMPLE_RATE) {
        sr_ = sr;
        val_ = 0.0f;
        stage_ = 0;
        setTimes(0.005f, 0.30f);
    }

    void setTimes(float atkSec, float decSec) {
        atkInc_  = 1.0f / fmaxf(1.0f, atkSec * sr_);
        decMult_ = clampf(1.0f - (4.6f / fmaxf(12.0f, decSec * sr_)), 0.985f, 0.99997f);
    }

    void trigger(float peak = 1.0f, bool legato = false) {
        peak_ = clampf(peak, 0.05f, 1.0f);
        if (legato && val_ > 0.20f) {
            val_ = fmaxf(val_, peak_ * 0.88f);
            stage_ = 2;
        } else {
            stage_ = 1;
        }
    }

    float process() {
        if (stage_ == 1) {
            val_ += atkInc_;
            if (val_ >= peak_) { val_ = peak_; stage_ = 2; }
        } else if (stage_ == 2) {
            val_ *= decMult_;
            if (val_ < 0.0002f) { val_ = 0.0f; stage_ = 0; }
        }
        return val_;
    }

private:
    float sr_ = SAMPLE_RATE, val_ = 0.0f, peak_ = 1.0f;
    float atkInc_ = 0.01f, decMult_ = 0.999f;
    uint8_t stage_ = 0;
};

class HpFilter75 {
public:
    void init(float cutoffHz = 75.0f, float sr = SAMPLE_RATE) {
        float rc = 1.0f / (TWO_PI_F * cutoffHz);
        float dt = 1.0f / sr;
        alpha_ = rc / (rc + dt);
        xPrev_ = yPrev_ = 0.0f;
    }

    float process(float x) {
        float y = alpha_ * (yPrev_ + x - xPrev_);
        xPrev_ = x;
        yPrev_ = sanitize(y);
        return yPrev_;
    }

private:
    float alpha_ = 0.9894f, xPrev_ = 0.0f, yPrev_ = 0.0f;
};

class Lr2Split {
public:
    void init(float fc, float sr = SAMPLE_RATE) {
        float g = tanf(PI_F * clampf(fc, 30.0f, sr * 0.4f) / sr);
        constexpr float k = 2.0f;
        a1_ = 1.0f / (1.0f + g * (g + k));
        a2_ = g * a1_;
        a3_ = g * a2_;
        ic1_ = ic2_ = 0.0f;
    }

    void split(float in, float& lp, float& hpInv) {
        float v3 = in - ic2_;
        float v1 = a1_ * ic1_ + a2_ * v3;
        float v2 = ic2_ + a2_ * ic1_ + a3_ * v3;
        ic1_ = sanitize(2.0f * v1 - ic1_);
        ic2_ = sanitize(2.0f * v2 - ic2_);
        lp    = v2;
        hpInv = -(in - 2.0f * v1 - v2);
    }

private:
    float a1_ = 0.0f, a2_ = 0.0f, a3_ = 0.0f;
    float ic1_ = 0.0f, ic2_ = 0.0f;
};

class IsoEQ3 {
public:
    void init(float sr = SAMPLE_RATE) {
        lowSplit_.init(280.0f, sr);
        highSplit_.init(2400.0f, sr);
        lowAp_.init(2400.0f, sr);
        gainL_ = gainM_ = gainH_ = 1.0f;
        tgtL_  = tgtM_  = tgtH_  = 1.0f;
    }

    void setTargets(float low01, float mid01, float high01) {
        tgtL_ = potToGain(low01);
        tgtM_ = potToGain(mid01);
        tgtH_ = potToGain(high01);
    }

    float process(float in) {
        gainL_ += (tgtL_ - gainL_) * 0.002f;
        gainM_ += (tgtM_ - gainM_) * 0.002f;
        gainH_ += (tgtH_ - gainH_) * 0.002f;

        float rawLow, midHigh;
        lowSplit_.split(in, rawLow, midHigh);

        float apLp, apHp;
        lowAp_.split(rawLow, apLp, apHp);
        float low = apLp + apHp;

        float mid, high;
        highSplit_.split(midHigh, mid, high);

        return sanitize(low * gainL_ + mid * gainM_ + high * gainH_);
    }

private:
    static float potToGain(float p) {
        p = clampf(p, 0.0f, 1.0f);
        if (p <= 0.02f) return 0.0f;
        return (p < 0.5f) ? (p * p * 4.0f) : (1.0f + (p - 0.5f) * 2.2f);
    }

    Lr2Split lowSplit_, highSplit_, lowAp_;
    float gainL_ = 1.0f, gainM_ = 1.0f, gainH_ = 1.0f;
    float tgtL_  = 1.0f, tgtM_  = 1.0f, tgtH_  = 1.0f;
};

// Студийный пиковый мастер-лимитер + DC-блокер перед MAX98357A
// Удерживает плотный громкий звук без жесткого клиппинга даже при EQ+100% + DRV + FX
class MasterLimiter {
public:
    void init(float sr = SAMPLE_RATE) {
        env_ = 0.0f;
        dc_  = 0.0f;
        atk_ = 1.0f - expf(-1.0f / (0.0005f * sr)); // 0.5 мс быстрая ловля пиков
        rel_ = 1.0f - expf(-1.0f / (0.075f  * sr)); // 75 мс музыкальный возврат
    }

    float process(float x) {
        x = sanitize(x);
        float ax = fabsf(x);
        float coeff = (ax > env_) ? atk_ : rel_;
        env_ += coeff * (ax - env_);

        constexpr float thresh = 0.76f;
        float gain = (env_ > thresh) ? (thresh / (env_ + 0.0001f)) : 1.0f;
        float y = fastTanh(x * gain * 1.15f);

        // Финальный DC-блокер бережет катушку динамика
        dc_ += (y - dc_) * 0.0008f;
        return sanitize(y - dc_);
    }

private:
    float env_ = 0.0f, dc_ = 0.0f;
    float atk_ = 0.044f, rel_ = 0.0003f;
};