import math
import os
import struct
import sys
import time
import wave
from array import array

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_music as gm

SR = 22050
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "music")
TWO_PI = 2.0 * math.pi


def lowpass(x, fc):
    a = 1.0 - math.exp(-TWO_PI * fc / SR)
    y = 0.0
    out = array("f", [0.0]) * len(x)
    for i in range(len(x)):
        y += a * (x[i] - y)
        out[i] = y
    return out


def highpass(x):
    out = array("f", [0.0]) * len(x)
    prev = 0.0
    for i in range(len(x)):
        out[i] = x[i] - prev
        prev = x[i]
    return out


def adsr(n, a, r):
    out = array("f", [0.0]) * n
    for i in range(n):
        t = i / SR
        if t < a:
            out[i] = t / a if a > 0 else 1.0
        elif t < n / SR - r:
            out[i] = 1.0
        else:
            rem = n / SR - t
            out[i] = rem / r if r > 0 else 0.0
    return out


def lead(f, dur, vol):
    n = max(1, int(dur * SR))
    out = array("f", [0.0]) * n
    ph = 0.0
    mph = 0.0
    vib_t = 0.0
    for i in range(n):
        t = i / SR
        vib = 1.0 + 0.006 * math.sin(TWO_PI * 5.5 * t) * min(1.0, t / 0.08)
        w = TWO_PI * f * vib
        ph += w / SR
        mph += TWO_PI * f * 2.0 / SR
        idx = 2.6 * math.exp(-t / 0.22) + 0.25
        out[i] = math.sin(ph + idx * math.sin(mph))
    out = lowpass(out, 6800)
    e = adsr(n, 0.008, 0.07)
    return [out[i] * e[i] * vol * 0.5 for i in range(n)]


def bell(f, dur, vol):
    n = max(1, int(dur * SR))
    out = array("f", [0.0]) * n
    ph = 0.0
    mph = 0.0
    for i in range(n):
        t = i / SR
        ph += TWO_PI * f / SR
        mph += TWO_PI * f * 3.01 / SR
        idx = 3.6 * math.exp(-t / 0.35)
        out[i] = math.sin(ph + idx * math.sin(mph)) * math.exp(-t / (dur * 0.45 + 0.12))
    out = lowpass(out, 8200)
    return [v * vol * 0.42 for v in out]


def pad(f, dur, vol):
    n = max(1, int(dur * SR))
    out = array("f", [0.0]) * n
    for det in (-0.006, 0.0, 0.006):
        ph = 0.0
        for i in range(n):
            ph += TWO_PI * f * (1.0 + det) / SR
            out[i] += (1.0 if (int(ph / TWO_PI * 2) % 2 == 0) else -1.0) * 0.33
    out = lowpass(out, 2900)
    e = adsr(n, 0.09, 0.25)
    return [out[i] * e[i] * vol * 0.30 for i in range(n)]


def bass(f, dur, vol):
    n = max(1, int(dur * SR))
    out = array("f", [0.0]) * n
    ph = 0.0
    for i in range(n):
        t = i / SR
        ph += TWO_PI * f / SR
        saw = 2.0 * ((ph / TWO_PI) % 1.0) - 1.0
        out[i] = saw * 0.7 + math.sin(ph) * 0.6
    out = lowpass(out, 750)
    e = adsr(n, 0.005, 0.05)
    return [out[i] * e[i] * vol * 0.55 for i in range(n)]


def arp(f, dur, vol):
    n = max(1, int(dur * SR))
    out = array("f", [0.0]) * n
    ph = 0.0
    for i in range(n):
        t = i / SR
        ph += TWO_PI * f / SR
        out[i] = (math.sin(ph) + 0.35 * math.sin(3 * ph)) * math.exp(-t / 0.11)
    out = lowpass(out, 5200)
    return [v * vol * 0.30 for v in out]


def brass(f, dur, vol):
    n = max(1, int(dur * SR))
    out = array("f", [0.0]) * n
    harm = [1.0, 0.55, 0.38, 0.26, 0.18, 0.12]
    for det in (-0.004, 0.004):
        phs = [0.0] * len(harm)
        for i in range(n):
            t = i / SR
            acc = 0.0
            for h in range(len(harm)):
                phs[h] += TWO_PI * f * (h + 1) * (1.0 + det) / SR
                acc += harm[h] * math.sin(phs[h])
            out[i] += acc * 0.5
    out = lowpass(out, 4600)
    e = adsr(n, 0.015, 0.06)
    dec = [math.exp(-(i / SR) / (dur * 0.4 + 0.08)) for i in range(n)]
    return [out[i] * e[i] * dec[i] * vol * 0.34 for i in range(n)]


def kick(dur, vol):
    n = max(1, int(dur * SR))
    out = array("f", [0.0]) * n
    ph = 0.0
    for i in range(n):
        t = i / SR
        f = 46.0 + 105.0 * math.exp(-t / 0.028)
        ph += TWO_PI * f / SR
        out[i] = math.sin(ph) * math.exp(-t / 0.11)
    return [v * vol * 0.9 for v in out]


def snare(dur, vol):
    n = max(1, int(dur * SR))
    out = array("f", [0.0]) * n
    ph = 0.0
    seed = 22222
    for i in range(n):
        t = i / SR
        seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
        nz = (seed / 0x3FFFFFFF) - 1.0
        ph += TWO_PI * 185.0 / SR
        out[i] = nz * math.exp(-t / 0.085) + math.sin(ph) * math.exp(-t / 0.07) * 0.6
    out = highpass(out)
    out = lowpass(out, 7500)
    return [v * vol * 0.5 for v in out]


def hat(dur, vol):
    n = max(1, int(dur * SR))
    out = array("f", [0.0]) * n
    seed = 7777
    for i in range(n):
        t = i / SR
        seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
        nz = (seed / 0x3FFFFFFF) - 1.0
        out[i] = nz * math.exp(-t / 0.028)
    out = highpass(out)
    out = highpass(out)
    return [v * vol * 0.32 for v in out]


def crash(dur, vol):
    n = max(1, int(dur * SR))
    out = array("f", [0.0]) * n
    seed = 9999
    for i in range(n):
        t = i / SR
        seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
        nz = (seed / 0x3FFFFFFF) - 1.0
        out[i] = nz * math.exp(-t / 0.45)
    out = highpass(out)
    out = lowpass(out, 9000)
    return [v * vol * 0.4 for v in out]


def riser(dur, vol):
    n = max(1, int(dur * SR))
    out = array("f", [0.0]) * n
    seed = 5555
    for i in range(n):
        t = i / SR
        seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
        nz = (seed / 0x3FFFFFFF) - 1.0
        out[i] = nz * (0.25 + 0.75 * t / dur) * min(1.0, t / (dur * 0.7) + 0.05)
    out = highpass(out)
    return [v * vol * 0.30 for v in out]


VOICES = {
    "lead": lead, "bell": bell, "pad": pad, "strings": pad, "bass": bass,
    "arp": arp, "stab": brass, "brass": brass,
    "kick": kick, "snare": snare, "hat": hat, "crash": crash, "riser": riser,
}


def render(events, bars, bpm, loop):
    step_sec = 15.0 / bpm
    total = int(round(bars * 16 * step_sec * SR))
    buf = array("f", [0.0]) * total
    cache = {}
    for (st, note, ln, kind, vol) in events:
        dur = ln * step_sec
        key = (kind, note, ln, round(vol, 3))
        samples = cache.get(key)
        if samples is None:
            vf = VOICES.get(kind, lead)
            if kind in ("kick", "snare", "hat", "crash", "riser"):
                samples = vf(dur, vol)
            else:
                samples = vf(gm.freq(note), dur, vol)
            cache[key] = samples
        start = int(round(st * step_sec * SR))
        swing = 0.0
        if st % 2 == 1:
            start += int(round(0.04 * step_sec * SR))
        n = len(samples)
        if loop:
            for i in range(n):
                buf[(start + i) % total] += samples[i]
        else:
            end = min(total, start + n)
            for i in range(end - start):
                buf[start + i] += samples[i]
    peak = 0.0
    for v in buf:
        a = -v if v < 0.0 else v
        if a > peak:
            peak = a
    drive = 1.35
    td = math.tanh(drive)
    out = array("f", [0.0]) * total
    for i in range(total):
        out[i] = math.tanh(buf[i] * drive) / td
    peak = 0.0
    for v in out:
        a = -v if v < 0.0 else v
        if a > peak:
            peak = a
    scale = 0.85 / peak if peak > 0.85 else 1.0
    return [v * scale for v in out]


def write_wav(path, samples):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(b"".join(struct.pack("<h", max(-32767, min(32767, int(s * 32767)))) for s in samples))


def main():
    total_bytes = 0
    for name, song in gm.TRACKS[:6]:
        t0 = time.time()
        events, bars = gm.build(song)
        samples = render(events, bars, song["bpm"], song.get("loop", True))
        path = os.path.normpath(os.path.join(OUT, name + ".wav"))
        write_wav(path, samples)
        peak = max(abs(v) for v in samples)
        size = os.path.getsize(path)
        total_bytes += size
        print("%-10s %6.2fs %6.2f MB peak %.3f %5.1fs render  %s" % (
            name + ".wav", len(samples) / SR, size / 1e6, peak, time.time() - t0,
            "loop" if song.get("loop", True) else "stinger"), flush=True)
    print("total %.2f MB" % (total_bytes / 1e6))


if __name__ == "__main__":
    main()
