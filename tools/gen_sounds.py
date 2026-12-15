"""Generate the game's sound effects as 16-bit mono WAVs in data/sounds/.

Pure stdlib (wave + math), no samples, no network. Two palettes:
- voice_yell: Klatt-style human shout (Rosenberg glottal pulse through gliding
  formant resonators, jitter/shimmer, breath) for character spell yells
- blip/sweep/metal: crisp Puyo-Puyo-Tetris-style effects (fast attack, onset
  snap, bright decaying harmonics) for everything else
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


VOWELS = {
    "a": ((730.0, 80.0), (1090.0, 90.0), (2440.0, 120.0)),
    "e": ((530.0, 70.0), (1840.0, 95.0), (2480.0, 130.0)),
    "i": ((270.0, 60.0), (2290.0, 100.0), (3010.0, 150.0)),
    "o": ((570.0, 70.0), (840.0, 85.0), (2410.0, 120.0)),
    "u": ((300.0, 60.0), (870.0, 85.0), (2240.0, 120.0)),
}

VOICE_PROFILES = {
    1: {"pitch": 145.0, "spread": 1.30, "fscale": 0.85, "syll": (2, 3), "dur": 0.65},
    2: {"pitch": 215.0, "spread": 1.45, "fscale": 1.15, "syll": (3, 4), "dur": 0.60},
}
DEFAULT_VOICE_PROFILE = {"pitch": 180.0, "spread": 1.35, "fscale": 1.0, "syll": (2, 3), "dur": 0.60}


def voice_yell(profile, seed):
    """Human-sounding shout: Rosenberg glottal pulse through gliding formant resonators, with jitter, shimmer and breath."""
    rng = random.Random(seed)
    dur = profile["dur"]
    n = int(SR * dur)
    nsyll = rng.randint(*profile["syll"])
    sylls = []
    for _ in range(nsyll):
        stress = 1.0 + (0.25 if rng.random() < 0.5 else 0.0)
        sylls.append((rng.choice("aeiou"), rng.uniform(0.7, 1.3), stress))
    total_w = sum(w for _, w, _ in sylls)
    gap = 0.028
    out = [0.0] * n
    pos = 0
    prev_target = None
    base = profile["pitch"]
    for vowel, weight, stress in sylls:
        sd = (dur - gap * (nsyll - 1)) * weight / total_w
        ns = int(SR * sd)
        target = [(f * profile["fscale"] * rng.uniform(0.96, 1.04), bw) for f, bw in VOWELS[vowel]]
        start = prev_target if prev_target is not None else target
        prev_target = target
        y1 = [0.0, 0.0, 0.0]
        y2 = [0.0, 0.0, 0.0]
        phase = 0.0
        f_cycle = base
        amp = 1.0
        oq = 0.72
        nb_prev = 0.0
        x_prev = 0.0
        last_coeffs = None
        last_forms = None
        for j in range(ns):
            t = j / SR
            st = t / sd
            f_contour = base * (1.0 + 0.32 * math.sin(math.pi * min(1.0, t / (0.28 * dur)))) * (1.0 - 0.22 * t / dur)
            f_contour *= 1.0 + (stress - 1.0) * math.sin(math.pi * min(1.0, st))
            if phase >= 2 * math.pi:
                phase -= 2 * math.pi
                f_cycle = f_contour * (1.0 + rng.uniform(-0.009, 0.009))
                amp = 1.0 + rng.uniform(-0.06, 0.06)
                oq = 0.70 + rng.uniform(-0.03, 0.03)
            phase += 2 * math.pi * f_cycle / SR
            p = (phase / (2 * math.pi)) % 1.0
            if p < oq:
                q = p / oq
                glott = 0.5 * (3 * q * q - 2 * q * q * q)
            else:
                glott = 0.0
            forms = []
            for k in range(3):
                if t < 0.07:
                    a = t / 0.07
                    fk = start[k][0] * (1 - a) + target[k][0] * a
                    bwk = start[k][1] * (1 - a) + target[k][1] * a
                else:
                    fk, bwk = target[k]
                forms.append((fk, bwk))
            if forms != last_forms:
                last_coeffs = []
                for fk, bwk in forms:
                    w = 2 * math.pi * fk / SR
                    R = math.exp(-math.pi * bwk / SR)
                    last_coeffs.append((2 * R * math.cos(w), -R * R))
                last_forms = forms
            x = glott * amp
            for k in range(3):
                a1, a2 = last_coeffs[k]
                y = x + a1 * y1[k] + a2 * y2[k]
                y2[k] = y1[k]
                y1[k] = y
                x = y
            env = min(1.0, t / 0.012) * math.exp(-t / (sd * 0.42))
            if t > sd - 0.03:
                env *= max(0.0, (sd - t) / 0.03)
            nb = rng.uniform(-1, 1)
            breath = 0.05 * (nb - nb_prev)
            nb_prev = nb
            out[pos + j] += ((x - x_prev) * 0.8 + breath) * env
            x_prev = x
        pos += ns + int(SR * gap)
    peak = max(1e-6, max(abs(v) for v in out))
    return [v / peak * 0.85 for v in out]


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


def gen_spells(d):
    for sp in load_spells("data/spells.txt"):
        cid = int(sp.get("characterId", "0"))
        event = sp.get("event", "single")
        name = sp.get("spellName", event)
        sfx = sp.get("sfx", f"spell_c{cid}_{event}.wav")
        profile = VOICE_PROFILES.get(cid, DEFAULT_VOICE_PROFILE)
        seed = stable_seed(cid, event, name)
        write_wav(f"{d}/{sfx}", voice_yell(profile, seed))


def main():
    d = "data/sounds"
    write_wav(f"{d}/hover.wav", blip(1200, 0.035, 0.18, slide_to=1700, attack=0.001, decay_tau=0.014, snap=0.15))
    write_wav(f"{d}/click.wav", concat(blip(520, 0.055, 0.5, slide_to=300, attack=0.001, decay_tau=0.03), silence(0.004), blip(340, 0.05, 0.35, slide_to=220, attack=0.001, decay_tau=0.03)))
    write_wav(f"{d}/line.wav", concat(blip(660, 0.07, 0.45, slide_to=990, attack=0.001, decay_tau=0.05), blip(990, 0.13, 0.45, slide_to=1420, attack=0.001, decay_tau=0.09)))
    write_wav(f"{d}/tetris.wav", concat(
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
