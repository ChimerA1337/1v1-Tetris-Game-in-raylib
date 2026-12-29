#!/usr/bin/env python3
"""Builds a character's in-game art set from the artist's export folder.

    python3 tools/art/prep_character_art.py <export-dir> <name> [--id N]

<export-dir> is a design-refs export such as
design-refs/sprites/lisa-export/ (sheets/ and cutin/ inside). Writes
data/art/characters/<name>/: the two expression sheets and the cut-in poses
shrunk to a little above the largest size the game draws them at, the effect
sprites as they are, and art.txt, the manifest the game reads
(src/view/charArt.c). Nothing is drawn above 560 px, and the web build ships
every byte of data/, so the @2x exports are never used.

Frame order in both sheets: neutral attack hurt danger ko win, row-major,
3 columns (the artist's lisa-sheets.json layout).
"""
import json
import os
import shutil
import sys

from PIL import Image

ORDER = ["neutral", "attack", "hurt", "danger", "ko", "win"]
COLS = 3
# Largest draw: the duel card shows the full body about 420 px tall (a 474 px
# frame), the match portrait at most 240, the cut-in pose about 1.46x a band
# of at most 210.
FULL_FRAME = (384, 576)
BUST_FRAME = (320, 320)
CUTIN_SIZE = 512
EFFECTS = {"projectile": "fx-tpiece.png", "trail": "fx-thread.png",
           "impact": "fx-impact.png", "sparkle": "fx-sparkle.png"}


def resize_sheet(src, src_frame, dst_frame, out):
    im = Image.open(src).convert("RGBA")
    cols, rows = im.width // src_frame[0], im.height // src_frame[1]
    if cols * src_frame[0] != im.width or rows * src_frame[1] != im.height:
        sys.exit(f"{src}: {im.size} is not a whole grid of {src_frame}")
    sheet = Image.new("RGBA", (cols * dst_frame[0], rows * dst_frame[1]), (0, 0, 0, 0))
    for r in range(rows):
        for c in range(cols):
            box = (c * src_frame[0], r * src_frame[1], (c + 1) * src_frame[0], (r + 1) * src_frame[1])
            frame = im.crop(box).resize(dst_frame, Image.LANCZOS)
            sheet.paste(frame, (c * dst_frame[0], r * dst_frame[1]))
    sheet.save(out, optimize=True)
    return cols, rows


def main():
    args = sys.argv[1:]
    if len(args) < 2:
        sys.exit(__doc__)
    export, name = args[0], args[1]
    char_id = int(args[args.index("--id") + 1]) if "--id" in args else 0
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
    out_dir = os.path.normpath(os.path.join(root, "data", "art", "characters", name))
    os.makedirs(out_dir, exist_ok=True)
    meta = json.load(open(os.path.join(export, "sheets", f"{name}-sheets.json")))
    if meta.get("order") != ORDER:
        sys.exit(f"unexpected frame order {meta.get('order')}")
    full_meta = meta["sheets"][f"{name}-full-sheet@1x.png"]
    bust_meta = meta["sheets"][f"{name}-bust-sheet@1x.png"]
    for key, m in (("full", full_meta), ("bust", bust_meta)):
        fw, fh = m["frame_size"]
        for i, face in enumerate(ORDER):
            want = [(i % COLS) * fw, (i // COLS) * fh, fw, fh]
            if m["frames"][face] != want:
                sys.exit(f"{key} frame {face}: {m['frames'][face]} is not the {COLS}-column grid {want}")
    resize_sheet(os.path.join(export, "sheets", f"{name}-full-sheet@1x.png"), tuple(full_meta["frame_size"]),
                 FULL_FRAME, os.path.join(out_dir, "full.png"))
    resize_sheet(os.path.join(export, "sheets", f"{name}-bust-sheet@1x.png"), tuple(bust_meta["frame_size"]),
                 BUST_FRAME, os.path.join(out_dir, "bust.png"))
    k = FULL_FRAME[1] / full_meta["frame_size"][1]
    lines = [
        f"# {name}: in-game art, built by tools/art/prep_character_art.py from",
        f"# design-refs/sprites/{name}-export/. Frames are row-major in the order",
        "# neutral attack hurt danger ko win.",
        f"character={char_id}",
        "full=full.png",
        f"full_frame={FULL_FRAME[0]} {FULL_FRAME[1]}",
        f"full_cols={COLS}",
        f"full_top={round(full_meta['top_y'] * k)}",
        f"full_feet={round(full_meta['feet_y'] * k)}",
        "bust=bust.png",
        f"bust_frame={BUST_FRAME[0]} {BUST_FRAME[1]}",
        f"bust_cols={COLS}",
    ]
    cutin = os.path.join(export, "cutin")
    if os.path.isdir(cutin):
        for pose in ("attack", "hurt"):
            src = os.path.join(cutin, f"{name}-cutin-{pose}.png")
            Image.open(src).convert("RGBA").resize((CUTIN_SIZE, CUTIN_SIZE), Image.LANCZOS).save(
                os.path.join(out_dir, f"cutin-{pose}.png"), optimize=True)
            lines.append(f"cutin_{pose}=cutin-{pose}.png")
        # Where the volley leaves the attack pose (the open book) and where the
        # hurt pose's face is (the impact stars), as fractions of the image.
        lines.append("cutin_launch=0.86 0.56")
        lines.append("cutin_face=0.50 0.38")
        # CUTIN_SPEC band fill (top -> bottom); without these keys the game
        # shades the character colour the same way.
        if name == "lisa":
            lines.append("band_top=5C3A96")
            lines.append("band_bottom=281A48")
        for key, fname in EFFECTS.items():
            shutil.copyfile(os.path.join(cutin, fname), os.path.join(out_dir, fname))
            lines.append(f"{key}={fname}")
    with open(os.path.join(out_dir, "art.txt"), "w") as f:
        f.write("\n".join(lines) + "\n")
    print(f"wrote {out_dir}")


if __name__ == "__main__":
    main()
