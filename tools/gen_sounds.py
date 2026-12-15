
"""Generate the game's sound effects as 16-bit mono WAVs in data/sounds/.

Pure stdlib (wave + math), no samples, no network. Smooth/bubbly style:
sine oscillators with a soft attack and exponential decay, plus a slightly
detuned second sine for warmth. Run from the repo root:
    python3 tools/gen_sounds.py
"""
import math
import os
import random
import struct
import wave

SR = 22050


def write_wav(path, samples):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        frames = b"".join(struct.pack("<h", max(-32767, min(32767, int(s * 32767)))) for s in samples)
        w.writeframes(frames)


def tone(freq, dur, vol=0.5, slide_to=None, attack=0.008, decay_tau=None, detune_cents=4.0):
    """Soft sine blip: gentle attack, exponential decay, detuned shimmer layer."""
    n = int(SR * dur)
    if decay_tau is None:
        decay_tau = dur / 3.0
    out = []
    for i in range(n):
        t = i / SR
        f = freq if slide_to is None else freq + (slide_to - freq) * (i / n)
        env = min(1.0, t / attack) * math.exp(-t / decay_tau)
        s = math.sin(2 * math.pi * f * t)
        s += 0.35 * math.sin(2 * math.pi * f * (1 + detune_cents / 1200.0) * t)
        out.append(vol * env * s / 1.35)
    return out


def concat(*parts):
    out = []
    for p in parts:
        out.extend(p)
    return out


def silence(dur):
    return [0.0] * int(SR * dur)


def main():
    d = "data/sounds"
    write_wav(f"{d}/hover.wav", tone(950, 0.07, 0.22, attack=0.005, decay_tau=0.03))
    write_wav(f"{d}/click.wav", tone(420, 0.10, 0.45, slide_to=240, decay_tau=0.05))
    write_wav(f"{d}/line.wav", concat(tone(620, 0.12, 0.4, decay_tau=0.07),
                                       tone(930, 0.18, 0.4, decay_tau=0.10)))
    write_wav(f"{d}/tetris.wav", concat(
        tone(523, 0.12, 0.42, decay_tau=0.08), tone(659, 0.12, 0.42, decay_tau=0.08),
        tone(784, 0.12, 0.42, decay_tau=0.08), tone(1047, 0.30, 0.45, decay_tau=0.18)))
    write_wav(f"{d}/tspin.wav", tone(380, 0.28, 0.45, slide_to=1500, attack=0.01, decay_tau=0.12))
    write_wav(f"{d}/place.wav", tone(160, 0.12, 0.55, slide_to=80, decay_tau=0.06))
    write_wav(f"{d}/spin.wav", tone(300, 0.22, 0.4, slide_to=1100, attack=0.015, decay_tau=0.10))
    import random
    rng = random.Random(7)
    n = int(SR * 0.4)
    clang = []
    for i in range(n):
        t = i / SR
        env = math.exp(-t / 0.09)
        s = sum(math.sin(2 * math.pi * f * t) / k
                for k, f in enumerate([187, 289, 421, 566, 731, 919], start=1))
        s += 0.4 * rng.uniform(-1, 1) * math.exp(-t / 0.02)
        clang.append(0.55 * env * s)
    write_wav(f"{d}/garbage.wav", clang)
    write_wav(f"{d}/alarm.wav", concat(tone(740, 0.09, 0.22, decay_tau=0.05),
                                       tone(587, 0.12, 0.22, decay_tau=0.07)))
    write_wav(f"{d}/cancel.wav", concat(
        tone(660, 0.10, 0.4, decay_tau=0.06), tone(880, 0.10, 0.4, decay_tau=0.06),
        tone(1320, 0.18, 0.45, decay_tau=0.12)))
    write_wav(f"{d}/count.wav", tone(880, 0.14, 0.4, attack=0.005, decay_tau=0.08))
    write_wav(f"{d}/go.wav", tone(1320, 0.30, 0.45, attack=0.005, decay_tau=0.15))
    write_wav(f"{d}/perfectclear.wav", concat(
        tone(523, 0.14, 0.42, decay_tau=0.09), tone(659, 0.14, 0.42, decay_tau=0.09),
        tone(784, 0.14, 0.42, decay_tau=0.09), tone(1047, 0.22, 0.46, decay_tau=0.14),
        tone(1319, 0.55, 0.40, decay_tau=0.30),
        tone(2093, 0.55, 0.18, decay_tau=0.30)))
    n = int(SR * 0.30)
    whistle = []
    f0, f1 = 880.0, 698.0
    for i in range(n):
        t = i / SR
        f = f0 + (f1 - f0) * (i / n)
        f *= 1.0 + 0.006 * math.sin(2 * math.pi * 11.0 * t)
        env = min(1.0, t / 0.02) * math.exp(-t / 0.22)
        whistle.append(0.20 * env * math.sin(2 * math.pi * f * t))
    write_wav(f"{d}/finesse.wav", whistle)
    write_wav(f"{d}/zenstart.wav", concat(
        tone(392, 0.35, 0.30, slide_to=784, attack=0.03, decay_tau=0.25),
        tone(523, 0.35, 0.25, slide_to=1047, attack=0.03, decay_tau=0.25),
        tone(659, 0.45, 0.25, slide_to=1319, attack=0.03, decay_tau=0.30)))
    rng = random.Random(42)
    n = int(SR * 0.5)
    shatter = []
    glass_partials = [2093, 2637, 3136, 3920, 4978, 6272]
    for i in range(n):
        t = i / SR
        env = math.exp(-t / 0.06)
        s = rng.uniform(-1, 1) * math.exp(-t / 0.015)
        s += sum(0.6 * math.sin(2 * math.pi * f * t + rng.uniform(0, 6.28)) / k
                 for k, f in enumerate(glass_partials, start=1)) * env
        shatter.append(0.5 * s)
    write_wav(f"{d}/zenshatter.wav", shatter)
    write_wav(f"{d}/hold.wav", concat(
        tone(520, 0.06, 0.32, decay_tau=0.04), silence(0.02),
        tone(390, 0.09, 0.32, decay_tau=0.05)))
    write_wav(f"{d}/undo.wav", concat(
        tone(1400, 0.28, 0.35, slide_to=320, attack=0.008, decay_tau=0.12),
        tone(2100, 0.22, 0.18, slide_to=480, attack=0.01, decay_tau=0.10)))
    scale = [0, 2, 4, 5, 7, 9, 11]
    for i in range(16):
        semi = scale[i % 7] + 12 * (i // 7)
        freq = 261.63 * (2 ** (semi / 12.0))
        write_wav(f"{d}/combo{i}.wav", concat(
            tone(freq, 0.20, 0.40, decay_tau=0.10),
            tone(freq * 2, 0.20, 0.12, decay_tau=0.08)))
    rng = random.Random(99)
    n = int(SR * 0.9)
    rumble = []
    lp = 0.0
    for i in range(n):
        t = i / SR
        lp += 0.08 * (rng.uniform(-1, 1) - lp)
        env = min(1.0, t / 0.04) * math.exp(-t / 0.32)
        s = 2.4 * lp + 0.8 * math.sin(2 * math.pi * (110 - 55 * (i / n)) * t)
        rumble.append(0.6 * env * s)
    write_wav(f"{d}/thunder.wav", rumble)
    gen_feature_gaps(d)
    gen_spells(d)
    print("wrote", len(os.listdir(d)), "wav files to", d)


def stable_seed(*parts):
    h = 2166136261
    for p in parts:
        for ch in str(p):
            h = ((h ^ ord(ch)) * 16777619) & 0xFFFFFFFF
    return h


VOWELS = {
    "a": (730.0, 1090.0, 2440.0),
    "e": (530.0, 1840.0, 2480.0),
    "i": (270.0, 2290.0, 3010.0),
    "o": (570.0, 840.0, 2410.0),
    "u": (300.0, 870.0, 2240.0),
}

VOICE_PROFILES = {
    1: {"pitch": 145.0, "spread": 1.30, "fscale": 0.85, "syll": (2, 3), "vib": 0.012, "dur": 0.50},
    2: {"pitch": 215.0, "spread": 1.45, "fscale": 1.15, "syll": (3, 4), "vib": 0.020, "dur": 0.45},
}
DEFAULT_VOICE_PROFILE = {"pitch": 180.0, "spread": 1.35, "fscale": 1.0, "syll": (2, 3), "vib": 0.015, "dur": 0.45}


def formant_yell(profile, seed):
    """Pitched formant-synth shout: harmonics of a gliding pitch shaped by vowel formants."""
    rng = random.Random(seed)
    dur = profile["dur"]
    n = int(SR * dur)
    out = [0.0] * n
    nsyll = rng.randint(*profile["syll"])
    weights = [rng.uniform(0.6, 1.4) for _ in range(nsyll)]
    total = sum(weights)
    gap = 0.018
    pos = 0
    for si in range(nsyll):
        sd = (dur - gap * (nsyll - 1)) * weights[si] / total
        ns = int(SR * sd)
        vowel = VOWELS[rng.choice("aeiou")]
        f0a = profile["pitch"] * rng.uniform(0.9, profile["spread"])
        f0b = profile["pitch"] * rng.uniform(0.8, 1.15)
        forms = [fv * profile["fscale"] * rng.uniform(0.95, 1.06) for fv in vowel]
        bw = 190.0
        phase = 0.0
        for j in range(ns):
            t = j / SR
            f0 = f0a + (f0b - f0a) * (j / ns)
            f0 *= 1.0 + profile["vib"] * math.sin(2 * math.pi * 6.0 * t)
            phase += 2 * math.pi * f0 / SR
            env = min(1.0, t / 0.018) * math.exp(-t / (sd * 0.45))
            s = 0.0
            for h in range(1, 11):
                hf = h * f0
                a = 0.0
                for fv in forms:
                    d = (hf - fv) / bw
                    a += math.exp(-d * d)
                s += a * math.sin(h * phase) / h
            s += 0.06 * rng.uniform(-1, 1)
            out[pos + j] += 0.5 * env * s
        pos += ns + int(SR * gap)
    peak = max(1e-6, max(abs(x) for x in out))
    return [x / peak * 0.85 for x in out]


def load_spells(path):
    spells = []
    cur = None
    with open(path, "r") as f:
        for raw in f:
            line = raw.strip()
            if not line:
                continue
            if line.startswith("[") and "spell" in line:
                if cur is not None:
                    spells.append(cur)
                cur = {}
                continue
            if cur is None or "=" not in line:
                continue
            k, v = line.split("=", 1)
            cur[k.strip()] = v.strip()
    if cur is not None:
        spells.append(cur)
    return spells


def gen_spells(d):
    for sp in load_spells("data/spells.txt"):
        cid = int(sp.get("characterId", "0"))
        event = sp.get("event", "single")
        name = sp.get("spellName", event)
        sfx = sp.get("sfx", f"spell_c{cid}_{event}.wav")
        profile = VOICE_PROFILES.get(cid, DEFAULT_VOICE_PROFILE)
        seed = stable_seed(cid, event, name)
        write_wav(f"{d}/{sfx}", formant_yell(profile, seed))


def gen_feature_gaps(d):
    rng = random.Random(2024)
    n = int(SR * 0.22)
    parry = []
    for i in range(n):
        t = i / SR
        env = math.exp(-t / 0.045)
        s = sum(math.sin(2 * math.pi * f * t) / k
                for k, f in enumerate([1244, 1866, 2793, 3520, 4698], start=1))
        s += 0.5 * rng.uniform(-1, 1) * math.exp(-t / 0.008)
        parry.append(0.5 * env * s * (1.0 - 0.6 * i / n))
    write_wav(f"{d}/parry.wav", parry)
    write_wav(f"{d}/laststand.wav", concat(
        tone(392, 0.16, 0.42, slide_to=370, decay_tau=0.10),
        tone(466, 0.16, 0.42, slide_to=440, decay_tau=0.10),
        tone(587, 0.34, 0.45, slide_to=523, attack=0.01, decay_tau=0.18)))
    write_wav(f"{d}/emote.wav", concat(
        tone(990, 0.07, 0.35, slide_to=1320, attack=0.004, decay_tau=0.04),
        silence(0.03),
        tone(1320, 0.09, 0.35, slide_to=1760, attack=0.004, decay_tau=0.05)))


if __name__ == "__main__":
    main()
