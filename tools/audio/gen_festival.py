"""Render the festival sound set into data/sounds/ from CC0 VCSL recordings.

Writes every wav except place.wav (the hard drop), which tools/gen_sounds.py
owns. Source recordings are fetched once, from a pinned commit, into
tools/audio/vcsl_cache/ (gitignored). Output is deterministic.

    pip install numpy soundfile
    python3 tools/audio/gen_festival.py
"""
import os
import sys
import urllib.parse
import urllib.request
from concurrent.futures import ThreadPoolExecutor

import numpy as np
import soundfile as sf

SR = 44100
PEAK_CEILING = 0.72
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CACHE = os.path.join(ROOT, "tools", "audio", "vcsl_cache")
OUT = os.path.join(ROOT, "data", "sounds")
VCSL = "https://raw.githubusercontent.com/sgossner/VCSL/c1ea7bcc3c7309650ab0da9d15c9cd1fbc4a4c7e/"

STRUCK = "Idiophones/Struck Idiophones/"
DRUMS = "Membranophones/Struck Membranophones/"
ZITHER = "Chordophones/Zithers/Dan Tranh/"
SAMPLES = {
    "tick": STRUCK + "Woodblock/wood_click_pp_rr1.wav",
    "wood": STRUCK + "Woodblock/wood_click_f_rr1.wav",
    "crack": STRUCK + "Woodblock/wood_click_ff.wav",
    "claves": STRUCK + "Claves/Legacy/claves_mp.wav",
    "log": STRUCK + "Slit Drum/LogDrumLo_MedM_v3_rr1_Sum.wav",
    "clap": STRUCK + "Slapstick/slapstick_rr1.wav",
    "gong": STRUCK + "Gong 1/gong_f.wav",
    "bell_low": STRUCK + "Hand Bells, Nepalese/HB_1.wav",
    "bell": STRUCK + "Hand Bells, Nepalese/HB_2.wav",
    "chimes_up": STRUCK + "Mark Trees/Legacy/windchimes_fastAsc1.wav",
    "chimes_down": STRUCK + "Mark Trees/Legacy/windchimes_desc1.wav",
    "guiro": STRUCK + "Guiro/Legacy/guiro_short.wav",
    "cymbal": STRUCK + "Suspended Cymbal 1/susCymb1_hit_f1.wav",
    "hand_drum": DRUMS + "Frame Drum/HDrumL_Hit_v3_rr1_Sum.wav",
    "hand_drum_muted": DRUMS + "Frame Drum/HDrumL_HitMuted_v3_rr1_Sum.wav",
    "taiko": DRUMS + "Bass Drum 1/BDrumNew_hit_v5_rr1_Sum.wav",
    "taiko_big": DRUMS + "Bass Drum 1/BDrumNew_hit_v7_rr1_Sum.wav",
    "gliss_up": ZITHER + "Gliss/Gliss_Up_Med_ff_1.wav",
    "gliss_down": ZITHER + "Gliss/Gliss_Dwn_Med_ff_1.wav",
}
# Zither notes with their measured fundamental in Hz. VCSL's labels are an
# octave low and a few strings are off pitch, so note() tunes from these.
ZITHER_HZ = {
    "F#2": 187.7, "G#2": 212.0, "B2": 252.0, "C#3": 290.1, "D#3": 315.0,
    "F#3": 370.6, "G#3": 416.0, "B3": 495.5, "C#4": 551.2, "D#4": 621.1,
    "F#4": 735.0, "G#4": 832.1, "B4": 980.0,
}
for _n in ZITHER_HZ:
    SAMPLES["z_" + _n] = ZITHER + f"Normal/{_n}_f_1.wav"

# The zither's own pentatonic scale, as semitones above F#3.
PENTATONIC = [0, 2, 5, 7, 9]
F_SHARP_3 = 184.997
C_SHARP_4 = 277.183

_loaded = {}


def fetch(name):
    path = os.path.join(CACHE, name + ".wav")
    if not os.path.exists(path):
        part = path + ".part"
        urllib.request.urlretrieve(VCSL + urllib.parse.quote(SAMPLES[name]), part)
        os.replace(part, path)
    return path


def load(name):
    if name not in _loaded:
        data, rate = sf.read(fetch(name), always_2d=True)
        assert rate == SR, name
        mono = data.mean(axis=1)
        level = np.abs(mono)
        start = max(int((level > level.max() * 0.12).argmax()) - 44, 0)
        mono = mono[start:].copy()
        mono[:22] *= np.linspace(0, 1, 22)
        _loaded[name] = mono
    return _loaded[name]


def hit(name, gain=1.0, cut=0.5, semi=0.0, ratio=None):
    """One recording, trimmed to its onset, pitched, cut short and faded."""
    ratio = ratio or 2 ** (semi / 12)
    src = load(name)
    n = min(int(cut * SR), int((len(src) - 1) / ratio))
    out = np.interp(np.arange(n) * ratio, np.arange(len(src)), src)
    fade = n // 2
    out[-fade:] *= np.linspace(1, 0, fade) ** 2
    return out / np.abs(out).max() * gain


def note(step, gain=1.0, cut=0.6, base=None):
    """Zither note `step` degrees up the pentatonic scale from F#3 (or from
    `base` Hz with the same 0-2-5-7-9 shape)."""
    hz = (base or F_SHARP_3) * 2 ** ((PENTATONIC[step % 5] + 12 * (step // 5)) / 12)
    name = min(ZITHER_HZ, key=lambda k: abs(np.log2(ZITHER_HZ[k] / hz)))
    return hit("z_" + name, gain, cut, ratio=hz / ZITHER_HZ[name])


def run(steps, gap, gain=0.6, cut=0.6, at=0.0):
    return [(at + i * gap, note(s, gain, cut)) for i, s in enumerate(steps)]


def mix(*layers):
    out = np.zeros(max(int(t * SR) + len(x) for t, x in layers))
    for t, x in layers:
        i = int(t * SR)
        out[i:i + len(x)] += x
    return out


def loudness(x, rate):
    """RMS of the loudest 50 ms, in dB."""
    w = int(0.05 * rate)
    power = np.convolve(x ** 2, np.ones(w) / w)
    return 10 * np.log10(power.max() + 1e-12)


def biquad(x, b, a):
    """Direct-form I biquad (a[0] == 1); a plain loop, the sounds are short."""
    b0, b1, b2, a1, a2 = (float(v) for v in (b[0], b[1], b[2], a[1], a[2]))
    y = []
    x1 = x2 = y1 = y2 = 0.0
    for v in x.tolist():
        o = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, v, y1, o
        y.append(o)
    return np.array(y)


def momentary(x, rate=SR):
    """LUFS-like momentary loudness (BS.1770 K-weighting, loudest 400 ms
    window, silence after a short sound), as tools/audio/loudness.py measures."""
    x = np.concatenate([x, np.zeros(int(0.4 * rate))])
    f0, g, q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    k = np.tan(np.pi * f0 / rate)
    vh = 10 ** (g / 20)
    vb = vh ** 0.4996667741545416
    a0 = 1 + k / q + k * k
    x = biquad(x, [(vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0],
               [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0])
    f0, q = 38.13547087602444, 0.5003270373238773
    k = np.tan(np.pi * f0 / rate)
    a0 = 1 + k / q + k * k
    x = biquad(x, [1, -2, 1], [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0])
    n = int(0.4 * rate)
    c = np.concatenate([[0.0], np.cumsum(x ** 2)])
    power = (c[n:] - c[:-n]) / n
    return -0.691 + 10 * np.log10(power.max() + 1e-12)


def sub_drop(start_hz, end_hz, length, gain):
    """A sine falling from start_hz to end_hz, with a fast attack and an
    exponential decay: the low "drop" under a big hit."""
    n = int(length * SR)
    t = np.arange(n) / SR
    hz = end_hz + (start_hz - end_hz) * np.exp(-t / (length * 0.35))
    phase = 2 * np.pi * np.cumsum(hz) / SR
    env = (1 - np.exp(-t / 0.004)) * np.exp(-t / (length * 0.4))
    return np.sin(phase) * env * gain


def crushed(name, gain, cut, semi=0.0, bits=5, hold=4):
    """A recording through a bit crusher (fewer levels, sample-and-hold): the
    gritty "impact" transient on the T-spins."""
    x = hit(name, 1.0, cut, semi)
    x = np.repeat(x[::hold], hold)[:len(x)]
    steps = 2 ** (bits - 1)
    x = np.round(x * steps) / steps
    return x / (np.abs(x).max() + 1e-12) * gain


def saturate(x, drive=1.6):
    """Gentle tanh saturation: more body at the same peak, same character."""
    x = x / (np.abs(x).max() + 1e-12)
    return np.tanh(drive * x) / np.tanh(drive)


def whistle(f0, f1, length, gain):
    """A firework whistle: a sine gliding up from f0 to f1 Hz, faded at both ends."""
    n = int(length * SR)
    t = np.arange(n) / SR
    hz = f0 * (f1 / f0) ** (t / length)
    env = np.minimum(1, t / 0.02) * np.minimum(1, (length - t) / 0.08)
    return np.sin(2 * np.pi * np.cumsum(hz) / SR) * env * gain


def crackle(count, span, semi_lo, semi_hi, gain, seed, spacing=None):
    """`count` woodblock cracks spread over `span` seconds (or at random
    `spacing` = (lo, hi) gaps), pitched up semi_lo..semi_hi, getting quieter."""
    rng = np.random.default_rng(seed)
    layers, t = [], 0.0
    for i in range(count):
        decay = 1 - 0.7 * i / max(count - 1, 1)
        layers.append((t, hit("crack", gain * decay, 0.06, rng.uniform(semi_lo, semi_hi))))
        t += rng.uniform(*spacing) if spacing else span / max(count - 1, 1)
    return mix(*layers)


def tspin_power(core, strength):
    """W-331: a full T-spin's own sound (its claves, drum and rising bells,
    unchanged but for a little saturation) over power layers that grow with
    the lines: a taiko thump, a sub drop and a bit-crushed crack on the hit.
    strength 1 = T-spin single, 2 = double, 3 = triple."""
    thump = [None, hit("taiko", 0.45, 0.45, -3), hit("taiko_big", 0.6, 0.7, -3), hit("taiko_big", 0.75, 0.9, -5)][strength]
    drop = sub_drop(95 + 10 * strength, 42, 0.22 + 0.1 * strength, [0, 0.30, 0.42, 0.52][strength])
    crack = crushed("crack", [0, 0.22, 0.30, 0.38][strength], 0.05, -2 - strength)
    return mix((0, saturate(core) * 0.62), (0, thump), (0, drop), (0, crack))


def game_sounds():
    """name -> (loudness in dB relative to the hard drop, samples)"""
    s = {
        "move": (-17, hit("tick", cut=0.08, semi=4)),
        "rotate": (-14, hit("claves", cut=0.10)),
        "hover": (-19, hit("tick", cut=0.05, semi=9)),
        "click": (-9, mix((0, hit("wood", cut=0.12)), (0, hit("claves", 0.4, 0.10)))),
        "hold": (-8, mix((0, hit("wood", 0.8, 0.12, 3)), (0.07, hit("wood", 0.8, 0.14, -2)))),
        # W-331: the clear ladder is levelled by momentary loudness (LUFS-like,
        # "L" below), weakest attack quietest: single < double < triple < spin
        # minis and the T-spin single < tetorisu = T-spin double < T-spin
        # triple < perfect clear. tools/audio/loudness.py prints the table.
        "line": ("L", -19.0, mix((0, hit("clap", 0.35, 0.25)), (0.01, hit("gliss_up", 0.7, 0.5, 5)))),
        "line_double": ("L", -18.0, mix((0, hit("clap", 0.35, 0.25)), (0, hit("hand_drum_muted", 0.35, 0.2)),
                                        (0.01, hit("gliss_up", 0.7, 0.5, 5)))),
        "line_triple": ("L", -17.0, mix((0, hit("clap", 0.35, 0.25)), (0, hit("hand_drum", 0.4, 0.3)),
                                        (0.01, hit("gliss_up", 0.7, 0.55, 5)), (0.06, hit("claves", 0.3, 0.1, 7)))),
        "spin": (-7, mix((0, hit("guiro", 0.5, 0.2)), (0.04, hit("claves", 0.5, 0.15, 4)))),
        # A spin clear that is not a full T-spin (T minis, S/Z/L/J/I spins):
        # the zither falls, one bell answers.
        "tspin": ("L", -16.5, mix((0, hit("clap", 0.4, 0.2)), (0, hit("gliss_down", 0.7, 0.45, 5)),
                          (0.18, hit("bell", 0.5, 0.7, 5)))),
        # Full T-spins: a claves snap and hand-bell strikes, one bell per line,
        # each a fourth above the last; the drum under them grows with the clear.
        # (W-331: the same mixes as before, now over tspin_power's layers.)
        "tspin_single": ("L", -15.5, tspin_power(mix((0, hit("claves", 0.6, 0.12, 5)), (0, hit("hand_drum", 0.6, 0.3)),
                                                     (0.05, hit("bell", 0.6, 0.8, 5))), 1)),
        "tspin_double": ("L", -14.0, tspin_power(mix((0, hit("claves", 0.6, 0.12, 5)), (0, hit("taiko", 0.7, 0.6)),
                                                     (0.05, hit("bell", 0.55, 0.5, 5)), (0.15, hit("bell", 0.6, 0.9, 10))), 2)),
        "tspin_triple": ("L", -12.8, tspin_power(mix((0, hit("claves", 0.6, 0.12, 5)), (0, hit("taiko_big", 0.85, 1.1)),
                                                     (0.02, hit("cymbal", 0.25, 1.0)), (0.05, hit("bell", 0.5, 0.4, 5)),
                                                     (0.13, hit("bell", 0.55, 0.5, 10)), (0.21, hit("bell", 0.6, 1.1, 15))), 3)),
        # Tetorisu: the big drum, then four zither notes climbing, one per
        # line. Its gong moved to "bigattack" (W-330), which plays on it.
        "tetorisu": ("L", -14.5, mix((0, hit("taiko_big", 0.9, 1.1)), (0, hit("clap", 0.4, 0.3)),
                                     (0.08, hit("gliss_up", 0.4, 0.6, 5)),
                                     *run([5, 7, 9, 10], 0.07, 0.55, 0.7, 0.10))),
        # W-330 "big attack": the gong (VCSL Gong 1, struck forte, up 2
        # semitones: the one the tetorisu always had) over a woodblock crack,
        # on top of any clear that sends 4+ lines before cancelling.
        "bigattack": ("L", -19.5, mix((0, hit("crack", 0.25, 0.06, 3)), (0.06, hit("gong", 0.8, 1.6, 2)))),
        "perfectclear": ("L", -12.4, mix((0, hit("chimes_up", 0.35, 1.8)), *run([5, 6, 7, 8, 9, 10], 0.08, 0.5, 0.9),
                                (0.5, hit("bell_low", 0.5, 1.5)), (0.5, hit("taiko_big", 0.7, 1.1)))),
        "garbage": (0, mix((0, hit("log", 0.6, 0.3, -3)), (0.12, hit("log", 0.7, 0.3, -3)),
                           (0.24, hit("taiko", 0.8, 0.6)))),
        "garbage_siren": (-5, mix(*[(i * 0.11, hit("log", 0.5 + i * 0.12, 0.2, i)) for i in range(4)])),
        "cancel": (-3, mix((0, hit("clap", 0.4, 0.2)), *run([7, 9, 10], 0.06, 0.6, 0.5))),
        "alarm": (-6, mix((0, hit("bell", 0.6, 0.35, -3)), (0.13, hit("bell", 0.6, 0.4, -3)))),
        "count": (-5, mix((0, hit("wood", 0.7, 0.2, -4)), (0, hit("hand_drum_muted", 0.5, 0.25)))),
        "go": (0, mix((0, hit("taiko", 0.8, 0.7)), (0, hit("clap", 0.4, 0.2)), (0.02, hit("bell", 0.5, 0.9)))),
        "finesse": (-10, mix((0, hit("log", 0.5, 0.12, 8)), (0.08, hit("log", 0.5, 0.14, 4)))),
        # W-303 Zen: a soft whoosh in (wind chimes falling over a low zither
        # slide). The release is zen_release_sounds() below.
        "zenstart": (-8, mix((0, hit("chimes_down", 0.35, 1.4, -3)), (0, hit("gliss_down", 0.45, 0.7, -7)),
                             (0.18, hit("bell_low", 0.3, 1.4, -5)))),
        "undo": (-4, mix((0, hit("gliss_down", 0.7, 0.6, 3)), (0.02, hit("chimes_down", 0.25, 0.7)))),
        "thunder": (2, mix((0, hit("taiko_big", 1, 1.4, -4)), (0.14, hit("taiko", 0.6, 0.8, -2)),
                           (0.02, hit("gong", 0.4, 1.5, -5)))),
        "whiff": (-11, mix((0, hit("guiro", 0.5, 0.2, -5)), (0.05, hit("hand_drum_muted", 0.3, 0.15)))),
        # W-260 hold-to-restart: three quiet rising woodblock ticks, then a
        # wood + claves clack when it fires.
        "holdtick1": (-16, hit("tick", cut=0.06, semi=0)),
        "holdtick2": (-15, hit("tick", cut=0.06, semi=3)),
        "holdtick3": (-14, hit("tick", cut=0.06, semi=5)),
        "holdconfirm": (-9, mix((0, hit("wood", 0.8, 0.12, 5)), (0.05, hit("claves", 0.6, 0.14, 7)))),
    }
    # W-330 the B2B lantern (design-refs/SURGE_HUD.md section 7), levels
    # relative to the hard drop (line.wav used to sit at -3).
    s.update({
        "surge_tier1": (-11, mix((0, hit("bell", 0.6, 0.5, 7)), (0.03, hit("chimes_up", 0.3, 0.6)))),
        "surge_tier2": (-10, mix((0, hit("bell", 0.6, 0.4, 7)), (0.07, hit("bell", 0.6, 0.5, 14)),
                                 (0.05, hit("chimes_up", 0.3, 0.6)))),
        "surge_tier3": (-9, mix((0, hit("hand_drum", 0.5, 0.3)), (0, hit("bell", 0.55, 0.4, 7)),
                                (0.07, hit("bell", 0.55, 0.4, 14)), (0.14, hit("bell", 0.6, 0.6, 19)))),
        "surge_tier4": (-8, mix((0, hit("taiko_big", 0.8, 0.9)),
                                (0.25, crackle(9, 0, 7, 12, 0.5, 4, spacing=(0.015, 0.04))))),
        "surge_launch": (-9, mix((0, hit("taiko", 0.7, 0.25)), (0.01, whistle(900, 2400, 0.3, 0.09)))),
        "surge_burst": (-13, crackle(5, 0.2, 9, 9, 0.55, 5)),
        "surge_fizzle": (-19, hit("hand_drum_muted", 0.6, 0.12, -5)),
    })
    # the lantern's tick: a woodblock click a semitone up per B2B step
    for i in range(13):
        s[f"surge_tick{i}"] = (-17, hit("tick", 0.9, 0.08, i))
    # W-303: one zither note per banked zen line, 0-2-5-7-9 semitones up from
    # C#4 (C#, D#, F#, G#, A#: all in the zither's F# pentatonic) to F#5,
    # 17 semitones up. src/shared/audio.c (zenNoteSemitone) picks the step
    # and lowers the volume as the pitch rises.
    for i in range(8):
        s[f"zenbank{i}"] = (-5, mix((0, note(i, 0.8, 0.9, C_SHARP_4)), (0, hit("tick", 0.15, 0.05, i))))
    # W-366 slow drop (Shift + down, 12 cells/s): one "bead" per row, a dry
    # low woodblock tok over a muted zither pluck, ten pitches down the F#
    # pentatonic. src/shared/audio.c (slowDropStep) picks one from the piece's
    # row, so the notes descend as it falls. -22 dB: it fires 12 times a second;
    # the 0.05 s cut keeps 83 ms steps from running together.
    for i in range(10):
        s[f"slowdrop{i}"] = (-22, mix((0, hit("tick", 0.7, 0.035, -7)), (0, note(i, 0.45, 0.05))))
    # the slow drop reaching the floor: a soft muted frame-drum pat (it does
    # not lock, so nothing like the hard drop)
    s["slowland"] = (-16, mix((0, hit("hand_drum_muted", 0.8, 0.12, -3)), (0.004, hit("tick", 0.3, 0.04, -9))))
    # W-401: a hard drop refused for lack of stamina. Two dry, muted
    # woodblock knocks a whole tone apart going down ("nuh-uh"), short and
    # quiet so mashing the key stays tolerable (audio.c also spaces them).
    s["nostamina"] = (-20, mix((0, hit("tick", 0.6, 0.05, -10)), (0, hit("hand_drum_muted", 0.25, 0.06, -6)),
                               (0.075, hit("tick", 0.6, 0.06, -12)), (0.075, hit("hand_drum_muted", 0.25, 0.07, -8))))
    for i in range(16):
        s[f"combo{i}"] = (-3 + i * 0.15, mix((0, note(i, 0.7, 0.75)), (0, hit("crack", 0.25, 0.08, i / 3))))
    return s


def spell_sounds():
    """Short flourishes that sit on top of the clear sound. Jiawei (c1) is low
    with a hand drum, Lisa (c2) is an octave up with a bell."""
    s = {}
    for cid, base, accent in ((1, 0, hit("hand_drum", 0.45, 0.35)), (2, 5, hit("bell", 0.25, 0.45, 7))):
        p = f"spell_c{cid}_"
        b = base
        s[p + "single.wav"] = (-9, mix((0, accent), *run([b + 2], 0.07)))
        s[p + "double.wav"] = (-8, mix((0, accent), *run([b + 2, b + 4], 0.07)))
        s[p + "triple.wav"] = (-7, mix((0, accent), *run([b + 2, b + 4, b + 5], 0.07)))
        s[p + "tetorisu.wav"] = (-4, mix((0, accent), *run([b, b + 2, b + 4, b + 5, b + 7], 0.055, 0.6, 0.8)))
        s[p + "tspin.wav"] = (-6, mix((0, accent), *run([b + 5, b + 3, b + 6], 0.06)))
        s[p + "perfect_clear.wav"] = (-4, mix((0, accent), *run([b, b + 2, b + 4, b + 5, b + 7, b + 9], 0.07, 0.6, 1.0)))
        s[p + "full_cancel.wav"] = (-6, mix((0, accent), (0, hit("clap", 0.3, 0.1, 5)), *run([b + 5], 0.07)))
        s[p + "ult.wav"] = (1, mix((0, accent), (0, hit("taiko_big", 0.8, 1.0)), (0.05, hit("gong", 0.4, 1.4, base)),
                                   *run([b, b + 2, b + 4, b + 5, b + 7], 0.06, 0.5, 0.9, 0.05)))
    return {k[:-4]: v for k, v in s.items()}


# ---------------------------------------------------------------------------
# W-316 Zen release: glass shatter, firework boom, crackling sparkle tail.
# Four sizes, zenrelease1..4.wav, picked in src/shared/audio.c
# (zenReleaseSize) by the lines released: 1-4, 5-7, 8-15 and 16+. Plus
# zenstamp.wav, the ink seal's dull thump, which src/view/zenFx.c plays when
# each Ink seal lands. Times follow zenFx.c: the burst is at 0 and the end
# seal lands at END_SEAL_AT + SEAL_SLAM = 0.27 s, where the firework booms.
# ---------------------------------------------------------------------------
ZEN_SEAL_HIT = 0.27
# The release files peak at 0.8 at most (main), leaving 2 dB for the stamp
# thump and anything else on top.
PEAK_CAP = {f"zenrelease{i}": 0.8 for i in range(1, 5)}


def _filt(x, lo=0.0, hi=0.0):
    """Gentle zero-phase high-pass at `lo` Hz and low-pass at `hi` Hz."""
    n = len(x)
    f = np.fft.rfftfreq(2 * n, 1 / SR)
    m = np.ones_like(f)
    if lo:
        m /= np.sqrt(1 + (lo / np.maximum(f, 1e-3)) ** 4)
    if hi:
        m /= np.sqrt(1 + (f / hi) ** 4)
    return np.fft.irfft(np.fft.rfft(x, 2 * n) * m)[:n]


def _decay(x, tau):
    return x * np.exp(-np.arange(len(x)) / (tau * SR))


def _shatter(rng, size):
    """The glass: a cracked transient, then shards of hand bell pitched up
    one to two and a half octaves (glass is out of tune, so they are too),
    falling chimes and a bright cymbal hiss, all above 700 Hz."""
    shards = (7, 11, 16, 24)[size]
    crack = mix((0, hit("crack", 0.9, 0.05, 9)), (0, hit("clap", 0.7, 0.10, 7)),
                (0.004, hit("claves", 0.5, 0.06, 14)))
    layers = [(0, 0.45 * np.tanh(1.6 * crack)),   # driven a little, like a pane cracking
              (0, _decay(hit("cymbal", 0.55 + 0.1 * size, 1.0, 12), 0.12 + 0.06 * size)),
              (0.012, hit("chimes_down", 0.3 + 0.08 * size, 0.6 + 0.25 * size, 12))]
    for _ in range(shards):
        at = rng.exponential(0.018 + 0.008 * size)
        name = "bell" if rng.random() < 0.7 else "bell_low"
        layers.append((min(at, 0.12), hit(name, rng.uniform(0.2, 0.5), rng.uniform(0.12, 0.3 + 0.08 * size),
                                          rng.uniform(12, 30))))
    if size >= 2:   # a second crack a beat later, the pane giving way
        layers += [(0.035, hit("crack", 0.6, 0.05, 5)), (0.04, hit("chimes_up", 0.3, 0.9, 7))]
    return _filt(mix(*layers), lo=700)


def _crackle(rng, length, count, gain):
    """Firework crackle: tiny bits of woodblock, claves and bell, pitched up,
    scattered over `length` seconds and dying away."""
    layers = []
    for _ in range(count):
        u = rng.random() ** 1.6   # thicker at the start
        name = rng.choice(["tick", "crack", "claves", "bell"])
        cut = 0.05 if name == "bell" else rng.uniform(0.006, 0.02)
        layers.append((u * length, hit(name, gain * rng.uniform(0.25, 1) * (1 - 0.8 * u), cut,
                                     rng.uniform(10, 26))))
    return _filt(mix(*layers), lo=1500)


def _boom(size):
    """The firework: a reversed cymbal rushing in, the big drum and the low
    end of the gong at the seal's landing, and for the biggest a far echo."""
    rush = _filt(hit("cymbal", 0.25 + 0.05 * size, ZEN_SEAL_HIT - 0.02, 3)[::-1], lo=1200)
    gong = _decay(_filt(hit("gong", 0.8, 1.2 + 0.2 * size, -10), hi=320), 0.35 + 0.1 * size)
    low = mix((0, hit("taiko_big", 1.0, 1.3, -4)), (0.005, gong), (0, hit("hand_drum", 0.35, 0.25, -5)))
    layers = [(0.02, rush), (ZEN_SEAL_HIT, low * min(0.7 + 0.1 * size, 0.9))]
    if size >= 3:
        layers.append((ZEN_SEAL_HIT + 0.22, _filt(hit("taiko_big", 0.35, 1.0, -7), hi=500)))
    return mix(*layers)


def _limit(x, crest):
    """Hold the peaks to `crest` dB over the loudest 50 ms (loudness()), so
    the release reaches its level under PEAK_CAP: a look-ahead limiter with a
    1.5 ms attack and a 40 ms release. A few passes, since each one lowers
    the loudness a little; at most 3 dB of gain comes off per pass."""
    a = int(0.0015 * SR)
    rel = np.exp(-1 / (0.04 * SR))
    win = np.lib.stride_tricks.sliding_window_view
    for _ in range(3):
        ceiling = 10 ** ((loudness(x, SR) + crest) / 20)
        g = np.clip(ceiling / np.maximum(np.abs(x), 1e-9), 0.71, 1)
        g = win(np.pad(g, a, constant_values=1), 2 * a + 1).min(axis=1)
        g = win(np.pad(g, a // 2, constant_values=1), a + 1).mean(axis=1)
        level = 1.0
        for i, w in enumerate(g):
            level = w if w < level else w + (level - w) * rel
            g[i] = level
        x = x * g
    return x


def zen_release_sounds(reference):
    s = {}
    for size in range(4):
        rng = np.random.default_rng(316 + size)
        tail = (0.3, 0.45, 0.65, 0.9)[size]
        layers = [(0, _shatter(rng, size)),
                  (0.008, hit("taiko_big" if size else "taiko", 0.55 + 0.1 * size, 0.7 + 0.15 * size)),
                  (0.06, _crackle(rng, tail, (30, 50, 90, 150)[size], 0.22 + 0.04 * size))]
        if size >= 1:
            layers.append((0, _boom(size)))
            layers.append((ZEN_SEAL_HIT + 0.04, _crackle(rng, tail, (20, 40, 80, 140)[size], 0.2 + 0.05 * size)))
        db = (0.5, 1, 2, 2.5)[size]   # louder with the size
        crest = 20 * np.log10(PEAK_CAP[f"zenrelease{size + 1}"]) - reference - db
        s[f"zenrelease{size + 1}"] = (db, _limit(mix(*layers), crest))
    # the seal's dull thump: a muted hand drum and the slit drum, kept between
    # 90 and 900 Hz, under the glass and over the boom's lowest end
    thump = mix((0, hit("hand_drum_muted", 0.9, 0.18, -4)), (0.003, hit("log", 0.4, 0.14, -7)),
                (0, hit("tick", 0.12, 0.02, -8)))
    s["zenstamp"] = (-5, _filt(thump, lo=90, hi=900))
    return s


# ---------------------------------------------------------------------------
# W-317 Forget the Theory: the three pieces crash onto Jiawei's board 0.09 s
# apart (THEORY_FX_STAGGER in include/shared/definitions.h). Each is a
# woodblock crack on the slit drum and the hand drum, a little lower and
# heavier each time; the last adds the big drum. They overlap, so each
# peaks at 0.55 at most (all three together: 0.7).
# ---------------------------------------------------------------------------
PEAK_CAP.update({f"theorycrash{i}": 0.55 for i in range(1, 4)})


def theory_crash_sounds():
    s = {}
    for n in range(3):
        layers = [(0, hit("crack", 0.6, 0.06, 2 - 2 * n)), (0, hit("log", 0.8, 0.28, -3 - 2 * n)),
                  (0.004, hit("hand_drum", 0.6 + 0.1 * n, 0.3, -2 - n))]
        if n == 2:
            layers += [(0, hit("taiko", 0.75, 0.55)), (0.006, hit("clap", 0.4, 0.15))]
        s[f"theorycrash{n + 1}"] = ((-5, -4.5, -2.5)[n], mix(*layers))
    return s


# ---------------------------------------------------------------------------
# W-360/361: the incense fuse and the festival finale.
# fuse_tick: the fuse's last 2 s, one tick per half second (the game plays
#   the last one 3 semitones up). A pp woodblock click up a fourth with a
#   faint high bell, 21 dB under the hard drop: it warns without competing
#   with the clears, and it repeats.
# taiko_roll: each finale step ("the lanterns burn down"). Nine taiko
#   strokes that speed up and swell over 0.55 s, the odd ones a semitone
#   lower like a second hand, closed by the big drum and a hand drum, at
#   -10 dB (the B2B tier cues' level: an event, not a clear).
# ---------------------------------------------------------------------------
def finale_sounds():
    roll, t, n = [], 0.0, 9
    for i in range(n):
        roll.append((t, hit("taiko", 0.25 + 0.45 * i / (n - 1), 0.22, -1.0 if i % 2 else 0.0)))
        t += 0.085 - 0.006 * i
    roll += [(t + 0.02, hit("taiko_big", 0.85, 0.8)), (t + 0.02, hit("hand_drum", 0.3, 0.25, -3))]
    return {
        "fuse_tick": (-21, mix((0, hit("tick", 0.9, 0.05, 5)), (0.002, hit("bell", 0.08, 0.12, 24)))),
        "taiko_roll": (-10, mix(*roll)),
    }


# ---------------------------------------------------------------------------
# W-391 the round end, "The last firework" (design-refs/ROUND_END_SPEC.md §10).
# roundend_burst is built on _boom, whose hit lands ZEN_SEAL_HIT into the
# file: the game starts it that much before the burst (ROUND_END_BURST_SFX_LEAD).
# ---------------------------------------------------------------------------
def roundend_sounds():
    s = {}
    # the KO moment: a big drum, a sub drop, a woodblock crack on top
    s["roundend_don"] = (1.5, mix((0, hit("taiko_big", 1.0, 0.9, -3)),
                                   (0, sub_drop(90, 45, 0.5, 0.6)),
                                   (0, hit("crack", 0.35, 0.06, 2))))
    # the shell going up: a firework whistle with a soft hiss under it
    hiss = _filt(np.random.default_rng(5).standard_normal(int(0.44 * SR)) * 0.08, lo=3000, hi=9000)
    s["roundend_launch"] = (-3, mix((0, whistle(700, 2600, 0.44, 0.5)), (0, hiss * np.linspace(0.3, 1, len(hiss)))))
    # the burst: the zen firework boom (size 2), paper flutter and a crackle tail
    n = int(0.9 * SR)
    tt = np.arange(n) / SR
    flutter = _filt(np.random.default_rng(9).standard_normal(n), lo=2500, hi=6500) \
        * (0.6 + 0.4 * np.sin(2 * np.pi * 25 * tt)) * np.exp(-tt / 0.35) * 0.18
    s["roundend_burst"] = (2, mix((0, _boom(2)), (ZEN_SEAL_HIT + 0.03, flutter),
                                  (ZEN_SEAL_HIT + 0.05, crackle(30, 0.8, 8, 20, 0.25, 21))))
    # the winner's sweep: a fast zither gliss up, light
    s["roundend_sweep"] = (-6, _filt(hit("gliss_up", 0.8, 0.5, 2), lo=300))
    # the KO pose falling in: four zither notes down the pentatonic, soft
    s["roundend_ko"] = (-5, mix(*run([7, 5, 3, 0], 0.07, 0.5, 0.35)))
    # the hanko: drier and heavier than zenstamp
    s["roundend_stamp"] = (-2, _filt(mix((0, hit("hand_drum_muted", 1.0, 0.2, -6)),
                                         (0.002, hit("log", 0.5, 0.15, -9)),
                                         (0, hit("clap", 0.25, 0.05, -4))), lo=70, hi=1400))
    # the banner: don-don and a bell arpeggio up, chimes, a soft cymbal
    bells = [(0.12 + i * 0.08, hit("bell", 0.5, 0.9, sem)) for i, sem in enumerate((0, 5, 7, 12))]
    s["roundend_win"] = (1, mix((0, hit("taiko", 0.9, 0.5, -2)), (0.12, hit("taiko", 0.7, 0.5, 0)),
                                *bells, (0.35, hit("chimes_up", 0.35, 1.0)),
                                (0.12, _filt(hit("cymbal", 0.2, 1.0, 0), lo=2000))))
    # bubble pop: a tiny high claves tick
    s["roundend_pop"] = (-12, hit("claves", 0.6, 0.05, 7))
    return s


def main():
    os.makedirs(CACHE, exist_ok=True)
    with ThreadPoolExecutor(8) as pool:
        list(pool.map(fetch, SAMPLES))
    drop, rate = sf.read(os.path.join(OUT, "place.wav"))
    reference = loudness(drop, rate)
    sounds = {**game_sounds(), **spell_sounds(), **zen_release_sounds(reference), **theory_crash_sounds(),
              **finale_sounds(), **roundend_sounds()}
    for name, spec in sorted(sounds.items()):
        if spec[0] == "L":
            # a momentary-loudness target in LUFS; the peak ceiling keeps
            # headroom for the layers that play on top (the accent, the combo note)
            _, db, x = spec
            # too peaky to reach the target under the ceiling: glue it with a
            # soft clip, gently first (it only rounds the loudest transients)
            for drive in (1.0, 1.5, 2.0, 2.5, 3.0):
                if drive > 1.0:
                    x = saturate(spec[2], drive)
                if 10 ** ((db - momentary(x)) / 20) * np.abs(x).max() <= PEAK_CEILING:
                    break
            x = x * min(10 ** ((db - momentary(x)) / 20), PEAK_CEILING / np.abs(x).max())
            short = db - momentary(x)
            unit = "LUFS"
        else:
            db, x = spec
            gain = 10 ** ((reference + db - loudness(x, SR)) / 20)
            x = x * min(gain, PEAK_CAP.get(name, 0.95) / np.abs(x).max())
            short = reference + db - loudness(x, SR)
            unit = "dB"
        pcm = np.round(x * 32767).astype(np.int16)
        sf.write(os.path.join(OUT, name + ".wav"), pcm, SR, subtype="PCM_16")
        if "-v" in sys.argv:
            print(f"{name:26s} {len(x) / SR:5.2f}s peak {np.abs(x).max():.2f} target {db:+.1f} {unit}, short by {short:.1f}")
    print(f"wrote {len(sounds)} wavs to data/sounds/")


if __name__ == "__main__":
    main()
