"""Generate the hard-drop sound, data/sounds/place.wav (pure stdlib).

Every other sound comes from tools/audio/gen_festival.py.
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


def main():
    write_wav("data/sounds/place.wav", concat(blip(190, 0.06, 0.6, slide_to=95, attack=0.001, decay_tau=0.025, harm=(0.7, 0.2, 0.08), snap=0.5), silence(0.005), blip(120, 0.05, 0.3, slide_to=70, attack=0.001, decay_tau=0.03, snap=0.3)))


if __name__ == "__main__":
    main()
