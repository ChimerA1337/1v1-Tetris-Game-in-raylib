#!/usr/bin/env python3
"""Copies the opener book from design-refs/openers into data/openers (W-182).

Only blocks that VERIFY.md marks PASS are shipped. Provenance lines (source,
fumen, note, followup, mirror, free-text conditions) are dropped to keep the
wasm bundle small; the loader (src/model/openers.c) needs only the block name,
`clears`, the `bag2order` / `leftover` conditions, placements and grid.

usage: python3 tools/openers_ship.py <design-refs/openers dir> [out dir]
"""
import os
import re
import sys

FILES = ["tki", "pco", "sdpc", "dpc", "ms2", "sdpc_spin"]
KEEP_CONDITIONS = ("condition bag2order ", "condition leftover: ", "condition mirror allowed")
DROP_KEYS = ("source ", "fumen ", "note ", "followup ", "mirror ")


def verified(src):
    status = {}
    with open(os.path.join(src, "VERIFY.md"), encoding="utf-8") as f:
        for line in f:
            m = re.match(r"^- (PASS|UNVERIFIED|FAIL) ([a-z_0-9]+)\.txt:(\d+) ", line)
            if m:
                status[(m.group(2), int(m.group(3)))] = m.group(1)
    return status


def ship(src, out):
    status = verified(src)
    os.makedirs(out, exist_ok=True)
    summary = []
    for stem in FILES:
        path = os.path.join(src, stem + ".txt")
        if not os.path.exists(path):
            continue
        kept = skipped = 0
        lines_out = ["# shipped by tools/openers_ship.py from design-refs/openers/%s.txt;" % stem,
                     "# only blocks VERIFY.md marks PASS. Format: design-refs/openers/FORMAT.md"]
        block, name = None, None
        with open(path, encoding="utf-8") as f:
            for lineno, raw in enumerate(f, 1):
                line = raw.rstrip("\n")
                s = line.strip()
                if s.startswith("setup "):
                    block, name = [line], lineno
                    continue
                if block is None:
                    continue
                if s == "end":
                    block.append(line)
                    if status.get((stem, name)) == "PASS":
                        lines_out.extend(block)
                        lines_out.append("")
                        kept += 1
                    else:
                        skipped += 1
                    block = None
                    continue
                if s.startswith(DROP_KEYS):
                    continue
                if s.startswith("condition ") and not s.startswith(KEEP_CONDITIONS):
                    continue
                block.append(line)
        with open(os.path.join(out, stem + ".txt"), "w", encoding="utf-8") as f:
            f.write("\n".join(lines_out) + "\n")
        summary.append("%s: %d shipped, %d skipped (not PASS)" % (stem, kept, skipped))
    return summary


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    for row in ship(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else "data/openers"):
        print(row)
