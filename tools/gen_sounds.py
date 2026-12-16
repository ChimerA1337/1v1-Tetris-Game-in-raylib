"""Generate the game's sound effects as 16-bit mono WAVs in data/sounds/.

Pure stdlib (wave + math), no samples, no network, no voice/TTS. One palette:
blip/sweep/metal/rumble/shatter — crisp Puyo-Puyo-Tetorisu-style effects (fast
attack, onset snap, bright decaying harmonics) for everything, including the
per-character spell call sounds (spell_sfx).
Run from the repo root:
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


def concat(*parts):
    out = []
    for p in parts:
        out.extend(p)
    return out


def silence(dur):
    return [0.0] * int(SR * dur)


def mix(*parts):
    n = max(len(p) for p in parts)
    out = [0.0] * n
    for p in parts:
        for i, v in enumerate(p):
            out[i] += v
    return out




def norm(samples, peak=0.9):
    """Peak-normalize to avoid int16 clipping."""
    m = max(1e-9, max(abs(v) for v in samples))
    return [v / m * peak for v in samples]


def blip(freq, dur, vol=0.5, slide_to=None, attack=0.002, decay_tau=None, harm=(0.55, 0.28, 0.14), snap=0.3):
    """Crisp pluck: onset pitch drop, fast attack, bright decaying harmonics, noise snap."""
    n = int(SR * dur)
    if decay_tau is None:
        decay_tau = dur / 2.5
    rng = random.Random(int(freq * 977) ^ int(dur * 1009) ^ int(vol * 131))
    out = []
    ph = [0.0] * len(harm)
    for i in range(n):
        t = i / SR
        f = freq if slide_to is None else freq + (slide_to - freq) * (i / n)
        f *= 1.0 - 0.035 * math.exp(-t / 0.004)
        env = min(1.0, t / attack) * math.exp(-t / decay_tau)
        s = 0.0
        for k, h in enumerate(harm):
            ph[k] += 2 * math.pi * f * (k + 1) / SR
            s += h * math.sin(ph[k])
        s += snap * rng.uniform(-1, 1) * math.exp(-t / 0.0035)
        out.append(vol * env * s)
    return norm(out)


def sweep(f0, f1, dur, vol=0.5, q=5.0):
    """Resonator noise sweep: crisp whoosh from f0 to f1."""
    n = int(SR * dur)
    rng = random.Random(int(f0) ^ int(f1 * 3) ^ int(dur * 7919))
    out = []
    b1 = b2 = 0.0
    for i in range(n):
        t = i / SR
        f = f0 + (f1 - f0) * (i / n)
        w = 2 * math.pi * f / SR
        R = math.exp(-math.pi * (f / q) / SR)
        a1 = 2 * R * math.cos(w)
        a2 = -R * R
        y = rng.uniform(-1, 1) + a1 * b1 + a2 * b2
        b2 = b1
        b1 = y
        env = min(1.0, t / 0.005) * math.exp(-t / (dur * 0.45))
        out.append(vol * env * y * 3.0)
    return norm(out)


def metal(partials, dur, vol=0.5, snap_vol=0.7, seed=7):
    """Inharmonic metallic hit: partial stack + noise snap, quick decay."""
    rng = random.Random(seed)
    n = int(SR * dur)
    out = []
    for i in range(n):
        t = i / SR
        env = math.exp(-t / (dur * 0.22))
        s = sum(math.sin(2 * math.pi * f * t + rng.uniform(0, 0.02)) / k
                for k, f in enumerate(partials, start=1))
        s += snap_vol * rng.uniform(-1, 1) * math.exp(-t / 0.006)
        out.append(vol * env * s)
    return norm(out)


def rumble(dur=0.9, vol=0.6, seed=99):
    """Lowpassed noise rumble with a pitch-dropping sine underneath."""
    rng = random.Random(seed)
    n = int(SR * dur)
    out = []
    lp = 0.0
    for i in range(n):
        t = i / SR
        lp += 0.08 * (rng.uniform(-1, 1) - lp)
        env = min(1.0, t / 0.04) * math.exp(-t / (dur * 0.35))
        s = 2.4 * lp + 0.8 * math.sin(2 * math.pi * (110 - 55 * (i / n)) * t)
        out.append(vol * env * s)
    return norm(out)


def shatter(dur=0.5, vol=0.5, seed=42):
    """Glass shatter: high inharmonic partials + noise burst, very fast decay."""
    rng = random.Random(seed)
    n = int(SR * dur)
    partials = [2093, 2637, 3136, 3920, 4978, 6272]
    out = []
    for i in range(n):
        t = i / SR
        env = math.exp(-t / 0.05)
        s = rng.uniform(-1, 1) * math.exp(-t / 0.012)
        s += sum(0.6 * math.sin(2 * math.pi * f * t + rng.uniform(0, 6.28)) / k
                 for k, f in enumerate(partials, start=1)) * env
        out.append(vol * s)
    return norm(out)


def stable_seed(*parts):
    h = 2166136261
    for p in parts:
        for ch in str(p):
            h = ((h ^ ord(ch)) * 16777619) & 0xFFFFFFFF
    return h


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


CHARACTER_SCALE = {1: 0.8, 2: 1.25}


def spell_sfx(cid, event, rarity, seed):
    scale = CHARACTER_SCALE.get(cid, 1.0)
    if event == "single":
        parts = [blip(520 * scale, 0.14, 0.6, slide_to=780 * scale, attack=0.001, decay_tau=0.06)]
    elif event == "double":
        parts = [blip(520 * scale, 0.11, 0.55, slide_to=740 * scale, attack=0.001, decay_tau=0.05),
                 silence(0.03),
                 blip(740 * scale, 0.12, 0.55, slide_to=1040 * scale, attack=0.001, decay_tau=0.06)]
    elif event == "triple":
        parts = []
        for f in (520, 700, 940):
            parts += [blip(f * scale, 0.10, 0.5, slide_to=f * 1.3 * scale, attack=0.001, decay_tau=0.05), silence(0.025)]
    elif event == "tetorisu":
        parts = [mix(sweep(1300 * scale, 280 * scale, 0.38, 0.55, 4.0),
                     metal([523 * scale, 1568 * scale, 2637 * scale], 0.30, 0.45, 0.7, seed))]
    elif event in ("tspin", "tspin_mini"):
        parts = [sweep(420 * scale, 1700 * scale, 0.20, 0.5, 6.0),
                 sweep(1700 * scale, 520 * scale, 0.16, 0.4, 6.0),
                 blip(1500 * scale, 0.08, 0.3, slide_to=2100 * scale, attack=0.001, decay_tau=0.05)]
    elif event == "perfect_clear":
        parts = [mix(shatter(0.6, 0.5, seed),
                     blip(880 * scale, 0.10, 0.5, slide_to=1320 * scale, attack=0.001, decay_tau=0.06),
                     silence(0.05),
                     blip(1320 * scale, 0.16, 0.5, slide_to=1760 * scale, attack=0.001, decay_tau=0.10))]
    elif event == "parry":
        parts = [metal([1244 * scale, 1866 * scale, 2793 * scale], 0.12, 0.6, 0.8, seed)]
    elif event == "ult":
        parts = [mix(rumble(0.9, 0.5, seed),
                     sweep(300 * scale, 1800 * scale, 0.7, 0.5, 6.0),
                     shatter(0.5, 0.3, seed + 1))]
    else:
        parts = [blip(600 * scale, 0.12, 0.55, slide_to=900 * scale, attack=0.001, decay_tau=0.05),
                 sweep(500 * scale, 1200 * scale, 0.15, 0.35, 5.0)]
    extra = []
    if rarity == "rare":
        extra = [concat(silence(0.04), blip(1560 * scale, 0.06, 0.3, attack=0.001, decay_tau=0.03))]
    elif rarity == "epic":
        extra = [metal([1046 * scale, 2510 * scale], 0.15, 0.35, 0.6, seed + 2)]
    elif rarity == "legendary":
        extra = [shatter(0.3, 0.3, seed + 3)]
    return norm(mix(concat(*parts), *extra), 0.9)


def gen_spells(d):
    written = set()
    for sp in load_spells("data/spells.txt"):
        cid = int(sp.get("characterId", "0"))
        event = sp.get("event", "single")
        name = sp.get("spellName", event)
        rarity = sp.get("rarity", "common")
        sfx = sp.get("sfx", f"spell_c{cid}_{event}.wav")
        if sfx in written:
            continue
        written.add(sfx)
        seed = stable_seed(cid, event, name)
        write_wav(f"{d}/{sfx}", spell_sfx(cid, event, rarity, seed))


def main():
    d = "data/sounds"
    write_wav(f"{d}/hover.wav", blip(1200, 0.035, 0.18, slide_to=1700, attack=0.001, decay_tau=0.014, snap=0.15))
    write_wav(f"{d}/click.wav", concat(blip(520, 0.055, 0.5, slide_to=300, attack=0.001, decay_tau=0.03), silence(0.004), blip(340, 0.05, 0.35, slide_to=220, attack=0.001, decay_tau=0.03)))
    write_wav(f"{d}/line.wav", concat(blip(660, 0.07, 0.45, slide_to=990, attack=0.001, decay_tau=0.05), blip(990, 0.13, 0.45, slide_to=1420, attack=0.001, decay_tau=0.09)))
    write_wav(f"{d}/tetorisu.wav", concat(
        blip(523, 0.09, 0.42, slide_to=560, attack=0.001, decay_tau=0.06),
        blip(659, 0.09, 0.42, slide_to=700, attack=0.001, decay_tau=0.06),
        blip(784, 0.09, 0.42, slide_to=830, attack=0.001, decay_tau=0.06),
        blip(1047, 0.22, 0.45, slide_to=1120, attack=0.001, decay_tau=0.14),
        blip(1319, 0.3, 0.3, slide_to=1560, attack=0.002, decay_tau=0.2, harm=(0.5, 0.3, 0.2), snap=0.15)))
    write_wav(f"{d}/tspin.wav", concat(sweep(300, 1900, 0.2, 0.4, 4.0), blip(1500, 0.1, 0.3, slide_to=2100, attack=0.001, decay_tau=0.06)))
    write_wav(f"{d}/place.wav", concat(blip(190, 0.06, 0.6, slide_to=95, attack=0.001, decay_tau=0.025, harm=(0.7, 0.2, 0.08), snap=0.5), silence(0.005), blip(120, 0.05, 0.3, slide_to=70, attack=0.001, decay_tau=0.03, snap=0.3)))
    write_wav(f"{d}/spin.wav", concat(sweep(420, 1300, 0.15, 0.4, 5.0), blip(880, 0.07, 0.35, slide_to=1250, attack=0.001, decay_tau=0.05)))
    write_wav(f"{d}/garbage.wav", metal([187, 289, 421, 566, 731, 919], 0.38, 0.55, 0.7, 7))
    write_wav(f"{d}/alarm.wav", concat(blip(740, 0.08, 0.3, attack=0.001, decay_tau=0.05), blip(587, 0.11, 0.3, attack=0.001, decay_tau=0.07)))
    write_wav(f"{d}/cancel.wav", concat(
        blip(660, 0.08, 0.4, attack=0.001, decay_tau=0.05),
        blip(880, 0.08, 0.4, attack=0.001, decay_tau=0.05),
        blip(1320, 0.16, 0.45, slide_to=1560, attack=0.001, decay_tau=0.1)))
    write_wav(f"{d}/count.wav", blip(880, 0.13, 0.45, attack=0.001, decay_tau=0.08))
    write_wav(f"{d}/go.wav", concat(blip(1320, 0.12, 0.5, slide_to=1560, attack=0.001, decay_tau=0.08), blip(1760, 0.22, 0.35, slide_to=2093, attack=0.002, decay_tau=0.14)))
    write_wav(f"{d}/perfectclear.wav", concat(
        blip(523, 0.1, 0.42, attack=0.001, decay_tau=0.07),
        blip(659, 0.1, 0.42, attack=0.001, decay_tau=0.07),
        blip(784, 0.1, 0.42, attack=0.001, decay_tau=0.07),
        blip(1047, 0.16, 0.46, attack=0.001, decay_tau=0.1),
        blip(1319, 0.4, 0.4, slide_to=1568, attack=0.002, decay_tau=0.24, harm=(0.5, 0.3, 0.2), snap=0.15),
        blip(2093, 0.4, 0.2, attack=0.002, decay_tau=0.24, harm=(0.6, 0.3, 0.1), snap=0.1)))
    n = int(SR * 0.30)
    whistle = []
    f0, f1 = 880.0, 698.0
    for i in range(n):
        t = i / SR
        f = f0 + (f1 - f0) * (i / n)
        f *= 1.0 + 0.006 * math.sin(2 * math.pi * 11.0 * t)
        env = min(1.0, t / 0.004) * math.exp(-t / 0.22)
        whistle.append(0.22 * env * math.sin(2 * math.pi * f * t))
    write_wav(f"{d}/finesse.wav", whistle)
    write_wav(f"{d}/zenstart.wav", concat(
        blip(392, 0.3, 0.32, slide_to=784, attack=0.006, decay_tau=0.22, snap=0.1),
        blip(523, 0.3, 0.28, slide_to=1047, attack=0.006, decay_tau=0.22, snap=0.1),
        blip(659, 0.4, 0.28, slide_to=1319, attack=0.006, decay_tau=0.28, snap=0.1)))
    write_wav(f"{d}/zenshatter.wav", shatter(0.5, 0.5, 42))
    write_wav(f"{d}/hold.wav", concat(
        blip(520, 0.05, 0.35, attack=0.001, decay_tau=0.03),
        silence(0.02),
        blip(390, 0.08, 0.35, slide_to=330, attack=0.001, decay_tau=0.05)))
    write_wav(f"{d}/undo.wav", concat(
        sweep(2000, 300, 0.26, 0.35, 3.0),
        blip(1400, 0.24, 0.35, slide_to=320, attack=0.002, decay_tau=0.1),
        blip(2100, 0.18, 0.18, slide_to=480, attack=0.002, decay_tau=0.09, snap=0.1)))
    scale = [0, 2, 4, 5, 7, 9, 11]
    for i in range(16):
        semi = scale[i % 7] + 12 * (i // 7)
        freq = 261.63 * (2 ** (semi / 12.0))
        write_wav(f"{d}/combo{i}.wav", concat(
            blip(freq, 0.16, 0.42, attack=0.001, decay_tau=0.07, harm=(0.6, 0.3, 0.15), snap=0.35),
            blip(freq * 2, 0.16, 0.14, attack=0.001, decay_tau=0.06, harm=(0.7, 0.3), snap=0.1)))
    write_wav(f"{d}/thunder.wav", concat(rumble(0.9, 0.6, 99), silence(0.02), blip(70, 0.5, 0.4, slide_to=45, attack=0.01, decay_tau=0.3, harm=(0.8, 0.2), snap=0.2)))
    gen_feature_gaps(d)
    gen_spells(d)
    print("wrote", len(os.listdir(d)), "wav files to", d)


def gen_feature_gaps(d):
    write_wav(f"{d}/parry.wav", metal([1244, 1866, 2793, 3520, 4698], 0.2, 0.5, 0.8, 2024))
    write_wav(f"{d}/parrywhiff.wav", concat(
        sweep(900, 220, 0.18, 0.3, 2.5),
        blip(300, 0.14, 0.2, slide_to=140, attack=0.002, decay_tau=0.05, snap=0.2)))
    write_wav(f"{d}/heartbeat.wav", concat(
        blip(82, 0.11, 0.55, slide_to=58, attack=0.004, decay_tau=0.06, harm=(0.75, 0.25), snap=0.4),
        silence(0.09),
        blip(70, 0.09, 0.4, slide_to=52, attack=0.004, decay_tau=0.05, harm=(0.75, 0.25), snap=0.3)))
    write_wav(f"{d}/laststand.wav", concat(
        blip(392, 0.14, 0.42, slide_to=370, attack=0.002, decay_tau=0.09),
        blip(466, 0.14, 0.42, slide_to=440, attack=0.002, decay_tau=0.09),
        blip(587, 0.3, 0.45, slide_to=523, attack=0.002, decay_tau=0.18)))
    write_wav(f"{d}/garbage_siren.wav", concat(
        blip(494, 0.22, 0.13, slide_to=523, attack=0.03, decay_tau=0.12, harm=(0.3, 0.1, 0.05)),
        blip(392, 0.3, 0.11, slide_to=415, attack=0.03, decay_tau=0.14, harm=(0.3, 0.1, 0.05))))
    write_wav(f"{d}/emote.wav", concat(
        blip(990, 0.06, 0.35, slide_to=1320, attack=0.001, decay_tau=0.035, snap=0.25),
        silence(0.03),
        blip(1320, 0.08, 0.35, slide_to=1760, attack=0.001, decay_tau=0.05, snap=0.25)))


if __name__ == "__main__":
    main()
