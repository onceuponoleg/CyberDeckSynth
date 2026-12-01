import os, math, wave, struct, random

SR = 44100
OUT_DIR = "raw_drums"

class Biquad:
    def __init__(self, kind, fc, q=0.707):
        w0 = 2.0 * math.pi * fc / SR
        cosw = math.cos(w0)
        alpha = math.sin(w0) / (2.0 * q)
        if kind == "lp":
            b0, b1, b2 = (1 - cosw) / 2, 1 - cosw, (1 - cosw) / 2
        elif kind == "hp":
            b0, b1, b2 = (1 + cosw) / 2, -(1 + cosw), (1 + cosw) / 2
        else:  # bp
            b0, b1, b2 = alpha, 0.0, -alpha
        a0 = 1.0 + alpha
        self.b0, self.b1, self.b2 = b0 / a0, b1 / a0, b2 / a0
        self.a1, self.a2 = (-2.0 * cosw) / a0, (1.0 - alpha) / a0
        self.x1 = self.x2 = self.y1 = self.y2 = 0.0

    def step(self, x):
        y = self.b0 * x + self.b1 * self.x1 + self.b2 * self.x2 - self.a1 * self.y1 - self.a2 * self.y2
        self.x2, self.x1 = self.x1, x
        self.y2, self.y1 = self.y1, y
        return y

def save_wav(filename, samples):
    os.makedirs(OUT_DIR, exist_ok=True)
    peak = max((abs(s) for s in samples), default=1e-6)
    scale = 0.94 / max(peak, 1e-6)
    n = len(samples)
    fade = min(int(SR * 0.008), n)
    out = bytearray()
    for i, s in enumerate(samples):
        v = s * scale
        if i >= n - fade:
            v *= (n - 1 - i) / fade
        pcm = max(-32767, min(32767, int(v * 32767)))
        out += struct.pack("<h", pcm)
    path = os.path.join(OUT_DIR, filename)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(out)
    print(f"[OK] {path} ({n / SR:.2f} s)")

def gen_snare_linn():
    # Хлесткий 80s LinnDrum gated snare с 12-битным окрасом
    rng = random.Random(101)
    n = int(SR * 0.34)
    bp_wire = Biquad("bp", 2800.0, 0.85)
    hp_snap = Biquad("hp", 1600.0, 0.7)
    lp_gate = Biquad("lp", 7200.0, 0.75)
    ph1 = ph2 = hold = 0.0
    buf = []
    for i in range(n):
        t = i / SR
        f1 = 165.0 + 95.0 * math.exp(-t / 0.014)
        ph1 += 2.0 * math.pi * f1 / SR
        ph2 += 2.0 * math.pi * 328.0 / SR
        body = math.sin(ph1) * math.exp(-t / 0.052) * 0.95 + math.sin(ph2) * math.exp(-t / 0.028) * 0.35
        nz = rng.uniform(-1.0, 1.0)
        crack = hp_snap.step(nz) * math.exp(-t / 0.007) * 1.15
        # 80s gated tail: плотно держится ~115 мс, затем резко обрезается
        gate_env = 0.85 if t < 0.115 else 0.85 * math.exp(-(t - 0.115) / 0.038)
        wires = lp_gate.step(bp_wire.step(nz)) * gate_env * 0.95
        x = math.tanh((body + crack + wires) * 1.45)
        if i % 2 == 0:
            hold = round(x * 2048.0) / 2048.0  # легкий 12-bit / 22 kHz хруст
        buf.append(x * 0.45 + hold * 0.55)
    save_wav("01_snare_linn.wav", buf)

def gen_snare_808():
    # Классический TR-808 snare (2 резонатора + резкий шум пружины)
    rng = random.Random(202)
    n = int(SR * 0.28)
    hp = Biquad("hp", 2200.0, 0.85)
    lp = Biquad("lp", 8800.0, 0.7)
    ph1 = ph2 = 0.0
    buf = []
    for i in range(n):
        t = i / SR
        ph1 += 2.0 * math.pi * (180.0 + 35.0 * math.exp(-t / 0.009)) / SR
        ph2 += 2.0 * math.pi * 332.0 / SR
        tone = math.sin(ph1) * math.exp(-t / 0.068) * 0.90 + math.sin(ph2) * math.exp(-t / 0.042) * 0.48
        snappy = lp.step(hp.step(rng.uniform(-1.0, 1.0))) * math.exp(-t / 0.075) * 0.82
        buf.append(math.tanh((tone + snappy) * 1.35))
    save_wav("02_snare_808.wav", buf)

def gen_clap_909():
    # Классический 4-импульсный TR-909 clap + хвост через полосовой фильтр 1.15 кГц
    rng = random.Random(303)
    n = int(SR * 0.25)
    bp1 = Biquad("bp", 1180.0, 1.35)
    bp2 = Biquad("bp", 2650.0, 1.1)
    taps = (0.0, 0.0105, 0.0215, 0.0325)
    buf = []
    for i in range(n):
        t = i / SR
        env = 0.0
        for idx, tp in enumerate(taps):
            if t >= tp:
                dt = t - tp
                if idx < 3:
                    env += math.exp(-dt / 0.0055) * 0.95
                else:
                    env += math.exp(-dt / 0.008) * 0.90 + math.exp(-dt / 0.062) * 0.52
        nz = rng.uniform(-1.0, 1.0)
        sig = (bp1.step(nz) * 1.25 + bp2.step(nz) * 0.45) * env
        buf.append(math.tanh(sig * 1.5))
    save_wav("03_clap_909.wav", buf)

def metallic_cluster(t, freqs):
    s = 0.0
    for f in freqs:
        s += 1.0 if ((t * f) % 1.0) < 0.5 else -1.0
    return s / len(freqs)

def gen_hat_909(filename, dur, decay, open_hat=False):
    # 6-осцилляторная металлическая матрица Roland + верхний перезвон
    rng = random.Random(404 if not open_hat else 505)
    n = int(SR * dur)
    f_core = (205.3, 304.4, 369.6, 522.7, 540.0, 800.0)
    f_hi   = (1187.0, 1693.0, 2113.0, 2741.0)
    hp1 = Biquad("hp", 5800.0 if open_hat else 6600.0, 0.85)
    hp2 = Biquad("hp", 8200.0 if open_hat else 8800.0, 1.15)
    bp  = Biquad("bp", 9800.0, 0.95)
    buf = []
    for i in range(n):
        t = i / SR
        m1 = metallic_cluster(t, f_core)
        m2 = metallic_cluster(t, f_hi)
        raw = m1 * 0.65 + (m1 * m2) * 0.55 + rng.uniform(-1.0, 1.0) * 0.35
        filt = hp2.step(hp1.step(raw)) * 0.75 + bp.step(raw) * 0.45
        atk = min(1.0, t / 0.0008)
        env = atk * (math.exp(-t / decay) * 0.85 + math.exp(-t / 0.008) * 0.35)
        buf.append(math.tanh(filt * env * 2.2))
    save_wav(filename, buf)

def gen_crash_909():
    # Тарелка Crash на вход в дроп (богатый негармонический металлический спектр + хвост 1.05 с)
    rng = random.Random(606)
    n = int(SR * 1.05)
    f_a = (295.0, 419.0, 587.0, 743.0, 1019.0, 1361.0)
    f_b = (1823.0, 2417.0, 3109.0, 4127.0)
    bp_mid = Biquad("bp", 4300.0, 0.65)
    hp_air = Biquad("hp", 6600.0, 0.80)
    buf = []
    for i in range(n):
        t = i / SR
        ma = metallic_cluster(t, f_a)
        mb = metallic_cluster(t, f_b)
        nz = rng.uniform(-1.0, 1.0)
        raw = ma * 0.50 + (ma * mb) * 0.65 + nz * 0.45
        sig = bp_mid.step(raw) * 0.65 + hp_air.step(raw) * 0.85
        atk = min(1.0, t / 0.0025)
        env = atk * (0.40 * math.exp(-t / 0.035) + 0.75 * math.exp(-t / 0.33))
        buf.append(math.tanh(sig * env * 1.9))
    save_wav("06_crash_909.wav", buf)

if __name__ == "__main__":
    gen_snare_linn()
    gen_snare_808()
    gen_clap_909()
    gen_hat_909("04_hat_ch_909.wav", 0.10, 0.020, open_hat=False)
    gen_hat_909("05_hat_oh_909.wav", 0.32, 0.110, open_hat=True)
    gen_crash_909()
    print("\nГотово! Послушай файлы в raw_drums/ и запускай pack_samples.py")