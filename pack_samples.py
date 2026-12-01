import os, glob, shutil, wave, struct, subprocess, asyncio

# --- НАСТРОЙКИ ---
DRUM_DIR = "raw_drums"
VOX_DIR  = "raw_vox"
OUT_DRUM_H = "drum_samples.h"   # скопировать в include/
OUT_VOX_H  = "vox_samples.h"    # скопировать в include/

DRUM_SLOTS = [
    ("SNARE_LINN", "01_snare_linn", 0.35),
    ("SNARE_808",  "02_snare_808",  0.30),
    ("CLAP_909",   "03_clap_909",   0.25),
    ("HAT_CH_909", "04_hat_ch_909", 0.12),
    ("HAT_OH_909", "05_hat_oh_909", 0.32),
    ("CRASH_909",  "06_crash_909",  1.10),
]

AUTO_VOX_PHRASES = [
    ("01_sys_online",    "en-US-GuyNeural",        "-5%",  "-6Hz", "System online. Neural link established."),
    ("02_drop_incoming", "en-GB-SoniaNeural",      "+5%",  "-4Hz", "Warning. Drop incoming."),
    ("03_jp_next_stop",  "ja-JP-NanamiNeural",     "+0%",  "+0Hz", "まもなく、シブヤ、シブヤです。お出口は左側です。"),
    ("04_jp_doors",      "ja-JP-KeitaNeural",      "+5%",  "-2Hz", "ドアが閉まります。ご注意ください。"),
    ("05_sector_seven",  "en-US-ChristopherNeural","-5%",  "-8Hz", "Sector seven. Signal locked."),
    ("06_override",      "en-GB-RyanNeural",       "+0%",  "-5Hz", "Audio matrix override engaged."),
    ("07_jp_cyber",      "ja-JP-NanamiNeural",     "-5%",  "-3Hz", "システム起動。周波数、同期完了。"),
    ("08_countdown",     "en-US-GuyNeural",        "+10%", "-4Hz", "Three. Two. One. Ignition."),
]

def find_ffmpeg() -> str:
    # 1. В системном PATH
    exe = shutil.which("ffmpeg")
    if exe:
        return exe
    # 2. В пакете imageio-ffmpeg (pip install imageio-ffmpeg)
    try:
        import imageio_ffmpeg
        return imageio_ffmpeg.get_ffmpeg_exe()
    except Exception:
        pass
    # 3. В папке WinGet (если поставили, но не перезапустили терминал)
    local_app = os.environ.get("LOCALAPPDATA", "")
    if local_app:
        pattern = os.path.join(local_app, "Microsoft", "WinGet", "Packages", "*FFmpeg*", "**", "ffmpeg.exe")
        hits = glob.glob(pattern, recursive=True)
        if hits:
            return hits[0]
    raise RuntimeError(
        "ffmpeg не найден! Выполни в терминале: pip install imageio-ffmpeg\n"
        "либо перезапусти VS Code после winget install Gyan.FFmpeg"
    )

FFMPEG_EXE = None

def run_ffmpeg_to_pcm16(in_path, sr, max_sec, radio_eq=False):
    global FFMPEG_EXE
    if FFMPEG_EXE is None:
        FFMPEG_EXE = find_ffmpeg()
        print(f"[FFMPEG] Используется: {FFMPEG_EXE}")

    tmp_wav = "_tmp_conv.wav"
    cmd = [FFMPEG_EXE, "-y", "-hide_banner", "-loglevel", "error", "-i", in_path]
    if radio_eq:
        af = (
            "silenceremove=start_periods=1:start_silence=0.01:start_threshold=-42dB,"
            "highpass=f=280,lowpass=f=3600,"
            "acompressor=threshold=-16dB:ratio=4:makeup=4dB"
        )
        cmd += ["-af", af]
    cmd += ["-t", f"{max_sec:.2f}", "-ac", "1", "-ar", str(sr), "-c:a", "pcm_s16le", tmp_wav]

    subprocess.run(cmd, check=True)
    with wave.open(tmp_wav, "rb") as w:
        raw = w.readframes(w.getnframes())
    os.remove(tmp_wav)

    samples = list(struct.unpack(f"<{len(raw)//2}h", raw))
    peak = max((abs(s) for s in samples), default=1)
    scale = 31000.0 / max(peak, 1)
    samples = [max(-32767, min(32767, int(s * scale))) for s in samples]
    fade_n = min(int(sr * 0.008), len(samples))
    for i in range(fade_n):
        samples[-(i + 1)] = int(samples[-(i + 1)] * (i / fade_n))
    return samples

def linear_to_ulaw(sample: int) -> int:
    BIAS, CLIP = 0x84, 32635
    sign = 0x80 if sample < 0 else 0x00
    if sample < 0:
        sample = -sample
    if sample > CLIP:
        sample = CLIP
    sample += BIAS
    exp, mask = 7, 0x4000
    while exp > 0 and (sample & mask) == 0:
        exp -= 1
        mask >>= 1
    mant = (sample >> (exp + 3)) & 0x0F
    return (~(sign | (exp << 4) | mant)) & 0xFF

async def generate_auto_vox():
    try:
        import edge_tts
    except ImportError:
        print("[VOX] edge-tts не установлен — беру только файлы из raw_vox/")
        return
    os.makedirs(VOX_DIR, exist_ok=True)
    for stem, voice, rate, pitch, text in AUTO_VOX_PHRASES:
        out_mp3 = os.path.join(VOX_DIR, f"auto_{stem}.mp3")
        if not os.path.exists(out_mp3):
            print(f"[TTS] Генерация {out_mp3}...")
            comm = edge_tts.Communicate(text, voice, rate=rate, pitch=pitch)
            await comm.save(out_mp3)

def build_drums():
    os.makedirs(DRUM_DIR, exist_ok=True)
    lines = [
        "#pragma once",
        "#include <stdint.h>",
        "// Автогенерация pack_samples.py | 44100 Hz 16-bit mono PCM (Flash DROM)",
        "struct DrumSample { const int16_t* data; uint32_t len; };",
        ""
    ]
    total_bytes = 0
    entries = []
    for macro, prefix, max_sec in DRUM_SLOTS:
        matches = sorted(glob.glob(os.path.join(DRUM_DIR, prefix + ".*")))
        if not matches:
            print(f"[DRUM] Пропущен {prefix}.* — вставлена заглушка")
            lines.append(f"static const int16_t DRUM_{macro}_DATA[1] = {{0}};")
            entries.append(f"    {{ DRUM_{macro}_DATA, 0 }}, // {macro} (fallback synth)")
            continue
        pcm = run_ffmpeg_to_pcm16(matches[0], 44100, max_sec, radio_eq=False)
        total_bytes += len(pcm) * 2
        print(f"[DRUM] {macro}: {os.path.basename(matches[0])} -> {len(pcm)} smp ({len(pcm)*2/1024:.1f} KB)")
        lines.append(f"static const int16_t DRUM_{macro}_DATA[{len(pcm)}] = {{")
        for i in range(0, len(pcm), 16):
            lines.append("    " + ",".join(str(x) for x in pcm[i:i+16]) + ",")
        lines.append("};")
        entries.append(f"    {{ DRUM_{macro}_DATA, {len(pcm)}u }}, // {macro}")

    lines.append("")
    lines.append(f"static constexpr uint8_t NUM_DRUM_SAMPLES = {len(DRUM_SLOTS)};")
    lines.append("static const DrumSample DRUM_BANK[NUM_DRUM_SAMPLES] = {")
    lines.extend(entries)
    lines.append("};")
    with open(OUT_DRUM_H, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print(f"==> Готово: {OUT_DRUM_H} (всего {total_bytes/1024:.1f} KB во Flash ESP #1)\n")

def build_vox():
    os.makedirs(VOX_DIR, exist_ok=True)
    files = sorted(
        f for ext in ("*.wav", "*.mp3", "*.ogg", "*.flac", "*.m4a")
        for f in glob.glob(os.path.join(VOX_DIR, ext))
    )[:15]
    lines = [
        "#pragma once",
        "#include <stdint.h>",
        "// Автогенерация pack_samples.py | 16000 Hz 8-bit G.711 u-law (Flash DROM)",
        "static constexpr float VOX_SAMPLE_RATE = 16000.0f;",
        "struct VoxSample { const uint8_t* data; uint32_t len; const char* tag; };",
        ""
    ]
    total_bytes = 0
    entries = []
    for idx, path in enumerate(files):
        pcm = run_ffmpeg_to_pcm16(path, 16000, 2.2, radio_eq=True)
        ulaw = [linear_to_ulaw(s) for s in pcm]
        total_bytes += len(ulaw)
        tag = os.path.splitext(os.path.basename(path))[0].replace("auto_", "").upper()[:10]
        print(f"[VOX #{idx:02d}] {os.path.basename(path)} -> {len(ulaw)/1024:.1f} KB (tag: {tag})")
        lines.append(f"static const uint8_t VOX_{idx}_DATA[{len(ulaw)}] = {{")
        for i in range(0, len(ulaw), 20):
            lines.append("    " + ",".join(f"0x{b:02X}" for b in ulaw[i:i+20]) + ",")
        lines.append("};")
        entries.append(f'    {{ VOX_{idx}_DATA, {len(ulaw)}u, "{tag}" }},')

    lines.append("")
    lines.append(f"static constexpr uint8_t NUM_VOX_SAMPLES = {len(entries)};")
    lines.append("static const VoxSample VOX_BANK[] = {")
    lines.extend(entries if entries else ['    { nullptr, 0u, "EMPTY" }'])
    lines.append("};")
    with open(OUT_VOX_H, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print(f"==> Готово: {OUT_VOX_H} (всего {total_bytes/1024:.1f} KB во Flash ESP #2)")

if __name__ == "__main__":
    asyncio.run(generate_auto_vox())
    build_drums()
    build_vox()