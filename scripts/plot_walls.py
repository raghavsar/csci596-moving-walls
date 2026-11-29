#!/usr/bin/env python3
"""Wall kymograph: x-density of the slab over time with the x-walls on top.

    python3 scripts/plot_walls.py RUN_DIR [RUN_DIR ...] -o media/walls.png

Each RUN_DIR (under results/) must hold out.csv (with interior walls wx1..)
and profile.csv (x-density profile). One panel per run, side by side,
sharing the color scale: position x horizontally, time upward.
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mwstyle  # noqa: E402
from mwstyle import plt  # noqa: E402
from matplotlib import patheffects  # noqa: E402
from matplotlib.colors import LinearSegmentedColormap  # noqa: E402

# Sequential: one hue (blue), light -> dark, starting at the surface.
SEQ = LinearSegmentedColormap.from_list(
    "seq_blue", [mwstyle.SURFACE, "#cde2fb", "#86b6ef", "#3987e5", "#256abf", "#184f95"])


def load_profile(path):
    import csv
    with open(path) as fh:
        lines = [ln for ln in fh if not ln.startswith("#")]
    rows = list(csv.reader(lines))
    head, data = rows[0], rows[1:]
    steps = [int(r[0]) for r in data]
    dens = [[float(v) for v in r[1:]] for r in data]
    return steps, dens, len(head) - 1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("runs", nargs="+")
    ap.add_argument("-o", "--out", required=True)
    ap.add_argument("--title", default="Walls follow the expanding slab")
    a = ap.parse_args()
    mwstyle.setup()

    panels = []
    vmax = 0.0
    for d in a.runs:
        meta, cols = mwstyle.load_csv(os.path.join(d, "out.csv"))
        steps, dens, nb = load_profile(os.path.join(d, "profile.csv"))
        vmax = max(vmax, max(max(r) for r in dens))
        panels.append((d, meta, cols, steps, dens, nb))

    fig, axes = plt.subplots(1, len(panels), figsize=(4.6 * len(panels), 4.4),
                             sharey=True, squeeze=False)
    for ax, (d, meta, cols, steps, dens, nb) in zip(axes[0], panels):
        L = float(meta["box"][0])
        dt = float(meta["dt"][0])
        t = [s * dt for s in steps]
        im = ax.imshow(dens, origin="lower", aspect="auto", cmap=SEQ, vmin=0, vmax=vmax,
                       extent=(0, L, t[0], t[-1]), interpolation="nearest")
        wkeys = sorted((k for k in cols if k.startswith("wx")), key=lambda k: int(k[2:]))
        for k in wkeys:
            ln, = ax.plot(cols[k], cols["time"], color="white", lw=1.4)
            ln.set_path_effects([patheffects.Stroke(linewidth=2.6, foreground=mwstyle.INK),
                                 patheffects.Normal()])
        mode = mwstyle.mode_of(meta)
        ax.set_title(mwstyle.MODE_LABEL.get(mode, mode), loc="left")
        ax.set_xlabel("x (LJ units)")
        ax.grid(False)
    axes[0][0].set_ylabel("simulated time (LJ units)")
    cb = fig.colorbar(im, ax=axes[0].tolist(), fraction=0.03, pad=0.02)
    cb.set_label("atoms per bin")
    cb.outline.set_visible(False)
    fig.suptitle(a.title, x=0.01, ha="left", fontsize=13, fontweight="bold")
    mwstyle.save(fig, a.out)


if __name__ == "__main__":
    main()
