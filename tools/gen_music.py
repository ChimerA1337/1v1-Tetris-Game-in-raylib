"""Generate tetorisu's music as 16-bit mono WAVs in data/music/.

Pure stdlib (wave + math + array), no samples, no network. Chiptune palette
fitting the neon-bloom look: pulse/triangle/sine voices, additive-saw pads,
noise drums. All note data (melody/chord/bass/drums) is declared below as Python
data. Loop tracks are rendered with wraparound placement so the loop point is
seamless. Run from the repo root:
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
        out[i] = vol * math.exp(-t / 0.085) * math.sin(2.0 * math.pi * phase)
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
        body = 0.5 * math.sin(2.0 * math.pi * 185.0 * t)
        out[i] = vol * (nz * math.exp(-t / 0.045) + body * math.exp(-t / 0.06))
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


def voice(kind, f, dur, vol):
    if kind == "kick":
        return kick(dur, vol)
    if kind == "snare":
        return snare(dur, vol)
    if kind == "hat":
        return noise(dur, vol, 0.018 if dur < 0.12 else 0.09, hp=0.75)
    if kind == "crash":
        return noise(dur, vol, 0.5, hp=0.6)
    if kind == "riser":
        return riser(dur, vol)
    if kind == "bell":
        return bell(f, dur, vol)
    if kind == "pad":
        a = osc("saw", f, dur, vol * 0.5, attack=0.06, release=0.12, harmonics=6)
        b = osc("saw", f, dur, vol * 0.5, attack=0.06, release=0.12, harmonics=6, detune_cents=7.0)
        return [x + y for x, y in zip(a, b)]
    if kind == "lead":
        a = osc("pulse", f, dur, vol, duty=0.25, attack=0.005, release=0.03, vib_hz=5.5, vib_cents=22.0)
        b = osc("pulse", f, dur, vol * 0.4, duty=0.5, attack=0.005, release=0.03, vib_hz=5.5, vib_cents=22.0, detune_cents=6.0)
        return [x + y for x, y in zip(a, b)]
    if kind == "stab":
        return osc("pulse", f, dur, vol, duty=0.5, attack=0.003, release=0.06)
    if kind == "arp":
        return osc("pulse", f, dur, vol, duty=0.125, attack=0.002, release=0.02)
    if kind == "bass":
        a = osc("tri", f, dur, vol, attack=0.004, release=0.03)
        b = osc("pulse", f, dur, vol * 0.22, duty=0.5, attack=0.004, release=0.03)
        return [x + y for x, y in zip(a, b)]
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
        elif ch == "-":
            ev.append((st, 0, 1, "hat", 0.16 * vol_scale))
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
                events += mel_events(ph["bass"][b % len(ph["bass"])], bar, "bass", ph.get("bass_vol", 0.5))
            for pat in ph.get("drums", []):
                events += drum_events(pat, bar, ph.get("drum_vol", 1.0))
            if b in ph.get("crash_bars", []):
                events.append((bar * STEPS, 0, 8, "crash", 0.28))
            if b in ph.get("riser_bars", []):
                events.append((bar * STEPS, 0, STEPS, "riser", 0.3))
            if b in ph.get("roll_bars", []):
                events += drum_events("o" * STEPS, bar, 0.5)
            for (b_off, st, ln, ch, oct) in ph.get("stabs", []):
                if b_off == b:
                    for note in ch:
                        events.append((bar * STEPS + st, up(note, oct), ln, "stab", 0.4))
            if ph.get("arp"):
                events += arp_events(chord, bar, ph.get("arp_oct", 24), ph.get("arp_every", 2), ph.get("arp_vol", 0.2), ph.get("arp_updown", False))
            if ph.get("pad"):
                for note in chord:
                    events.append((bar * STEPS, note, STEPS, "pad", ph.get("pad_vol", 0.15)))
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


def render(events, bars, bpm, loop):
    step_sec = 15.0 / bpm
    total = int(round(bars * STEPS * step_sec * SR))
    buf = array("d", [0.0]) * total
    cache = {}
    for (st, note, ln, kind, vol) in events:
        dur = ln * step_sec
        key = (kind, note, ln, vol)
        samples = cache.get(key)
        if samples is None:
            samples = voice(kind, freq(note), dur, vol)
            cache[key] = samples
        start = int(round(st * step_sec * SR))
        if loop:
            place(buf, start % total, samples)
        elif start < total:
            end = min(total, start + len(samples))
            for i in range(end - start):
                buf[start + i] += samples[i]
    peak = 0.0
    for v in buf:
        a = -v if v < 0.0 else v
        if a > peak:
            peak = a
    scale = 1.0 if peak <= 0.94 else 0.94 / peak
    return [v * scale for v in buf], total


def write_wav(path, samples):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        frames = b"".join(struct.pack("<h", max(-32767, min(32767, int(s * 32767)))) for s in samples)
        w.writeframes(frames)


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
    "bpm": 150,
    "loop": True,
    "form": ["A", "A", "B", "B", "C", "B", "A", "B", "C", "B"],
    "phrases": {
        "A": {
            "bars": 8,
            "chords": BATTLE_CHORDS,
            "melody": [
                "D5 . . . F5 . . . A5 . . . G5 . . .",
                "A4 . . . G4 . . . F4 . . . E4 D4 . .",
                "F5 . . . D5 . . . F5 . . . G5 . A5 .",
                "A5 . . G5 . . F5 . . D5 . . . . . .",
                "A5 . . . C6 . . . A5 . . G5 . F5 .",
                "G5 . . E5 . . . G5 . . A5 . G5 . .",
                "D5 . . . F5 . . . D5 . . Bb4 . . .",
                "A5 . . . C#5 . . . E5 . . A5 . . .",
            ],
            "melody_vol": 0.42,
            "bass": [bass8(r) for r in BATTLE_ROOTS],
            "drums": ["x...x...x...x...", "....o.......o...", "-.-.-.-.-.-.-.-."],
            "drum_vol": 0.9,
            "arp": True, "arp_every": 2, "arp_vol": 0.16,
        },
        "B": {
            "bars": 8,
            "chords": BATTLE_CHORDS,
            "melody": [
                "D5 D5 . D5 F5 . F5 . A5 . A5 . G5 . . .",
                "F5 . E5 D5 E5 . D5 . C5 . D5 . . . .",
                "D5 . D5 . F5 . F5 . G5 . G5 . A5 . .",
                "A5 . G5 . F5 . D5 . F5 . G5 . A5 . .",
                "C6 . C6 . A5 . A5 . G5 . F5 . E5 . .",
                "E5 . G5 . G5 . A5 . G5 . E5 . D5 . .",
                "F5 . F5 . D5 . D5 . Bb4 . D5 . F5 . .",
                "E5 . C#5 . A4 . A4 . C#5 . E5 . A5 . .",
            ],
            "melody_vol": 0.5,
            "bass": [bass8(r) for r in BATTLE_ROOTS],
            "drums": ["x...x...x...x...", "....o.......o...", "----------------"],
            "drum_vol": 1.0,
            "crash_bars": [0],
            "arp": True, "arp_every": 1, "arp_updown": True, "arp_vol": 0.2,
        },
        "C": {
            "bars": 8,
            "chords": BATTLE_CHORDS,
            "melody": [
                "D5 D5 D5 D5 . . . . . . . . . . .",
                "F5 F5 F5 F5 . . . A5 A5 . . . . . .",
                "D5 D5 D5 D5 . . . . F5 F5 F5 F5 . . .",
                "G5 G5 G5 G5 . . . . . . . . . . .",
                "A5 A5 A5 A5 . . . . C6 C6 C6 . . .",
                "G5 G5 G5 G5 . . . . E5 E5 E5 . . .",
                "Bb4 Bb4 Bb4 Bb4 . . . . D5 D5 D5 . . . .",
                "A5 A5 A5 . . C#5 C#5 . . E5 E5 E5 E5 . . .",
            ],
            "melody_vol": 0.45,
            "bass": [bass_whole(r) for r in ["D2", "D2", "Bb1", "Bb1", "F2", "C2", "G1", "A1"]],
            "bass_vol": 0.55,
            "drums": ["x.......x.......", "........o.......", "........-....H.."],
            "drum_vol": 0.9,
            "crash_bars": [0],
            "riser_bars": [7],
            "pad": True, "pad_vol": 0.13,
        },
    },
}

TITLE = {
    "bpm": 112,
    "loop": True,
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
            "pad": True, "pad_vol": 0.1,
        },
    },
}

STORY = {
    "bpm": 72,
    "loop": True,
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
            "pad": True, "pad_vol": 0.12,
        },
    },
}

VICTORY = {
    "bpm": 132,
    "loop": False,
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
            "pad": True, "pad_vol": 0.12,
        },
    },
}

DEFEAT = {
    "bpm": 100,
    "loop": False,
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
            "pad": True, "pad_vol": 0.12,
        },
    },
}

LASTSTAND = {
    "bpm": 96,
    "loop": True,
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
            "pad": True, "pad_vol": 0.12,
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
            "pad": True, "pad_vol": 0.12,
            "drone": "Bb1", "drone_vol": 0.07,
            "arp": True, "arp_every": 4, "arp_vol": 0.08,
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
]


def main():
    d = "data/music"
    for name, song in TRACKS:
        events, bars = build(song)
        samples, total = render(events, bars, song["bpm"], song.get("loop", True))
        path = os.path.join(d, name + ".wav")
        write_wav(path, samples)
        peak = max(abs(v) for v in samples)
        print("%-10s %6.2fs  %5.2f MB  peak %.3f  %s" % (
            name + ".wav", total / SR, len(samples) * 2 / 1e6, peak,
            "loop" if song.get("loop") else "stinger"))
    print("wrote", len(os.listdir(d)), "wav files to", d)


if __name__ == "__main__":
    main()
