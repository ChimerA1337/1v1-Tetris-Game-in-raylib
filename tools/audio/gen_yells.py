"""Regenerate the spell SFX wavs from data/spells.txt. Pure procedural SFX, no voice content."""
import array
import os
import sys
import wave

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_sounds


def wav_stats(path):
    with wave.open(path, "rb") as w:
        n = w.getnframes()
        rate = w.getframerate()
        ch = w.getnchannels()
        width = w.getsampwidth()
        raw = w.readframes(n)
    a = array.array("h")
    a.frombytes(raw)
    peak = max((abs(s) for s in a), default=0) / 32768.0
    return n / rate, rate, ch, width, peak, os.path.getsize(path)


def main():
    os.chdir(ROOT)
    outdir = os.path.join(ROOT, "data", "sounds")
    gen_sounds.gen_spells(outdir)
    count = 0
    seen = set()
    for sp in gen_sounds.load_spells("data/spells.txt"):
        sfx = sp.get("sfx", "")
        if not sfx or sfx in seen:
            continue
        seen.add(sfx)
        path = os.path.join(outdir, sfx)
        if not os.path.exists(path):
            continue
        dur, rate, ch, width, peak, size = wav_stats(path)
        count += 1
        print("wrote %-28s c%s %-14s %-18s dur=%.2fs rate=%d ch=%d width=%d peak=%.3f %d bytes" % (
            sfx, sp.get("characterId", "?"), sp.get("event", "?"), sp.get("spellName", "?"),
            dur, rate, ch, width, peak, size))
    print("done: %d spell wavs -> %s" % (count, outdir))


if __name__ == "__main__":
    main()
