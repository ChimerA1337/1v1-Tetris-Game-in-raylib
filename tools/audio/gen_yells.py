"""Generate character spell-yell wavs from data/spells.txt with edge-tts (real TTS), CLI only."""
import argparse
import array
import asyncio
import math
import os
import struct
import sys
import wave

import edge_tts
import miniaudio

SR = 22050
PEAK = 0.9
SWELL_LEVEL = 0.12
TRIM_THRESHOLD = 0.02
TRIM_PAD_S = 0.05

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SPELLS_PATH = os.path.join(ROOT, "data", "spells.txt")
SOUNDS_DIR = os.path.join(ROOT, "data", "sounds")

VOICES = {
    1: ("en-US-GuyNeural", "+20%", "+4Hz"),
    2: ("en-US-JennyNeural", "+20%", "+6Hz"),
}
DEFAULT_VOICE = ("en-US-GuyNeural", "+20%", "+4Hz")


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


async def tts_mp3(text, voice, rate, pitch):
    comm = edge_tts.Communicate(text, voice, rate=rate, pitch=pitch)
    buf = bytearray()
    async for chunk in comm.stream():
        if chunk.get("type") == "audio":
            buf.extend(chunk["data"])
    if not buf:
        raise RuntimeError("edge-tts returned no audio for: " + text)
    return bytes(buf)


def decode_mono_22k(mp3_bytes):
    sound = miniaudio.decode(
        mp3_bytes,
        output_format=miniaudio.SampleFormat.FLOAT32,
        nchannels=1,
        sample_rate=SR,
    )
    return list(sound.samples)


def trim_silence(samples):
    n = len(samples)
    first = 0
    last = n - 1
    while first < n and abs(samples[first]) < TRIM_THRESHOLD:
        first += 1
    while last > first and abs(samples[last]) < TRIM_THRESHOLD:
        last -= 1
    pad = int(TRIM_PAD_S * SR)
    first = max(0, first - pad)
    last = min(n - 1, last + pad)
    if last <= first:
        return samples
    return samples[first:last + 1]


def synth_swell(n_samples):
    out = [0.0] * n_samples
    if n_samples <= 0:
        return out
    dur = n_samples / SR
    f0, f1 = 280.0, 1400.0
    phase = 0.0
    for i in range(n_samples):
        t = i / SR
        frac = t / dur
        freq = f0 + (f1 - f0) * frac
        phase += 2.0 * math.pi * freq / SR
        env = min(1.0, t / 0.04) * (1.0 - frac) ** 1.5
        out[i] = env * math.sin(phase)
    return out


def normalize(samples, peak):
    m = max((abs(s) for s in samples), default=0.0)
    if m <= 0:
        return samples
    g = peak / m
    return [s * g for s in samples]


def write_wav(path, samples):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        frames = b"".join(
            struct.pack("<h", max(-32767, min(32767, int(s * 32767))))
            for s in samples
        )
        w.writeframes(frames)


def wav_stats(path):
    with wave.open(path, "rb") as w:
        n = w.getnframes()
        rate = w.getframerate()
        width = w.getsampwidth()
        ch = w.getnchannels()
        raw = w.readframes(n)
    samples = array.array("h")
    samples.frombytes(raw)
    peak = max((abs(s) for s in samples), default=0) / 32768.0
    return n / rate, rate, ch, width, peak, os.path.getsize(path)


async def main_async(args):
    spells = load_spells(SPELLS_PATH)
    done = {}
    results = []
    for sp in spells:
        cid = int(sp.get("characterId", "0"))
        event = sp.get("event", "single")
        name = sp.get("spellName", event)
        sfx = sp.get("sfx", "")
        if not sfx:
            continue
        if sfx in done:
            print("skip (shared sfx, first row wins): %s <- [%d] %s (%r already from %r)" % (sfx, cid, event, name, done[sfx]))
            continue
        voice, rate, pitch = VOICES.get(cid, DEFAULT_VOICE)
        mp3 = await tts_mp3(name, voice, rate, pitch)
        samples = decode_mono_22k(mp3)
        samples = trim_silence(samples)
        voice_n = normalize(samples, 0.85)
        swell = synth_swell(len(voice_n))
        mixed = [v + SWELL_LEVEL * s for v, s in zip(voice_n, swell)]
        mixed = normalize(mixed, PEAK)
        out_path = os.path.join(SOUNDS_DIR, sfx)
        write_wav(out_path, mixed)
        done[sfx] = name
        dur, rate_hz, ch, width, peak, size = wav_stats(out_path)
        results.append(sfx)
        print("wrote %-28s c%d %-14s %-18s voice=%s rate=%s pitch=%s dur=%.2fs peak=%.3f %d bytes" % (
            sfx, cid, event, name, voice, rate, pitch, dur, peak, size))
    print("done: %d spell wavs -> %s" % (len(results), SOUNDS_DIR))


def main():
    global SPELLS_PATH, SOUNDS_DIR
    ap = argparse.ArgumentParser()
    ap.add_argument("--spells", default=SPELLS_PATH)
    ap.add_argument("--outdir", default=SOUNDS_DIR)
    args = ap.parse_args()
    SPELLS_PATH = os.path.abspath(args.spells)
    SOUNDS_DIR = os.path.abspath(args.outdir)
    asyncio.run(main_async(args))


if __name__ == "__main__":
    main()
