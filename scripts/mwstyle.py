"""Shared plotting style and CSV loading for all figures.

Colors follow the ENTITY, never its rank: the same load-balancing mode
always has the same color in every figure. Palette: validated
categorical slots 1-3 (CVD-safe as a set of three).
"""
import csv
import os

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

SURFACE = "#fcfcfb"
INK = "#0b0b0b"
INK2 = "#52514e"
GRID = "#e4e3df"

MODE_COLOR = {
    "off": "#2a78d6",    # slot 1 blue
    "count": "#eb6834",  # slot 2 orange
    "time": "#1baf7a",   # slot 3 aqua
}
MODE_LABEL = {"off": "LB off", "count": "LB: atom count", "time": "LB: force time"}


def setup():
    plt.rcParams.update({
        "figure.facecolor": SURFACE,
        "axes.facecolor": SURFACE,
        "savefig.facecolor": SURFACE,
        "axes.edgecolor": INK2,
        "axes.labelcolor": INK,
        "axes.titlecolor": INK,
        "xtick.color": INK2,
        "ytick.color": INK2,
        "text.color": INK,
        "axes.grid": True,
        "grid.color": GRID,
        "grid.linewidth": 0.8,
        "axes.spines.top": False,
        "axes.spines.right": False,
        "lines.linewidth": 2.0,
        "font.size": 11,
        "axes.titlesize": 12,
        "legend.frameon": False,
    })


def load_csv(path):
    """Return (meta, columns) from an mwmd CSV; '#' lines are metadata."""
    meta, lines = {}, []
    with open(path) as fh:
        for ln in fh:
            if ln.startswith("#"):
                parts = ln[1:].split()
                if parts:
                    meta[parts[0]] = parts[1:]
            else:
                lines.append(ln)
    rows = list(csv.DictReader(lines))
    cols = {k: [] for k in rows[0]} if rows else {}
    for r in rows:
        for k, v in r.items():
            try:
                cols[k].append(float(v))
            except ValueError:
                cols[k].append(v)
    return meta, cols


def mode_of(meta):
    return meta.get("lb_mode", ["off"])[0]


def save(fig, out):
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    fig.savefig(out, dpi=160, bbox_inches="tight")
    print(f"wrote {out}")
