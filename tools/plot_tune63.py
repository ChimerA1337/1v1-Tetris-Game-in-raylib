#!/usr/bin/env python3
"""Plot a tune63 training log as an SVG (Python standard library only).

    python3 tools/plot_tune63.py [tools/out/tune63_log.csv] [-o tools/out/tune63.svg]

Top panel: fitness per generation - the best candidate and the population mean
on that generation's training seeds, the CMA-ES centre on the same seeds, and
the centre / best-so-far candidate on the fixed validation seeds.
Bottom panel: every weight of the centre over time, divided by its starting
magnitude so they share one axis (1.0 = where it started, sign kept).
Open the SVG in any browser.
"""
import csv
import math
import sys

FIT_SERIES = [
    ("best_train", "best candidate (train seeds)", "#d1495b", "4 3"),
    ("mean_train", "population mean (train)", "#edae49", "2 3"),
    ("center_train", "centre (train)", "#00798c", ""),
    ("validation", "centre (validation)", "#2a9d3f", ""),
    ("val_best_train", "best-train candidate (validation)", "#8a5a83", "6 3"),
]
PALETTE = ["#1f77b4", "#ff7f0e", "#2ca02c", "#d62728", "#9467bd", "#8c564b", "#e377c2", "#7f7f7f",
           "#bcbd22", "#17becf", "#393b79", "#637939", "#8c6d31", "#843c39", "#7b4173", "#3182bd",
           "#e6550d", "#31a354", "#756bb1", "#636363"]


def read(path):
    with open(path, newline="") as f:
        rows = list(csv.DictReader(f))
    if not rows:
        sys.exit("no rows in " + path)
    return rows


def num(v):
    try:
        return float(v)
    except (TypeError, ValueError):
        return None


def nice_range(lo, hi):
    if lo == hi:
        lo, hi = lo - 1, hi + 1
    pad = (hi - lo) * 0.06
    return lo - pad, hi + pad


def ticks(lo, hi, n=6):
    step = 10 ** math.floor(math.log10((hi - lo) / n))
    for m in (1, 2, 5, 10):
        if (hi - lo) / (step * m) <= n:
            step *= m
            break
    t = math.ceil(lo / step) * step
    out = []
    while t <= hi + 1e-9:
        out.append(round(t, 10))
        t += step
    return out


class Panel:
    def __init__(self, x, y, w, h, xr, yr, title, ylabel):
        self.x, self.y, self.w, self.h = x, y, w, h
        self.xr, self.yr = xr, yr
        self.title, self.ylabel = title, ylabel

    def px(self, v):
        return self.x + (v - self.xr[0]) / (self.xr[1] - self.xr[0]) * self.w

    def py(self, v):
        return self.y + self.h - (v - self.yr[0]) / (self.yr[1] - self.yr[0]) * self.h

    def frame(self):
        s = [f'<text x="{self.x}" y="{self.y - 12}" class="title">{self.title}</text>']
        for t in ticks(*self.yr):
            yy = self.py(t)
            s.append(f'<line x1="{self.x}" x2="{self.x + self.w}" y1="{yy:.1f}" y2="{yy:.1f}" class="grid"/>')
            s.append(f'<text x="{self.x - 6}" y="{yy + 4:.1f}" class="tick" text-anchor="end">{t:g}</text>')
        for t in ticks(*self.xr, n=10):
            xx = self.px(t)
            s.append(f'<text x="{xx:.1f}" y="{self.y + self.h + 16}" class="tick" text-anchor="middle">{t:g}</text>')
        s.append(f'<rect x="{self.x}" y="{self.y}" width="{self.w}" height="{self.h}" class="frame"/>')
        s.append(f'<text x="{self.x + self.w / 2}" y="{self.y + self.h + 34}" class="tick" '
                 f'text-anchor="middle">generation</text>')
        s.append(f'<text transform="translate({self.x - 44},{self.y + self.h / 2}) rotate(-90)" class="tick" '
                 f'text-anchor="middle">{self.ylabel}</text>')
        return s

    def line(self, pts, color, dash="", width=2, points=False):
        pts = [(a, b) for a, b in pts if b is not None]
        if not pts:
            return []
        d = " ".join(f"{self.px(a):.1f},{self.py(b):.1f}" for a, b in pts)
        da = f' stroke-dasharray="{dash}"' if dash else ""
        s = [f'<polyline points="{d}" fill="none" stroke="{color}" stroke-width="{width}"{da}/>']
        if points or len(pts) == 1:
            s += [f'<circle cx="{self.px(a):.1f}" cy="{self.py(b):.1f}" r="3" fill="{color}"/>' for a, b in pts]
        return s


def main():
    args = sys.argv[1:]
    out = "tools/out/tune63.svg"
    if "-o" in args:
        i = args.index("-o")
        out = args[i + 1]
        del args[i:i + 2]
    path = args[0] if args else "tools/out/tune63_log.csv"
    rows = read(path)
    gens = [num(r["generation"]) for r in rows]
    fixed = {"generation", "elapsed_s", "best_train", "mean_train", "center_train", "validation",
             "val_best_train", "sigma"}
    wnames = [k for k in rows[0].keys() if k not in fixed]

    W, left, pw = 1100, 90, 760
    fit_vals = [num(r[k]) for r in rows for k, *_ in FIT_SERIES if num(r.get(k)) is not None]
    p1 = Panel(left, 50, pw, 300, nice_range(min(gens), max(gens)), nice_range(min(fit_vals), max(fit_vals)),
               "Fitness: training vs validation (higher is better)", "fitness")
    start = {k: num(rows[0][k]) for k in wnames}
    rel = {k: [(g, (num(r[k]) / abs(start[k])) if start[k] else num(r[k])) for g, r in zip(gens, rows)]
           for k in wnames}
    rvals = [v for k in wnames for _, v in rel[k] if v is not None]
    p2 = Panel(left, 440, pw, 380, p1.xr, nice_range(min(rvals), max(rvals)),
               "Weights of the CMA-ES centre (divided by |starting value|)", "relative weight")
    H = 880
    s = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
         'font-family="system-ui, sans-serif">',
         '<style>.title{font-size:15px;font-weight:600}.tick{font-size:11px;fill:#444}'
         '.grid{stroke:#e5e5e5}.frame{fill:none;stroke:#999}.leg{font-size:12px}</style>',
         f'<rect width="{W}" height="{H}" fill="#fff"/>']
    s += p1.frame()
    ly = p1.y + 6
    for key, label, color, dash in FIT_SERIES:
        pts = [(g, num(r.get(key))) for g, r in zip(gens, rows)]
        sparse = key in ("validation", "val_best_train")
        s += p1.line(pts, color, dash, points=sparse)
        s.append(f'<line x1="{p1.x + pw + 20}" x2="{p1.x + pw + 48}" y1="{ly}" y2="{ly}" stroke="{color}" '
                 f'stroke-width="2"' + (f' stroke-dasharray="{dash}"' if dash else "") + "/>")
        s.append(f'<text x="{p1.x + pw + 54}" y="{ly + 4}" class="leg">{label}</text>')
        ly += 20
    s += p2.frame()
    s += p2.line([(p2.xr[0], 1), (p2.xr[1], 1)], "#bbb", "3 3", 1)
    ly = p2.y + 6
    final = {k: rel[k][-1][1] for k in wnames}
    for i, k in enumerate(sorted(wnames, key=lambda k: -abs(final[k] or 0))):
        color = PALETTE[i % len(PALETTE)]
        s += p2.line(rel[k], color, width=1.6)
        s.append(f'<line x1="{p2.x + pw + 20}" x2="{p2.x + pw + 40}" y1="{ly}" y2="{ly}" stroke="{color}" '
                 'stroke-width="2"/>')
        s.append(f'<text x="{p2.x + pw + 46}" y="{ly + 4}" class="leg">{k} '
                 f'({num(rows[-1][k]):.3g})</text>')
        ly += 19
    s.append("</svg>")
    with open(out, "w") as f:
        f.write("\n".join(s))
    print(f"wrote {out} ({len(rows)} generations)")


if __name__ == "__main__":
    main()
