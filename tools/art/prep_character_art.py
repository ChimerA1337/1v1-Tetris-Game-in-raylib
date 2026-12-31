#!/usr/bin/env python3
"""Builds a character's in-game art set from the artist's export folder.

    python3 tools/art/prep_character_art.py <export-dir> <name> [--id N] [--launch X Y] [--face X Y]
                                            [--ult-face X Y] [--ult-bust-face X Y] [--ult-eyes X1 Y1 X2 Y2]

<export-dir> is a design-refs export such as
design-refs/sprites/lisa-export/ (sheets/ and cutin/ inside). Writes
data/art/characters/<name>/: the full-body expression sheet and the cut-in poses
shrunk to a little above the largest size the game draws them at, the effect
sprites as they are, and art.txt, the manifest the game reads
(src/view/charArt.c). Nothing is drawn above 560 px, and the web build ships
every byte of data/, so the @2x exports are never used.

W-400, the ultimate cut-in: when the export has an ult/ or zen/ folder with
<name>-<folder>1-bust.png, 2, 3 (1024 squares, played in order, the last one
held), they become cutin-ult1..3.png (`cutin_ult`, `cutin_ult_face`, the face
as image fractions, --ult-face). The last frame's <name>-<folder>N-full.png
(1024x1536, the full-body layout) becomes ult-full.png, the standing pose
while the ultimate lasts (`ult_full`, `ult_full_top`, `ult_full_feet`, read
from its alpha).

W-430, the face the ultimate keeps: <name>-<folder>-masked-bust.png (a 1024
square framed like the cut-in busts) becomes ult-bust.png (`ult_bust`,
`ult_bust_face` from --ult-bust-face, `ult_bust_eyes` from --ult-eyes, where
its eyes glow). <name>-<folder>-masked-full.png (1024x1536, the full-body
layout), when present, is the standing pose instead of the last frame's full.

Frame order in the sheet: neutral attack hurt danger ko win, row-major,
3 columns (the artist's lisa-sheets.json layout). The bust sheet is not
used: a match shows characters only in the cut-in bands.
"""
import json
import os
import shutil
import sys

from PIL import Image

ORDER = ["neutral", "attack", "hurt", "danger", "ko", "win"]
COLS = 3
# Largest draw: the duel card shows the full body about 420 px tall (a 474 px
# frame), the cut-in pose about 1.4x a band of at most 210.
FULL_FRAME = (384, 576)
CUTIN_SIZE = 512
EFFECTS = {"projectile": "fx-tpiece.png", "trail": "fx-thread.png",
           "impact": "fx-impact.png", "sparkle": "fx-sparkle.png"}


# The round end's bubble lines (line_win / line_ko in art.txt).
ROUND_END_LINES = {"lisa": ("Textbook!", "Not in the book\u2026"), "jiawei": ("Breathe.", "\u2026Again.")}
# CUTIN_SPEC band fill (top -> bottom); without these keys the game shades the
# character colour the same way. Jiawei: jade, shaded like Lisa's purple.
BAND_COLORS = {"lisa": ("5C3A96", "281A48"), "jiawei": ("1E6B63", "0C2E2B")}
ULT_FOLDERS = ("ult", "zen")
ULT_FRAMES = 3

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


def ult_art(export, name, out_dir, face, bust_face, eyes):
    """W-400: the ultimate cut-in's busts and standing pose, when the export
    has them; W-430: the face it keeps (the masked bust); the art.txt lines."""
    for folder in ULT_FOLDERS:
        d = os.path.join(export, folder)
        busts = []
        for k in range(1, ULT_FRAMES + 1):
            src = os.path.join(d, f"{name}-{folder}{k}-bust.png")
            if not os.path.isfile(src):
                break
            busts.append(src)
        masked = os.path.join(d, f"{name}-{folder}-masked-bust.png")
        if not busts and not os.path.isfile(masked):
            continue
        lines = []
        names = []
        for k, src in enumerate(busts, 1):
            Image.open(src).convert("RGBA").resize((CUTIN_SIZE, CUTIN_SIZE), Image.LANCZOS).save(
                os.path.join(out_dir, f"cutin-ult{k}.png"), optimize=True)
            names.append(f"cutin-ult{k}.png")
        if names:
            lines += [f"cutin_ult={' '.join(names)}", f"cutin_ult_face={face}"]
        if os.path.isfile(masked):
            Image.open(masked).convert("RGBA").resize((CUTIN_SIZE, CUTIN_SIZE), Image.LANCZOS).save(
                os.path.join(out_dir, "ult-bust.png"), optimize=True)
            lines += ["ult_bust=ult-bust.png", f"ult_bust_face={bust_face}"]
            if eyes:
                lines.append(f"ult_bust_eyes={eyes}")
        full = os.path.join(d, f"{name}-{folder}-masked-full.png")
        if not os.path.isfile(full):
            full = os.path.join(d, f"{name}-{folder}{len(busts)}-full.png")
        if os.path.isfile(full):
            im = Image.open(full).convert("RGBA")
            box = im.getchannel("A").getbbox()
            k = FULL_FRAME[1] / im.height
            im.resize(FULL_FRAME, Image.LANCZOS).save(os.path.join(out_dir, "ult-full.png"), optimize=True)
            lines += ["ult_full=ult-full.png", f"ult_full_top={round(box[1] * k)}", f"ult_full_feet={round(box[3] * k)}"]
        return lines
    return []


def main():
    args = sys.argv[1:]
    if len(args) < 2:
        sys.exit(__doc__)
    export, name = args[0], args[1]
    char_id = int(args[args.index("--id") + 1]) if "--id" in args else 0
    # where the volley leaves the attack bust / the hurt bust's face, as image fractions
    launch = " ".join(args[args.index("--launch") + 1:args.index("--launch") + 3]) if "--launch" in args else "0.86 0.56"
    face_xy = " ".join(args[args.index("--face") + 1:args.index("--face") + 3]) if "--face" in args else "0.50 0.38"
    ult_face = " ".join(args[args.index("--ult-face") + 1:args.index("--ult-face") + 3]) if "--ult-face" in args else "0.50 0.42"
    bust_face = (" ".join(args[args.index("--ult-bust-face") + 1:args.index("--ult-bust-face") + 3])
                 if "--ult-bust-face" in args else "0.50 0.44")
    eyes = " ".join(args[args.index("--ult-eyes") + 1:args.index("--ult-eyes") + 5]) if "--ult-eyes" in args else ""
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
    out_dir = os.path.normpath(os.path.join(root, "data", "art", "characters", name))
    os.makedirs(out_dir, exist_ok=True)
    meta = json.load(open(os.path.join(export, "sheets", f"{name}-sheets.json")))
    if meta.get("order") != ORDER:
        sys.exit(f"unexpected frame order {meta.get('order')}")
    full_meta = meta["sheets"][f"{name}-full-sheet@1x.png"]
    for key, m in (("full", full_meta),):
        fw, fh = m["frame_size"]
        for i, face in enumerate(ORDER):
            want = [(i % COLS) * fw, (i // COLS) * fh, fw, fh]
            if m["frames"][face] != want:
                sys.exit(f"{key} frame {face}: {m['frames'][face]} is not the {COLS}-column grid {want}")
    resize_sheet(os.path.join(export, "sheets", f"{name}-full-sheet@1x.png"), tuple(full_meta["frame_size"]),
                 FULL_FRAME, os.path.join(out_dir, "full.png"))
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
        lines.append(f"cutin_launch={launch}")
        lines.append(f"cutin_face={face_xy}")
        if name in BAND_COLORS:
            top, bottom = BAND_COLORS[name]
            lines.append(f"band_top={top}")
            lines.append(f"band_bottom={bottom}")
        for key, fname in EFFECTS.items():
            shutil.copyfile(os.path.join(cutin, fname), os.path.join(out_dir, fname))
            lines.append(f"{key}={fname}")
    lines += ult_art(export, name, out_dir, ult_face, bust_face, eyes)
    # ROUND_END_SPEC D4: the round end's speech-bubble lines
    if name in ROUND_END_LINES:
        win, ko = ROUND_END_LINES[name]
        lines.append(f"line_win={win}")
        lines.append(f"line_ko={ko}")
    with open(os.path.join(out_dir, "art.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print(f"wrote {out_dir}")


if __name__ == "__main__":
    main()
