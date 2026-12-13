#!/usr/bin/env python3
"""Generate the game's sound effects as 16-bit mono WAVs in data/sounds/.

Pure stdlib (wave + math), no samples, no network. Smooth/bubbly style:
sine oscillators with a soft attack and exponential decay, plus a slightly
detuned second sine for warmth. Run from the repo root:
    python3 tools/gen_sounds.py
"""
import math
import os
import struct
import wave

SR = 22050  # sample rate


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
        decay_tau = dur / 3.0  # smooth exponential tail by default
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
    # hover: soft, quiet, high blip
    write_wav(f"{d}/hover.wav", tone(950, 0.07, 0.22, attack=0.005, decay_tau=0.03))
    # click: gentle "pop" with a soft pitch drop
    write_wav(f"{d}/click.wav", tone(420, 0.10, 0.45, slide_to=240, decay_tau=0.05))
    # line clear: two-note chime, rising
    write_wav(f"{d}/line.wav", concat(tone(620, 0.12, 0.4, decay_tau=0.07),
                                       tone(930, 0.18, 0.4, decay_tau=0.10)))
    # tetris: warm four-note major arpeggio
    write_wav(f"{d}/tetris.wav", concat(
        tone(523, 0.12, 0.42, decay_tau=0.08), tone(659, 0.12, 0.42, decay_tau=0.08),
        tone(784, 0.12, 0.42, decay_tau=0.08), tone(1047, 0.30, 0.45, decay_tau=0.18)))
    # t-spin: smooth bubbly sweep upward
    write_wav(f"{d}/tspin.wav", tone(380, 0.28, 0.45, slide_to=1500, attack=0.01, decay_tau=0.12))
    # place: soft low thud
    write_wav(f"{d}/place.wav", tone(160, 0.12, 0.55, slide_to=80, decay_tau=0.06))
    # spin: smooth whoosh-like glide up
    write_wav(f"{d}/spin.wav", tone(300, 0.22, 0.4, slide_to=1100, attack=0.015, decay_tau=0.10))
    # garbage: prominent metallic "clang" — inharmonic partials + noise burst
    import random
    rng = random.Random(7)
    n = int(SR * 0.4)
    clang = []
    for i in range(n):
        t = i / SR
        env = math.exp(-t / 0.09)
        s = sum(math.sin(2 * math.pi * f * t) / k
                for k, f in enumerate([187, 289, 421, 566, 731, 919], start=1))
        s += 0.4 * rng.uniform(-1, 1) * math.exp(-t / 0.02)  # metallic noise burst
        clang.append(0.55 * env * s)
    write_wav(f"{d}/garbage.wav", clang)
    # alarm: quiet two-tone soft beep
    write_wav(f"{d}/alarm.wav", concat(tone(740, 0.09, 0.22, decay_tau=0.05),
                                       tone(587, 0.12, 0.22, decay_tau=0.07)))
    # garbage cancel: bright little major chime
    write_wav(f"{d}/cancel.wav", concat(
        tone(660, 0.10, 0.4, decay_tau=0.06), tone(880, 0.10, 0.4, decay_tau=0.06),
        tone(1320, 0.18, 0.45, decay_tau=0.12)))
    # countdown beep: clean soft sine
    write_wav(f"{d}/count.wav", tone(880, 0.14, 0.4, attack=0.005, decay_tau=0.08))
    # go: higher, warm, slightly longer
    write_wav(f"{d}/go.wav", tone(1320, 0.30, 0.45, attack=0.005, decay_tau=0.15))
    # perfect clear: triumphant rising major fanfare (C5 E5 G5 C6) with a
    # bright fifth shimmer and a long warm tail
    write_wav(f"{d}/perfectclear.wav", concat(
        tone(523, 0.14, 0.42, decay_tau=0.09), tone(659, 0.14, 0.42, decay_tau=0.09),
        tone(784, 0.14, 0.42, decay_tau=0.09), tone(1047, 0.22, 0.46, decay_tau=0.14),
        tone(1319, 0.55, 0.40, decay_tau=0.30),
        tone(2093, 0.55, 0.18, decay_tau=0.30)))
    # finesse error: understated referee-whistle — a quiet pure sine with
    # vibrato, gliding down a minor third (negative, but soft)
    n = int(SR * 0.30)
    whistle = []
    f0, f1 = 880.0, 698.0  # A5 -> F5
    for i in range(n):
        t = i / SR
        f = f0 + (f1 - f0) * (i / n)
        f *= 1.0 + 0.006 * math.sin(2 * math.pi * 11.0 * t)  # vibrato
        env = min(1.0, t / 0.02) * math.exp(-t / 0.22)
        whistle.append(0.20 * env * math.sin(2 * math.pi * f * t))
    write_wav(f"{d}/finesse.wav", whistle)
    # zen zone start: rising shimmer stack (soft major chord sweep up)
    write_wav(f"{d}/zenstart.wav", concat(
        tone(392, 0.35, 0.30, slide_to=784, attack=0.03, decay_tau=0.25),
        tone(523, 0.35, 0.25, slide_to=1047, attack=0.03, decay_tau=0.25),
        tone(659, 0.45, 0.25, slide_to=1319, attack=0.03, decay_tau=0.30)))
    # zen zone detonation: glass shatter — bright noise burst + high
    # inharmonic "glass" partials with very fast decay
    rng = random.Random(42)
    n = int(SR * 0.5)
    shatter = []
    glass_partials = [2093, 2637, 3136, 3920, 4978, 6272]
    for i in range(n):
        t = i / SR
        env = math.exp(-t / 0.06)
        s = rng.uniform(-1, 1) * math.exp(-t / 0.015)  # initial crack
        s += sum(0.6 * math.sin(2 * math.pi * f * t + rng.uniform(0, 6.28)) / k
                 for k, f in enumerate(glass_partials, start=1)) * env
        shatter.append(0.5 * s)
    write_wav(f"{d}/zenshatter.wav", shatter)
    # hold: quick soft "swap" — two alternating blips with a pitch step
    write_wav(f"{d}/hold.wav", concat(
        tone(520, 0.06, 0.32, decay_tau=0.04), silence(0.02),
        tone(390, 0.09, 0.32, decay_tau=0.05)))
    # undo: magical rewind — bright descending gliss with a shimmer layer
    write_wav(f"{d}/undo.wav", concat(
        tone(1400, 0.28, 0.35, slide_to=320, attack=0.008, decay_tau=0.12),
        tone(2100, 0.22, 0.18, slide_to=480, attack=0.01, decay_tau=0.10)))
    # combo notes: C major scale ascending from C4, one per combo step
    # (combo x2 = C4, x3 = D4, ... wrapping up octaves), soft bell-like tone
    scale = [0, 2, 4, 5, 7, 9, 11]  # C D E F G A B
    for i in range(16):
        semi = scale[i % 7] + 12 * (i // 7)
        freq = 261.63 * (2 ** (semi / 12.0))  # C4 = 261.63 Hz
        write_wav(f"{d}/combo{i}.wav", concat(
            tone(freq, 0.20, 0.40, decay_tau=0.10),
            tone(freq * 2, 0.20, 0.12, decay_tau=0.08)))
    # thunder: low rumble when a big combo breaks — crude-lowpassed noise plus
    # a sine that pitch-drops, long swell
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
    print("wrote", len(os.listdir(d)), "wav files to", d)


if __name__ == "__main__":
    main()
