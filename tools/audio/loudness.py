"""Loudness of the clear sounds, standard library only (no numpy).

    python3 tools/audio/loudness.py               # the clear ladder
    python3 tools/audio/loudness.py a.wav b.wav   # any files

For each file: the peak sample, the RMS of the loudest 50 ms (the level
gen_festival.py sets), and a LUFS-like momentary loudness: the signal through
the ITU-R BS.1770 K-weighting filters (a high shelf around 1.7 kHz and a
high-pass around 38 Hz), then the loudest 400 ms window, -0.691 + 10 log10 of
its mean square. A sound shorter than 400 ms is measured with silence after
it, as the ear hears it. Both levels are in dB relative to full scale.
"""
import array
import math
import os
import sys
import wave

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOUNDS = os.path.join(ROOT, "data", "sounds")
# The clear ladder, weakest attack first, as the game picks the sounds
# (clearSfx), with what layers on top of it: the 4+ "big attack" accent
# (bigattack.wav) and the perfect clear chime.
LADDER = [
    ("single", ["line"]),
    ("double", ["line_double"]),
    ("triple", ["line_triple"]),
    ("mini / other spin", ["tspin"]),
    ("T-spin single", ["tspin_single"]),
    ("tetorisu", ["tetorisu", "bigattack"]),
    ("T-spin double", ["tspin_double", "bigattack"]),
    ("T-spin triple", ["tspin_triple", "bigattack"]),
    ("perfect clear", ["line", "perfectclear", "bigattack"]),
]


def read(path):
    with wave.open(path, "rb") as w:
        assert w.getsampwidth() == 2, path
        rate, ch = w.getframerate(), w.getnchannels()
        data = array.array("h", w.readframes(w.getnframes()))
    if sys.byteorder == "big":
        data.byteswap()
    mono = [sum(data[i:i + ch]) / (ch * 32768.0) for i in range(0, len(data), ch)]
    return mono, rate


def biquad(x, b, a):
    y, x1, x2, y1, y2 = [], 0.0, 0.0, 0.0, 0.0
    for s in x:
        o = b[0] * s + b[1] * x1 + b[2] * x2 - a[1] * y1 - a[2] * y2
        x2, x1, y2, y1 = x1, s, y1, o
        y.append(o)
    return y


def k_weight(x, rate):
    # BS.1770 stage 1 (high shelf) and stage 2 (RLB high-pass), derived for any rate
    f0, g, q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    k = math.tan(math.pi * f0 / rate)
    vh = 10 ** (g / 20)
    vb = vh ** 0.4996667741545416
    a0 = 1 + k / q + k * k
    b = [(vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0]
    a = [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0]
    x = biquad(x, b, a)
    f0, q = 38.13547087602444, 0.5003270373238773
    k = math.tan(math.pi * f0 / rate)
    a0 = 1 + k / q + k * k
    a = [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0]
    return biquad(x, [1, -2, 1], a)


def window_max(sq, n, hop):
    best = 0.0
    run = sum(sq[:n])
    best = run
    for i in range(n, len(sq)):
        run += sq[i] - sq[i - n]
        if (i - n) % hop == 0 and run > best:
            best = run
    return best / n


def measure(x, rate):
    peak = max(abs(s) for s in x)
    pad = x + [0.0] * int(0.4 * rate)
    rms50 = window_max([s * s for s in pad], int(0.05 * rate), 1)
    kw = k_weight(pad, rate)
    mom = window_max([s * s for s in kw], int(0.4 * rate), int(0.01 * rate))
    return (20 * math.log10(peak + 1e-12), 10 * math.log10(rms50 + 1e-12),
            -0.691 + 10 * math.log10(mom + 1e-12))


def layered(names):
    """The files mixed as the game plays them (all start together)."""
    out, rate = [], 44100
    for n in names:
        x, rate = read(os.path.join(SOUNDS, n + ".wav"))
        if len(x) > len(out):
            out += [0.0] * (len(x) - len(out))
        for i, s in enumerate(x):
            out[i] += s
    return out, rate


def main():
    if len(sys.argv) > 1:
        for p in sys.argv[1:]:
            pk, r50, lu = measure(*read(p))
            print(f"{os.path.basename(p):28s} peak {pk:6.1f} dBFS  rms50 {r50:6.1f} dB  momentary {lu:6.1f} LUFS")
        return
    print("| clear | plays | peak dBFS | loudest 50 ms RMS dB | momentary LUFS |")
    print("|---|---|---|---|---|")
    for label, names in LADDER:
        names = [n for n in names if os.path.exists(os.path.join(SOUNDS, n + ".wav"))]
        pk, r50, lu = measure(*layered(names))
        print(f"| {label} | {' + '.join(names)} | {pk:.1f} | {r50:.1f} | {lu:.1f} |")


if __name__ == "__main__":
    main()
