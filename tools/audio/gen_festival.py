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


def game_sounds():
    """name -> (loudness in dB relative to the hard drop, samples)"""
    s = {
        "move": (-17, hit("tick", cut=0.08, semi=4)),
        "rotate": (-14, hit("claves", cut=0.10)),
        "hover": (-19, hit("tick", cut=0.05, semi=9)),
        "click": (-9, mix((0, hit("wood", cut=0.12)), (0, hit("claves", 0.4, 0.10)))),
        "hold": (-8, mix((0, hit("wood", 0.8, 0.12, 3)), (0.07, hit("wood", 0.8, 0.14, -2)))),
        "line": (-3, mix((0, hit("clap", 0.35, 0.25)), (0.01, hit("gliss_up", 0.7, 0.5, 5)))),
        "spin": (-7, mix((0, hit("guiro", 0.5, 0.2)), (0.04, hit("claves", 0.5, 0.15, 4)))),
        # A spin clear that is not a full T-spin (T minis, S/Z/L/J/I spins):
        # the zither falls, one bell answers.
        "tspin": (-1, mix((0, hit("clap", 0.4, 0.2)), (0, hit("gliss_down", 0.7, 0.45, 5)),
                          (0.18, hit("bell", 0.5, 0.7, 5)))),
        # Full T-spins: a claves snap and hand-bell strikes, one bell per line,
        # each a fourth above the last; the drum under them grows with the clear.
        "tspin_single": (-1, mix((0, hit("claves", 0.6, 0.12, 5)), (0, hit("hand_drum", 0.6, 0.3)),
                                 (0.05, hit("bell", 0.6, 0.8, 5)))),
        "tspin_double": (1, mix((0, hit("claves", 0.6, 0.12, 5)), (0, hit("taiko", 0.7, 0.6)),
                                (0.05, hit("bell", 0.55, 0.5, 5)), (0.15, hit("bell", 0.6, 0.9, 10)))),
        "tspin_triple": (2.5, mix((0, hit("claves", 0.6, 0.12, 5)), (0, hit("taiko_big", 0.85, 1.1)),
                                (0.02, hit("cymbal", 0.25, 1.0)), (0.05, hit("bell", 0.5, 0.4, 5)),
                                (0.13, hit("bell", 0.55, 0.5, 10)), (0.21, hit("bell", 0.6, 1.1, 15)))),
        # Tetorisu: the big drum and the gong, then four zither notes climbing,
        # one per line.
        "tetorisu": (2, mix((0, hit("taiko_big", 0.9, 1.1)), (0, hit("clap", 0.4, 0.3)),
                            (0.02, hit("gong", 0.5, 1.6, 2)), (0.08, hit("gliss_up", 0.4, 0.6, 5)),
                            *run([5, 7, 9, 10], 0.07, 0.55, 0.7, 0.10))),
        "perfectclear": (2, mix((0, hit("chimes_up", 0.35, 1.8)), *run([5, 6, 7, 8, 9, 10], 0.08, 0.5, 0.9),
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
        # slide), and a big release (taiko, gong and cymbal under a run up).
        "zenstart": (-8, mix((0, hit("chimes_down", 0.35, 1.4, -3)), (0, hit("gliss_down", 0.45, 0.7, -7)),
                             (0.18, hit("bell_low", 0.3, 1.4, -5)))),
        "zenshatter": (2, mix((0, hit("taiko_big", 0.9, 1.2)), (0, hit("clap", 0.45, 0.3)),
                              (0, hit("cymbal", 0.45, 1.3)), (0.03, hit("gong", 0.45, 1.8, 2)),
                              (0.04, hit("chimes_up", 0.3, 1.2)), *run([5, 7, 9, 10, 12], 0.05, 0.45, 0.9, 0.06))),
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
    # W-303: one zither note per banked zen line, 0-2-5-7-9 semitones up from
    # C#4 (C#, D#, F#, G#, A#: all in the zither's F# pentatonic) to F#5,
    # 17 semitones up. src/shared/audio.c (zenNoteSemitone) picks the step
    # and lowers the volume as the pitch rises.
    for i in range(8):
        s[f"zenbank{i}"] = (-5, mix((0, note(i, 0.8, 0.9, C_SHARP_4)), (0, hit("tick", 0.15, 0.05, i))))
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


def main():
    os.makedirs(CACHE, exist_ok=True)
    with ThreadPoolExecutor(8) as pool:
        list(pool.map(fetch, SAMPLES))
    drop, rate = sf.read(os.path.join(OUT, "place.wav"))
    reference = loudness(drop, rate)
    sounds = {**game_sounds(), **spell_sounds()}
    for name, (db, x) in sorted(sounds.items()):
        gain = 10 ** ((reference + db - loudness(x, SR)) / 20)
        x = x * min(gain, 0.95 / np.abs(x).max())
        pcm = np.round(x * 32767).astype(np.int16)
        sf.write(os.path.join(OUT, name + ".wav"), pcm, SR, subtype="PCM_16")
        short = reference + db - loudness(x, SR)
        if "-v" in sys.argv:
            print(f"{name:26s} {len(x) / SR:5.2f}s peak {np.abs(x).max():.2f} target {db:+.1f} dB, short by {short:.1f}")
    print(f"wrote {len(sounds)} wavs to data/sounds/")


if __name__ == "__main__":
    main()
