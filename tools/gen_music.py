"""Generate tetorisu's music as 16-bit mono WAVs in data/music/.

Pure stdlib (wave + math + array), no samples, no network. Anime-OST palette
per the studio art-direction rule (no chiptune identity): 5-voice supersaw +
FM-sparkle melodic leads, FM bells, filter-swept plucks, lush detuned string
pads, reese bass with sub, layered acoustic-ish drums. All note data
(melody/chord/bass/drums) is declared below as Python data. Loop tracks are
rendered with wraparound placement so the loop point is seamless; every track
also exports as a standard MIDI file to .audit/midi/ for DAW production.
Run from the repo root:
    python3 tools/gen_music.py
"""
import math
import os
import random
import struct
import wave
from array import array

SR = 22050
STEPS = 16
RNG = random.Random(20240607)
SEMI = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]


def note_to_midi(note):
    i = 1
    acc = 0
    if note[1] in "#b":
        acc = 1 if note[1] == "#" else -1
        i = 2
    return SEMI[note[0].upper()] + acc + (int(note[i:]) + 1) * 12


def midi_to_freq(m):
    return 440.0 * 2.0 ** ((m - 69) / 12.0)


def up(note, semis):
    m = note_to_midi(note) + semis
    return NAMES[m % 12] + str(m // 12 - 1)


def freq(note):
    if isinstance(note, str):
        return midi_to_freq(note_to_midi(note))
    return float(note)


def osc(kind, f, dur, vol, duty=0.25, attack=0.004, release=0.03, vib_hz=0.0, vib_cents=0.0, detune_cents=0.0, harmonics=0):
    n = max(1, int(SR * dur))
    out = [0.0] * n
    phase = 0.0
    tp = 2.0 * math.pi
    for i in range(n):
        t = i / SR
        fr = f * (2.0 ** (detune_cents / 1200.0))
        if vib_hz > 0.0:
            fr *= 2.0 ** (vib_cents * math.sin(tp * vib_hz * t) / 1200.0)
        phase += fr / SR
        ph = phase - math.floor(phase)
        if kind == "pulse":
            s = 1.0 if ph < duty else -1.0
        elif kind == "tri":
            s = 4.0 * abs(ph - 0.5) - 1.0
        elif kind == "sine":
            s = math.sin(tp * ph)
        else:
            s = 0.0
            for k in range(1, harmonics + 1):
                s += math.sin(tp * k * ph) / k
            s *= 0.6
        env = 1.0
        if attack > 0.0 and t < attack:
            env = t / attack
        if release > 0.0 and dur - t < release:
            env *= max(0.0, (dur - t) / release)
        out[i] = vol * env * s
    return out


def noise(dur, vol, decay, hp=0.0):
    n = max(1, int(SR * dur))
    out = [0.0] * n
    prev = 0.0
    for i in range(n):
        w = RNG.uniform(-1.0, 1.0)
        s = w - hp * prev
        prev = w
        out[i] = vol * math.exp(-(i / SR) / decay) * s
    return out


def kick(dur, vol):
    n = max(1, int(SR * dur))
    out = [0.0] * n
    phase = 0.0
    for i in range(n):
        t = i / SR
        phase += (46.0 + 90.0 * math.exp(-t / 0.028)) / SR
        click = 0.5 * RNG.uniform(-1.0, 1.0) if t < 0.004 else 0.0
        out[i] = vol * (math.exp(-t / 0.12) * math.sin(2.0 * math.pi * phase) + click * math.exp(-t / 0.002))
    return out


def snare(dur, vol):
    n = max(1, int(SR * dur))
    out = [0.0] * n
    prev = 0.0
    for i in range(n):
        t = i / SR
        w = RNG.uniform(-1.0, 1.0)
        nz = 0.65 * (w - 0.6 * prev)
        prev = w
        body = 0.5 * math.sin(2.0 * math.pi * 185.0 * t) + 0.25 * math.sin(2.0 * math.pi * 311.0 * t) + 0.15 * math.sin(2.0 * math.pi * 490.0 * t)
        out[i] = vol * (nz * math.exp(-t / 0.045) + body * math.exp(-t / 0.07))
    return out


def bell(f, dur, vol):
    n = max(1, int(SR * dur))
    out = [0.0] * n
    phase = 0.0
    tp = 2.0 * math.pi
    for i in range(n):
        t = i / SR
        phase += f / SR
        ph = phase - math.floor(phase)
        s = math.sin(tp * ph) + 0.45 * math.sin(tp * 3.0 * ph) + 0.18 * math.sin(tp * 5.01 * ph)
        env = min(1.0, t / 0.004) * math.exp(-t / (dur * 0.35))
        out[i] = vol * env * s / 1.63
    return out


def riser(dur, vol):
    n = max(1, int(SR * dur))
    out = [0.0] * n
    prev = 0.0
    for i in range(n):
        t = i / SR
        w = RNG.uniform(-1.0, 1.0)
        s = w - 0.7 * prev
        prev = w
        out[i] = vol * (t / dur) * math.exp(-max(0.0, t - dur * 0.7) / (dur * 0.12)) * s
    return out


def supersaw(f, dur, vol, attack=0.006, release=0.05, vib_hz=5.0, vib_cents=12.0):
    dets = (-14.0, -7.0, 0.0, 7.0, 14.0)
    n = max(1, int(SR * dur))
    out = [0.0] * n
    tp = 2.0 * math.pi
    phases = [0.0] * len(dets)
    for i in range(n):
        t = i / SR
        vib = 2.0 ** (vib_cents * math.sin(tp * vib_hz * t) / 1200.0) if vib_hz > 0.0 else 1.0
        s = 0.0
        for k, d in enumerate(dets):
            phases[k] += f * vib * (2.0 ** (d / 1200.0)) / SR
            ph = phases[k] - math.floor(phases[k])
            s += 2.0 * ph - 1.0
        env = 1.0
        if attack > 0.0 and t < attack:
            env = t / attack
        if release > 0.0 and dur - t < release:
            env *= max(0.0, (dur - t) / release)
        out[i] = vol * env * s / len(dets)
    return out


def fm(f, dur, vol, index=3.0, index_decay=0.7, attack=0.004, release=0.1):
    n = max(1, int(SR * dur))
    out = [0.0] * n
    tp = 2.0 * math.pi
    cp = 0.0
    mp = 0.0
    for i in range(n):
        t = i / SR
        idx = index * math.exp(-t / max(0.01, dur * index_decay))
        mp += f / SR
        cp += f * (1.0 + idx * math.sin(tp * (mp - math.floor(mp)))) / SR
        env = 1.0
        if attack > 0.0 and t < attack:
            env = t / attack
        if release > 0.0 and dur - t < release:
            env *= max(0.0, (dur - t) / release)
        out[i] = vol * env * math.sin(tp * (cp - math.floor(cp)))
    return out


def pluck(f, dur, vol, attack=0.002, release=0.03, fc0=500.0, fc1=7000.0):
    n = max(1, int(SR * dur))
    out = [0.0] * n
    tp = 2.0 * math.pi
    ph = 0.0
    y = 0.0
    for i in range(n):
        t = i / SR
        k = t / dur if dur > 0.0 else 1.0
        fc = fc0 + (fc1 - fc0) * (1.0 - math.exp(-3.0 * k))
        a = 1.0 - math.exp(-tp * fc / SR)
        ph += f / SR
        p = ph - math.floor(ph)
        y += a * ((2.0 * p - 1.0) - y)
        env = min(1.0, t / attack) * math.exp(-t / (dur * 0.45))
        if release > 0.0 and dur - t < release:
            env *= max(0.0, (dur - t) / release)
        out[i] = vol * env * y * 2.0
    return out


def reese(f, dur, vol, drop_cents=30.0, fc=900.0):
    n = max(1, int(SR * dur))
    out = [0.0] * n
    tp = 2.0 * math.pi
    dets = (-9.0, 0.0, 9.0)
    phases = [0.0] * 3
    y = 0.0
    for i in range(n):
        t = i / SR
        k = min(1.0, t / 0.12)
        fr = f * 2.0 ** (-drop_cents * k / 1200.0)
        s = 0.0
        for j in range(3):
            phases[j] += fr * (2.0 ** (dets[j] / 1200.0)) / SR
            p = phases[j] - math.floor(phases[j])
            s += 2.0 * p - 1.0
        a = 1.0 - math.exp(-tp * fc / SR)
        y += a * (s / 3.0 - y)
        env = 1.0
        if t < 0.01:
            env = t / 0.01
        if dur - t < 0.05:
            env *= max(0.0, (dur - t) / 0.05)
        out[i] = vol * env * y * 2.2
    return out


def hoover(f, dur, vol):
    n = max(1, int(SR * dur))
    out = [0.0] * n
    tp = 2.0 * math.pi
    dets = (-12.0, -4.0, 4.0, 12.0)
    phases = [0.0] * 4
    y = 0.0
    for i in range(n):
        t = i / SR
        sweep = min(1.0, t / (dur * 0.35))
        fr = f * 2.0 ** ((1.0 - sweep) * 4.0 / 12.0)
        s = 0.0
        for j in range(4):
            phases[j] += fr * (2.0 ** (dets[j] / 1200.0)) / SR
            p = phases[j] - math.floor(phases[j])
            s += 2.0 * p - 1.0
        fc = 1200.0 + 4000.0 * sweep
        a = 1.0 - math.exp(-tp * fc / SR)
        y += a * (s / 4.0 - y)
        env = 1.0
        if t < 0.02:
            env = t / 0.02
        if dur - t < 0.08:
            env *= max(0.0, (dur - t) / 0.08)
        out[i] = vol * env * y * 2.4
    return out


def subdrop(dur, vol):
    n = max(1, int(SR * dur))
    out = [0.0] * n
    ph = 0.0
    for i in range(n):
        t = i / SR
        ph += (40.0 + 60.0 * math.exp(-t / 0.05)) / SR
        out[i] = vol * math.sin(2.0 * math.pi * ph) * math.exp(-t / (dur * 0.4))
    return out


def amen(dur, vol):
    n = max(1, int(SR * dur))
    out = [0.0] * n
    prev = 0.0
    ph = 0.0
    slice_len = max(1, int(SR * dur / 16.0))
    pitches = [1.0, 1.0, 1.26, 0.79, 1.0, 1.19, 0.89, 1.0, 1.0, 1.41, 0.71, 1.0, 1.12, 0.94, 1.0, 1.0]
    for i in range(n):
        t = i / SR
        sl = i // slice_len
        ph += 180.0 * pitches[sl % 16] / SR
        w = RNG.uniform(-1.0, 1.0)
        nz = w - 0.5 * prev
        prev = w
        body = math.sin(2.0 * math.pi * (ph - math.floor(ph)))
        out[i] = vol * math.exp(-t / (dur * 0.30)) * (0.6 * nz + 0.8 * body)
    return out


def strings(f, dur, vol):
    n = max(1, int(SR * dur))
    out = [0.0] * n
    tp = 2.0 * math.pi
    dets = (-6.0, 6.0)
    phases = [0.0, 0.0]
    for i in range(n):
        t = i / SR
        vib_env = min(1.0, max(0.0, (t - 0.18) / 0.35))
        vib = 2.0 ** (vib_env * 18.0 * math.sin(tp * 4.8 * t) / 1200.0)
        s = 0.0
        for j in range(2):
            phases[j] += f * vib * (2.0 ** (dets[j] / 1200.0)) / SR
            ph = phases[j] - math.floor(phases[j])
            for k in range(1, 5):
                s += math.sin(tp * k * ph) / k
        env = 1.0
        if t < 0.12:
            env = t / 0.12
        if dur - t < 0.25:
            env *= max(0.0, (dur - t) / 0.25)
        out[i] = vol * env * s * 0.6 / 2.0
    return out


def voice(kind, f, dur, vol):
    if kind == "kick":
        a = kick(dur, vol)
        b = subdrop(min(0.3, dur), vol * 0.5)
        return [x + y for x, y in zip(a, b)]
    if kind == "snare":
        return snare(dur, vol)
    if kind == "hat":
        return noise(dur, vol, 0.018 if dur < 0.12 else 0.09, hp=0.75)
    if kind == "crash":
        return noise(dur, vol, 0.7, hp=0.6)
    if kind == "riser":
        return riser(dur, vol)
    if kind == "bell":
        return fm(f, dur, vol, index=3.2, index_decay=0.9, release=max(0.1, dur * 0.5))
    if kind == "pad":
        a = osc("saw", f, dur, vol * 0.5, attack=0.08, release=0.15, harmonics=6)
        b = osc("saw", f, dur, vol * 0.5, attack=0.08, release=0.15, harmonics=6, detune_cents=7.0)
        return [x + y for x, y in zip(a, b)]
    if kind == "strings":
        return strings(f, dur, vol)
    if kind == "lead":
        a = supersaw(f, dur, vol * 0.5)
        b = fm(f * 2.0, dur, vol * 0.18, index=1.8, index_decay=0.5)
        return [x + y for x, y in zip(a, b)]
    if kind == "stab":
        return supersaw(f, dur, vol, attack=0.004, release=0.09, vib_hz=0.0)
    if kind == "arp":
        return pluck(f, dur, vol)
    if kind == "bass":
        a = reese(f, dur, vol * 0.75, drop_cents=18.0, fc=750.0)
        b = osc("sine", f / 2.0, dur, vol * 0.4, attack=0.005, release=0.04)
        return [x + y for x, y in zip(a, b)]
    if kind == "reese":
        return reese(f, dur, vol)
    if kind == "hoover":
        return hoover(f, dur, vol)
    if kind == "sub":
        return subdrop(dur, vol)
    if kind == "amen":
        return amen(dur, vol)
    return osc(kind, f, dur, vol)


def s(x):
    return x.split()


def mel_events(tokens, bar, kind, vol):
    if len(tokens) > STEPS:
        raise ValueError("bar pattern longer than %d steps" % STEPS)
    if len(tokens) < STEPS:
        tokens = tokens + ["."] * (STEPS - len(tokens))
    ev = []
    i = 0
    while i < STEPS:
        t = tokens[i]
        if t != ".":
            j = i
            while j < STEPS and tokens[j] == t:
                j += 1
            ev.append((bar * STEPS + i, t, j - i, kind, vol))
            i = j
        else:
            i += 1
    return ev


def drum_events(pattern, bar, vol_scale):
    if len(pattern) != STEPS:
        raise ValueError("drum pattern must have %d steps" % STEPS)
    ev = []
    for i, ch in enumerate(pattern):
        st = bar * STEPS + i
        if ch == "x":
            ev.append((st, 0, 1, "kick", 0.85 * vol_scale))
        elif ch == "o":
            ev.append((st, 0, 1, "snare", 0.6 * vol_scale))
        elif ch == "g":
            ev.append((st, 0, 1, "snare", 0.22 * vol_scale))
        elif ch == "-":
            ev.append((st, 0, 1, "hat", 0.16 * vol_scale))
        elif ch == "=":
            ev.append((st, 0, 1, "hat", 0.26 * vol_scale))
        elif ch == "H":
            ev.append((st, 0, 3, "hat", 0.2 * vol_scale))
        elif ch == "c":
            ev.append((st, 0, 8, "crash", 0.3 * vol_scale))
    return ev


def arp_events(chord, bar, oct_shift, every, vol, updown):
    tones = list(chord)
    if updown and len(chord) > 2:
        tones = chord + chord[-2:0:-1]
    ev = []
    st = 0
    idx = 0
    while st < STEPS:
        note = tones[idx % len(tones)]
        ev.append((bar * STEPS + st, up(note, oct_shift), max(1, int(every * 0.9)), "arp", vol))
        st += every
        idx += 1
    return ev


def bass8(root):
    hi = up(root, 12)
    toks = []
    for st in range(STEPS):
        if st % 2 == 0:
            toks.append(hi if st == 14 else root)
        else:
            toks.append(".")
    return toks


def bass_half(root):
    return [root] + ["."] * 7 + [up(root, 7)] + ["."] * 7


def bass_whole(root):
    return [root] + ["."] * 15


def build(song):
    events = []
    bar = 0
    for name in song["form"]:
        ph = song["phrases"][name]
        for b in range(ph["bars"]):
            chord = ph["chords"][b % len(ph["chords"])]
            if ph.get("melody"):
                events += mel_events(s(ph["melody"][b % len(ph["melody"])]), bar, ph.get("melody_kind", "lead"), ph.get("melody_vol", 0.5))
            if ph.get("bass"):
                events += mel_events(ph["bass"][b % len(ph["bass"])], bar, ph.get("bass_kind", "bass"), ph.get("bass_vol", 0.5))
            for pat in ph.get("drums", []):
                events += drum_events(pat, bar, ph.get("drum_vol", 1.0))
            if b in ph.get("crash_bars", []):
                events.append((bar * STEPS, 0, 8, "crash", 0.28))
            if b in ph.get("riser_bars", []):
                events.append((bar * STEPS, 0, STEPS, "riser", 0.3))
            if b in ph.get("roll_bars", []):
                events += drum_events("o" * STEPS, bar, 0.5)
            stab_kind = ph.get("stab_kind", "stab")
            for (b_off, st, ln, ch, oct) in ph.get("stabs", []):
                if b_off == b:
                    for note in ch:
                        events.append((bar * STEPS + st, up(note, oct), ln, stab_kind, 0.4))
            if ph.get("arp"):
                events += arp_events(chord, bar, ph.get("arp_oct", 24), ph.get("arp_every", 2), ph.get("arp_vol", 0.2), ph.get("arp_updown", False))
            if ph.get("pad"):
                pad_kind = ph.get("pad_kind", "pad")
                for note in chord:
                    events.append((bar * STEPS, note, STEPS, pad_kind, ph.get("pad_vol", 0.15)))
            if ph.get("drone"):
                events.append((bar * STEPS, ph["drone"], STEPS, "pad", ph.get("drone_vol", 0.07)))
            bar += 1
    return events, bar


def place(buf, start, samples):
    total = len(buf)
    n = len(samples)
    end = start + n
    if end <= total:
        for i in range(n):
            buf[start + i] += samples[i]
    else:
        cut = total - start
        for i in range(cut):
            buf[start + i] += samples[i]
        for i in range(n - cut):
            buf[i] += samples[i]


def render(events, bars, bpm, loop, sr=SR, swing=0.0, pump=0.0, echo=0.0, grit=0.0):
    global SR
    SR = sr
    step_sec = 15.0 / bpm
    total = int(round(bars * STEPS * step_sec * SR))
    buf = array("d", [0.0]) * total
    cache = {}
    kicks = []
    for (st, note, ln, kind, vol) in events:
        dur = ln * step_sec
        key = (kind, note, ln, vol)
        samples = cache.get(key)
        if samples is None:
            samples = voice(kind, freq(note), dur, vol)
            cache[key] = samples
        start = int(round(st * step_sec * SR))
        if swing > 0.0 and st % 2 == 1:
            start += int(round(swing * step_sec * SR))
        if kind == "kick":
            kicks.append(start % total)
        if loop:
            place(buf, start % total, samples)
        elif start < total:
            end = min(total, start + len(samples))
            for i in range(end - start):
                buf[start + i] += samples[i]
    if pump > 0.0:
        length = int(SR * 0.28)
        for p in kicks:
            for i in range(length):
                buf[(p + i) % total] *= 1.0 - pump * math.exp(-(i / SR) / 0.09)
    if echo > 0.0:
        d = max(1, int(round(0.375 * (60.0 / bpm) * SR)))
        for _ in range(2):
            src = list(buf)
            for i in range(total):
                buf[i] = src[i] + echo * 0.6 * src[(i - d) % total]
    if grit > 0.0:
        drive = 1.0 + grit * 3.0
        td = math.tanh(drive)
        for i in range(total):
            buf[i] = math.tanh(buf[i] * drive) / td
    peak = 0.0
    for v in buf:
        a = -v if v < 0.0 else v
        if a > peak:
            peak = a
    scale = 1.0 if peak <= 0.94 else 0.94 / peak
    return [v * scale for v in buf], total


def write_wav(path, samples, sr):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(sr)
        frames = b"".join(struct.pack("<h", max(-32767, min(32767, int(s * 32767)))) for s in samples)
        w.writeframes(frames)


def write_wav_master(path, samples, sr):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    n = len(samples)
    shift = max(1, int(sr * 0.0004))
    frames = bytearray()
    for i in range(n):
        v = max(-8388607, min(8388607, int(samples[i] * 8388607)))
        r = max(-8388607, min(8388607, int(samples[(i - shift) % n] * 8388607)))
        frames += struct.pack("<i", v)[:3]
        frames += struct.pack("<i", r)[:3]
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(3)
        w.setframerate(sr)
        w.writeframes(bytes(frames))


CH_DM = ["D3", "F3", "A3"]
CH_BB = ["Bb2", "D3", "F3"]
CH_F = ["F2", "A2", "C3"]
CH_C = ["C3", "E3", "G3"]
CH_GM = ["G2", "Bb2", "D3"]
CH_A = ["A2", "C#3", "E3"]
CH_AM = ["A2", "C3", "E3"]
CH_G = ["G2", "B2", "D3"]
CH_E = ["E2", "G#2", "B2"]
CH_CMAJ7 = ["C3", "E3", "G3", "B3"]
CH_AM7 = ["A2", "C3", "E3", "G3"]
CH_FMAJ7 = ["F2", "A2", "C3", "E3"]
CH_G6 = ["G2", "B2", "D3", "E3"]
CH_AMAJ7 = ["A2", "C#3", "E3", "G#3"]
CH_FSM7 = ["F#2", "A2", "C#3", "E3"]
CH_DMAJ7 = ["D3", "F#3", "A3", "C#4"]
CH_E7 = ["E2", "G#2", "B2", "D3"]

BATTLE_CHORDS = [CH_DM, CH_DM, CH_BB, CH_BB, CH_F, CH_C, CH_GM, CH_A]
BATTLE_ROOTS = ["D2", "D2", "Bb1", "Bb1", "F2", "C3", "G2", "A2"]

BATTLE = {
    "bpm": 170,
    "loop": True,
    "swing": 0.04, "pump": 0.3, "echo": 0.2, "grit": 0.2,
    "form": ["INTRO", "BUILD", "A", "B", "KEY", "A"],
    "phrases": {
        "INTRO": {
            "bars": 8,
            "chords": [CH_DM] * 8,
            "drums": ["x...x...x...x...", "....o.......o...", "----------------"],
            "drum_vol": 0.8,
            "crash_bars": [0],
            "bass": [bass_whole("D2")] * 8,
            "bass_vol": 0.4,
            "pad": True, "pad_kind": "strings", "pad_vol": 0.12,
        },
        "BUILD": {
            "bars": 8,
            "chords": [CH_DM] * 8,
            "drums": ["x...x...x...x...", "....o.......o...", "----------------"],
            "drum_vol": 0.95,
            "crash_bars": [0],
            "riser_bars": [7],
            "roll_bars": [7],
            "bass": [bass8(r) for r in BATTLE_ROOTS],
            "arp": True, "arp_every": 1, "arp_vol": 0.22,
        },
        "A": {
            "bars": 8,
            "chords": BATTLE_CHORDS,
            "melody": [
                "D5 . . . . . . . F5 . . . . . . .",
                "A4 . . . . . . . G4 . . . F4 . .",
                "F5 . . . . . . . D5 . . . . . . .",
                "A4 . . G4 . . F4 . . D4 . . . . .",
                "A4 . . . . . . . C5 . . . . . . .",
                "G4 . . E4 . . . G4 . . A4 . . . .",
                "D5 . . . . . . . F5 . . . . . . .",
                "A4 . . . C#5 . . . E5 . . A5 . . .",
            ],
            "melody_vol": 0.42,
            "bass": [bass8(r) for r in BATTLE_ROOTS],
            "drums": ["x...x...x...x...", "....o.......o...", "-.-.-.-.-.-.-.-."],
            "drum_vol": 0.9,
            "crash_bars": [0],
            "roll_bars": [7],
            "arp": True, "arp_every": 2, "arp_vol": 0.16,
            "stab_kind": "brass",
            "stabs": [(b, 14, 2, BATTLE_CHORDS[b % 8], 12) for b in range(8)],
            "pad": True, "pad_kind": "strings", "pad_vol": 0.1,
        },
        "B": {
            "bars": 8,
            "chords": BATTLE_CHORDS,
            "melody": [
                "D5 . . . F5 . . . A5 . . . G5 . .",
                "F5 . . E5 . D5 . . . C5 . D5 . . .",
                "D5 . . . F5 . . . G5 . A5 . . . .",
                "A5 . G5 . F5 . . D5 . . . . . . .",
                "C6 . . . A5 . . . G5 . F5 . . . .",
                "E5 . . G5 . A5 . . G5 . E5 . . .",
                "F5 . . . D5 . . . Bb4 . D5 . F5 .",
                "E5 . . C#5 . . . A5 . . . . . . .",
            ],
            "melody_vol": 0.5,
            "bass": [bass8(r) for r in BATTLE_ROOTS],
            "drums": ["x...x...x...x...", "....o.......o...", "----------------"],
            "drum_vol": 1.0,
            "crash_bars": [0],
            "roll_bars": [7],
            "arp": True, "arp_every": 1, "arp_updown": True, "arp_vol": 0.2,
            "stab_kind": "brass",
            "stabs": [(b, 6, 2, BATTLE_CHORDS[b % 8], 12) for b in range(8)] + [(b, 14, 2, BATTLE_CHORDS[b % 8], 12) for b in range(8)],
            "pad": True, "pad_kind": "strings", "pad_vol": 0.1,
        },
        "KEY": {
            "bars": 8,
            "chords": [CH_FSM7, CH_AMAJ7, CH_DMAJ7, CH_E7, CH_FSM7, CH_AMAJ7, CH_DMAJ7, CH_E7],
            "melody": [
                "F#5 . . A5 . . . C#6 . . A5 . . .",
                "B5 . . . . . . . E6 . . D6 . . .",
                "C#6 . . A5 . . F#5 . . A5 . . C#6 .",
                "B5 . . G#5 . . E5 . . . . . . . .",
                "F#5 . . . . . . . A5 . . . . . .",
                "G#5 . . A5 . . B5 . . C#6 . . .",
                "D6 . . C#6 . . B5 . . A5 . . . .",
                "G#5 . . . . . . . . . . . . . . .",
            ],
            "melody_vol": 0.46,
            "bass": [bass8(r) for r in ["F#2", "A1", "D2", "E2", "F#2", "A1", "D2", "E2"]],
            "drums": ["x...x...x...x...", "....o.......o...", "-.-.-.-.-.-.-.-."],
            "drum_vol": 1.0,
            "crash_bars": [0],
            "riser_bars": [7],
            "arp": True, "arp_every": 2, "arp_vol": 0.18,
            "stab_kind": "brass",
            "stabs": [(b, 14, 2, [CH_FSM7, CH_AMAJ7, CH_DMAJ7, CH_E7][b % 4], 12) for b in range(8)],
            "pad": True, "pad_kind": "strings", "pad_vol": 0.12,
        },
    },
}

TITLE = {
    "bpm": 132,
    "loop": True,
    "swing": 0.07, "pump": 0.12, "echo": 0.3, "grit": 0.15,
    "form": ["P"],
    "phrases": {
        "P": {
            "bars": 16,
            "chords": [CH_CMAJ7, CH_AM7, CH_FMAJ7, CH_G6] * 4,
            "melody": [
                "E5 . . G5 . . C6 . . G5 . E5 . . .",
                "A4 . . C5 . . E5 . . G5 . A5 . . .",
                "A5 . . C6 . . A5 . . F5 . . G5 . .",
                "G5 . . B5 . . D6 . . B5 . G5 . . .",
                "C6 . . . B5 . G5 . . E5 . . D5 . .",
                "E5 . . G5 . . A5 . . G5 . E5 . . .",
                "F5 . . A5 . . C6 . . A5 . F5 . . .",
                "D5 . . G5 . . B5 . . A5 . G5 . E5 .",
                "E5 . G5 . C6 . . . B5 . . G5 . . .",
                "A5 . . . G5 . E5 . . C5 . . . . . .",
                "C6 . . A5 . . F5 . . A5 . G5 . . .",
                "B5 . . G5 . . D5 . . G5 . . . . .",
                "E5 . . . G5 . . C6 . . E6 . . . . .",
                "C6 . . A5 . . G5 . . E5 . C5 . . .",
                "A5 . . C6 . . A5 . . F5 . . . . .",
                "G5 . . D5 . . B4 . D5 . G5 . . . .",
            ],
            "melody_kind": "bell",
            "melody_vol": 0.4,
            "bass": [bass_half(r) for r in ["C2", "A1", "F1", "G1"] * 4],
            "bass_vol": 0.4,
            "drums": ["x.......x.......", "-.-.-.-.-.-.-.-."],
            "drum_vol": 0.5,
            "arp": True, "arp_every": 2, "arp_oct": 24, "arp_vol": 0.12,
            "pad": True, "pad_kind": "strings", "pad_vol": 0.1,
        },
    },
}

STORY = {
    "bpm": 72,
    "loop": True,
    "pump": 0.08, "echo": 0.35, "grit": 0.1,
    "form": ["S"],
    "phrases": {
        "S": {
            "bars": 16,
            "chords": [CH_AMAJ7, CH_FSM7, CH_DMAJ7, CH_E7] * 4,
            "melody": [
                "E5 . . . . . . . A5 . . . . . . .",
                "C#6 . . . . . . . A5 . . . . . . .",
                "F#5 . . . . . . . D6 . . . . . . .",
                "B5 . . . . . . . G#5 . . . . . . .",
                "A5 . . . E5 . . . . . . . . . . .",
                "E5 . . . C#5 . . . . . . . . . . .",
                "D6 . . . . . . . F#5 . . . . . . .",
                "G#5 . . . E5 . . . B4 . . . . . . .",
                "A5 . . . . . . . . . . . E5 . . .",
                "G#5 . . . . . . . . . . . . . . .",
                "F#5 . . . D5 . . . . . . . . . . .",
                "E5 . . . B4 . . . . . . . . . . .",
                "E5 . . . A5 . . . C#6 . . . . . .",
                "A5 . . . E5 . . . C#5 . . . . . .",
                "D6 . . . A5 . . . F#5 . . . . . .",
                "B5 . . . G#5 . . . E5 . . . . . .",
            ],
            "melody_kind": "bell",
            "melody_vol": 0.38,
            "bass": [bass_whole(r) for r in ["A2", "F#2", "D3", "E2"] * 4],
            "bass_vol": 0.4,
            "drums": ["x..............."],
            "drum_vol": 0.5,
            "arp": True, "arp_every": 4, "arp_oct": 24, "arp_vol": 0.1,
            "pad": True, "pad_kind": "strings", "pad_vol": 0.12,
        },
    },
}

VICTORY = {
    "bpm": 132,
    "loop": False,
    "pump": 0.25, "echo": 0.22, "grit": 0.2,
    "form": ["V"],
    "phrases": {
        "V": {
            "bars": 4,
            "chords": [CH_C, CH_G, CH_F, CH_C],
            "melody": [
                "C5 . . . E5 . . G5 . . C6 . . . .",
                "B5 . . . D6 . . . B5 . . G5 . . .",
                "A5 . . . C6 . . . A5 . . F5 . . .",
                "C6 C6 C6 C6 C6 C6 C6 C6 . . . . . . . .",
            ],
            "melody_vol": 0.5,
            "bass": [bass_whole(r) for r in ["C2", "G1", "F2", "C2"]],
            "drums": ["x...x...x...x...", "....o.......o...", "-.-.-.-.-.-.-.-."],
            "drum_vol": 1.0,
            "crash_bars": [0, 3],
            "stabs": [
                (0, 0, 4, ["C3", "E3", "G3"], 12),
                (1, 0, 4, ["G2", "B2", "D3"], 12),
                (2, 0, 4, ["F2", "A2", "C3"], 12),
                (3, 0, 16, ["C3", "E3", "G3", "C4"], 12),
            ],
            "arp": True, "arp_every": 2, "arp_vol": 0.18,
            "pad": True, "pad_kind": "strings", "pad_vol": 0.12,
        },
    },
}

DEFEAT = {
    "bpm": 100,
    "loop": False,
    "pump": 0.15, "echo": 0.3, "grit": 0.15,
    "form": ["D"],
    "phrases": {
        "D": {
            "bars": 3,
            "chords": [CH_DM, CH_BB, CH_A],
            "melody": [
                "D5 . . . . . . . C5 . . . Bb4 . . .",
                "A4 . . . . . . . G4 . . . F4 . . .",
                "D4 D4 D4 D4 D4 D4 D4 D4 . . . . . . . .",
            ],
            "melody_vol": 0.4,
            "bass": [bass_whole(r) for r in ["D2", "Bb1", "A1"]],
            "bass_vol": 0.45,
            "drums": ["x..............."],
            "drum_vol": 0.9,
            "pad": True, "pad_kind": "strings", "pad_vol": 0.12,
        },
    },
}

LASTSTAND = {
    "bpm": 96,
    "loop": True,
    "pump": 0.28, "echo": 0.3, "grit": 0.15,
    "form": ["T1", "T2"],
    "phrases": {
        "T1": {
            "bars": 8,
            "chords": [CH_AM, CH_AM, CH_F, CH_G, CH_AM, CH_AM, CH_DM, CH_E],
            "melody": [
                "A5 . . . . . . . . . . . . . . .",
                "Bb5 . . . . . . . . . . . . . . .",
                "C6 . . . . . . . A5 . . . . . . .",
                "B5 . . . . . . . G5 . . . . . . .",
                "A5 . . . G5 . . . E5 . . . . . .",
                "F5 . . . . . . . Bb4 . . . . . .",
                "D5 . . . F5 . . . A5 . . . . . .",
                "E5 . . . . . . . G#5 . . . . . .",
            ],
            "melody_vol": 0.35,
            "bass": [bass_half(r) for r in ["A2", "A2", "F2", "G1", "A2", "A2", "D2", "E2"]],
            "bass_vol": 0.45,
            "drums": ["x..x............"],
            "drum_vol": 0.9,
            "crash_bars": [0],
            "roll_bars": [6, 7],
            "riser_bars": [7],
            "pad": True, "pad_kind": "strings", "pad_vol": 0.12,
            "drone": "Bb1", "drone_vol": 0.07,
        },
        "T2": {
            "bars": 8,
            "chords": [CH_AM, CH_AM, CH_F, CH_G, CH_AM, CH_AM, CH_DM, CH_E],
            "melody": [
                "A5 . . . . . . . . . . . . . . .",
                ". . . . . . . . . . . . . . . .",
                "A5 . . . . . . . C6 . . . . . . .",
                "G5 . . . . . . . D5 . . . . . . .",
                "E5 . . . . . . . . . . . . . . .",
                "Bb5 . . . A5 . . . . . . . . . . .",
                "F5 . . . D5 . . . . . . . . . . .",
                "E5 . . . G#5 . . A5 . . . . . . .",
            ],
            "melody_vol": 0.35,
            "bass": [bass_half(r) for r in ["A2", "A2", "F2", "G1", "A2", "A2", "D2", "E2"]],
            "bass_vol": 0.45,
            "drums": ["x..x............"],
            "drum_vol": 0.9,
            "roll_bars": [6, 7],
            "riser_bars": [7],
            "pad": True, "pad_kind": "strings", "pad_vol": 0.12,
            "drone": "Bb1", "drone_vol": 0.07,
            "arp": True, "arp_every": 4, "arp_vol": 0.08,
        },
    },
}

CH_FM = ["F2", "Ab2", "C3"]
CH_DB = ["Db2", "F2", "Ab2"]
CH_CM = ["C2", "Eb2", "G2"]
CH_BBM = ["Bb2", "Db3", "F3"]
CH_EM = ["E2", "G2", "B2"]
CH_D = ["D3", "F#3", "A3"]
CH_B = ["B2", "D#3", "F#3"]

DNB_CHORDS = [CH_AM, CH_AM, CH_F, CH_F, CH_C, CH_C, CH_G, CH_E]
NEURO_CHORDS = [CH_FM, CH_FM, CH_DB, CH_CM, CH_FM, CH_FM, CH_BBM, CH_E]
BREAK_CHORDS = [CH_EM, CH_C, CH_G, CH_D, CH_EM, CH_C, CH_B, CH_E]

DNB = {
    "bpm": 174,
    "loop": True,
    "sr": 44100,
    "pump": 0.4, "echo": 0.3,
    "form": ["D"],
    "phrases": {
        "D": {
            "bars": 8,
            "chords": DNB_CHORDS,
            "melody": [
                "A5 . . . . . . . . . . . . . . .",
                ". . . . . . . . E5 . . . . . . .",
                "F5 . . . . . . . . . . . . . . .",
                ". . . . . . . . C5 . . . . . . .",
                "E5 . . . . . . . G5 . . . . . .",
                ". . . . . . . . . . . . . . . .",
                "B4 . . . . . . . D5 . . . . . .",
                "E5 . . . . . . . . . . . . . . .",
            ],
            "melody_kind": "bell", "melody_vol": 0.32,
            "bass": [bass_whole(r) for r in ["A1", "A1", "F1", "F1", "C2", "C2", "G1", "E1"]],
            "bass_kind": "reese", "bass_vol": 0.55,
            "drums": ["x.........x.....", "....o..g....o.g.", "=--=--=--=--=--="],
            "drum_vol": 1.0,
            "stabs": [(b, st, 2, DNB_CHORDS[b], 12) for b in range(8) for st in (2, 10)],
            "stab_kind": "stab",
            "crash_bars": [0],
            "riser_bars": [7],
            "pad": True, "pad_vol": 0.1,
        },
    },
}

NEURO = {
    "bpm": 172,
    "loop": True,
    "sr": 44100,
    "pump": 0.45, "echo": 0.28, "grit": 0.3,
    "form": ["N"],
    "phrases": {
        "N": {
            "bars": 8,
            "chords": NEURO_CHORDS,
            "melody": [
                "F5 . . . . . . . Gb5 . . . . . .",
                ". . . . . . . . . . . . . . . .",
                "Ab5 . . . . . . . F5 . . . . . .",
                ". . . . . . . . Eb5 . . . . . .",
                "F5 . . . . . . . . . . . . . . .",
                "Gb5 . . . . . . . . . . . . . . .",
                "G5 . . . A5 . . . . . . . . . .",
                "B5 . . . . . . . . . . . . . . .",
            ],
            "melody_kind": "bell", "melody_vol": 0.3,
            "bass": [bass8(r) for r in ["F1", "F1", "Db1", "Db1", "C1", "C1", "Bb1", "E1"]],
            "bass_kind": "reese", "bass_vol": 0.6,
            "drums": ["x.....x...x...x.", "....o.......o..g", "----------------"],
            "drum_vol": 1.1,
            "stabs": [(3, 0, 4, NEURO_CHORDS[3], 12), (5, 0, 4, NEURO_CHORDS[5], 12), (6, 0, 4, NEURO_CHORDS[6], 12)],
            "stab_kind": "hoover",
            "crash_bars": [0],
            "roll_bars": [7],
            "riser_bars": [7],
            "pad": True, "pad_vol": 0.09,
        },
    },
}

BREAKCORE = {
    "bpm": 190,
    "loop": True,
    "sr": 44100,
    "pump": 0.5, "echo": 0.2, "grit": 0.5,
    "form": ["B"],
    "phrases": {
        "B": {
            "bars": 8,
            "chords": BREAK_CHORDS,
            "melody": [
                "E5 . E5 . G5 . . . . . . . . . .",
                "G5 . A5 . B5 . C6 . D6 . . . .",
                "E6 . . . D6 . C6 . B5 . A5 . .",
                ". . . . . . . . . . . . . . . .",
                "G5 . . G5 . . A5 . . G5 . . . .",
                "B5 . C6 . D6 . E6 . . . . . . .",
                "E6 E6 E6 E6 . . . . . . . . . .",
                "E6 . . . . . . . . . . . . . . .",
            ],
            "melody_kind": "pluck", "melody_vol": 0.3,
            "bass": [bass8(r) for r in ["E1", "C2", "G1", "D2", "E1", "C2", "B1", "E1"]],
            "bass_kind": "reese", "bass_vol": 0.6,
            "drums": ["x..x....x...x.x.", "....o.....o...o.", "================"],
            "drum_vol": 1.1,
            "stabs": [(1, 0, 4, ["E3", "B3", "E4"], 12), (3, 0, 4, ["D3", "A3", "D4"], 12), (5, 0, 4, ["C3", "G3", "C4"], 12), (6, 0, 4, ["B2", "F#3", "B3"], 12)],
            "stab_kind": "hoover",
            "crash_bars": [0, 4],
            "roll_bars": [7],
            "riser_bars": [7],
            "pad": True, "pad_vol": 0.06,
        },
    },
}

TRACKS = [
    ("title", TITLE),
    ("battle", BATTLE),
    ("story", STORY),
    ("victory", VICTORY),
    ("defeat", DEFEAT),
    ("laststand", LASTSTAND),
    ("dnb", DNB),
    ("neurofunk", NEURO),
    ("breakcore", BREAKCORE),
]

SAMPLES = [
    ("kick", "kick", 0, 0.35, 0.9),
    ("sub", "sub", 0, 0.5, 0.8),
    ("snare", "snare", 0, 0.25, 0.8),
    ("break", "amen", 0, 0.9, 0.7),
    ("hat", "hat", 0, 0.05, 0.3),
    ("ohat", "hat", 0, 0.25, 0.35),
    ("crash", "crash", 0, 1.2, 0.4),
    ("reese", "reese", "A1", 1.5, 0.6),
    ("hoover", "hoover", "E3", 1.2, 0.5),
    ("stab", "stab", "A3", 0.4, 0.45),
    ("riser", "riser", 0, 1.5, 0.4),
]


def vlq(n):
    out = [n & 0x7F]
    n >>= 7
    while n > 0:
        out.append((n & 0x7F) | 0x80)
        n >>= 7
    return bytes(reversed(out))


def write_midi(path, song):
    events, bars = build(song)
    ppq = 480
    items = []
    tempo = int(round(60000000.0 / song["bpm"]))
    items.append((0, 0, b"\xff\x51\x03" + tempo.to_bytes(3, "big")))
    items.append((0, 1, b"\xff\x03\x08tetorisu"))
    ch_map = {"lead": 0, "bell": 1, "pad": 2, "strings": 2, "arp": 3, "bass": 4, "reese": 4, "stab": 5, "hoover": 5, "pluck": 5}
    prog = {0: 81, 1: 89, 2: 49, 3: 81, 4: 38, 5: 81}
    for ch, p in prog.items():
        items.append((0, 2, bytes([0xC0 | ch, p])))
    drums = {"kick": 36, "snare": 38, "hat": 42, "crash": 49, "riser": 55}
    for (st, note, ln, kind, vol) in events:
        t0 = st * (ppq // 4)
        t1 = max((st + ln) * (ppq // 4), t0 + 1)
        vel = max(1, min(127, int(110 * min(1.0, vol))))
        if kind in drums:
            items.append((t0, 3, bytes([0x99, drums[kind], vel])))
            items.append((t1, 4, bytes([0x89, drums[kind], 0])))
        else:
            ch = ch_map.get(kind, 6)
            m = note_to_midi(note) if isinstance(note, str) else 60
            items.append((t0, 3, bytes([0x90 | ch, m, vel])))
            items.append((t1, 4, bytes([0x80 | ch, m, 0])))
    items.sort(key=lambda x: (x[0], x[1]))
    data = bytearray()
    last = 0
    for (tick, order, b) in items:
        data += vlq(tick - last)
        data += b
        last = tick
    data += vlq(0) + b"\xff\x2f\x00"
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(b"MThd" + (6).to_bytes(4, "big") + (0).to_bytes(2, "big") + (1).to_bytes(2, "big") + ppq.to_bytes(2, "big"))
        f.write(b"MTrk" + len(data).to_bytes(4, "big") + bytes(data))


def main():
    d = "data/music"
    for name, song in TRACKS:
        sr = song.get("sr", SR)
        events, bars = build(song)
        samples, total = render(events, bars, song["bpm"], song.get("loop", True),
                                sr=sr, swing=song.get("swing", 0.0), pump=song.get("pump", 0.0),
                                echo=song.get("echo", 0.0), grit=song.get("grit", 0.0))
        path = os.path.join(d, name + ".wav")
        write_wav(path, samples, sr)
        peak = max(abs(v) for v in samples)
        print("%-12s %6.2fs  %5.2f MB  peak %.3f  %d Hz  %s" % (
            name + ".wav", total / sr, len(samples) * 2 / 1e6, peak, sr,
            "loop" if song.get("loop") else "stinger"))
    sd = os.path.join(d, "samples")
    for name, kind, note, dur, vol in SAMPLES:
        samples = voice(kind, freq(note), dur, vol)
        peak = max(abs(v) for v in samples)
        if peak > 0.94:
            samples = [v * 0.94 / peak for v in samples]
        write_wav(os.path.join(sd, name + ".wav"), samples, 44100)
        print("sample %-8s %5.2fs  peak %.3f" % (name + ".wav", dur, max(abs(v) for v in samples)))
    for name, song in TRACKS:
        if name != "battle":
            events, bars = build(song)
            samples, total = render(events, bars, song["bpm"], song.get("loop", True),
                                    sr=48000, swing=song.get("swing", 0.0), pump=song.get("pump", 0.0),
                                    echo=song.get("echo", 0.0), grit=song.get("grit", 0.0))
            write_wav_master(os.path.join(".audit", "hires", name + ".wav"), samples, 48000)
            print("master %-12s %5.2fs  48 kHz 24-bit stereo -> .audit/hires" % (name + ".wav", total / 48000))
    for name, song in TRACKS:
        write_midi(os.path.join(".audit", "midi", name + ".mid"), song)
    print("wrote", len(os.listdir(d)), "wav files to", d, "+", len(TRACKS), "midi files to .audit/midi")


if __name__ == "__main__":
    main()
