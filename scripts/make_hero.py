#!/usr/bin/env python3
"""Hero animation: atoms colored by owner rank, walls on top (reads only from results/).

    python3 scripts/make_hero.py results/v0.4/hero/off results/v0.4/hero/count -o media/hero.gif

Each RUN_DIR holds the extended-XYZ dumps written by mwmd (dump_prefix=dump,
dump_every=N): dump_0000000.xyz, ... Every frame shows the atoms projected
on the x-y plane, side by side for the runs given, with neighboring ranks
alternating between two colors so each rank's strip is visible, and the walls
as vertical lines. A bar under each panel shows the busiest rank's atom count
divided by the average (1 = perfectly balanced).
"""
import argparse
import glob
import os
import re
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mwstyle  # noqa: E402
from mwstyle import plt  # noqa: E402
from matplotlib.animation import FuncAnimation, PillowWriter  # noqa: E402

EVEN, ODD = "#2a78d6", "#eb6834"   # categorical slots 1 and 2, alternating by rank


def read_xyz(path):
    with open(path) as fh:
        n = int(fh.readline())
        head = fh.readline()
        data = np.loadtxt(fh, usecols=(1, 2, 3, 4), max_rows=n)
    lat = [float(v) for v in re.search(r'Lattice="([^"]+)"', head).group(1).split()]
    step = int(re.search(r"Step=(\d+)", head).group(1))
    tm = float(re.search(r"Time=([0-9.eE+-]+)", head).group(1))
    m = re.search(r'walls_x="([^"]+)"', head)
    walls = [float(v) for v in m.group(1).split()] if m else [0.0, lat[0]]
    return dict(xyz=data[:, :3], rank=data[:, 3].astype(int), box=(lat[0], lat[4], lat[8]),
                step=step, time=tm, walls=walls)


def label_of(run_dir):
    csvs = glob.glob(os.path.join(run_dir, "*.csv"))
    for c in csvs:
        meta, _ = mwstyle.load_csv(c)
        if "lb_mode" in meta:
            return mwstyle.MODE_LABEL.get(mwstyle.mode_of(meta), mwstyle.mode_of(meta))
    return os.path.basename(run_dir.rstrip("/"))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("runs", nargs="+")
    ap.add_argument("-o", "--out", required=True)
    ap.add_argument("--fps", type=int, default=8)
    ap.add_argument("--stride", type=int, default=1, help="use every n-th dump")
    a = ap.parse_args()
    mwstyle.setup()

    runs = []
    for d in a.runs:
        files = sorted(glob.glob(os.path.join(d, "dump_*.xyz")))[::a.stride]
        if not files:
            sys.exit(f"no dumps in {d}")
        runs.append((label_of(d), [read_xyz(f) for f in files]))
    nfr = min(len(fr) for _, fr in runs)
    Lx, Ly, _ = runs[0][1][0]["box"]
    nranks = max(int(fr[0]["rank"].max()) for _, fr in runs) + 1

    fig, axes = plt.subplots(2, len(runs), figsize=(5.6 * len(runs), 2.9),
                             gridspec_kw=dict(height_ratios=[1.25, 0.28], hspace=0.75),
                             squeeze=False)
    arts = []
    for j, (label, frames) in enumerate(runs):
        ax, bx = axes[0][j], axes[1][j]
        ax.set_xlim(0, Lx); ax.set_ylim(0, Ly)  # x stretched less than 1.2x vs. y at this size
        ax.set_xticks([]); ax.set_yticks([]); ax.grid(False)
        for s in ax.spines.values():
            s.set_visible(True); s.set_color(mwstyle.INK2); s.set_linewidth(0.8)
        ax.set_title(label, loc="left")
        sc = ax.scatter([], [], s=1.2, linewidths=0)
        wl = [ax.axvline(0, color=mwstyle.INK, lw=1.2) for _ in range(len(frames[0]["walls"]) - 2)]
        bar = bx.barh([0], [1], color=mwstyle.INK2, height=0.6)[0]
        bx.set_xlim(0, nranks / 2 + 0.2); bx.set_ylim(-0.6, 0.6); bx.set_yticks([])
        bx.axvline(1, color=mwstyle.INK2, lw=1, ls=":")
        bx.grid(False)
        bx.spines["left"].set_visible(False)
        txt = bx.text(0.99, 0.5, "", transform=bx.transAxes, ha="right", va="center", fontsize=9,
                      color=mwstyle.INK)
        bx.set_xlabel("busiest rank's atoms ÷ average", fontsize=9)
        arts.append((frames, sc, wl, bar, txt))
    ttl = fig.suptitle("", x=0.01, ha="left", fontsize=12, fontweight="bold")
    fig.subplots_adjust(left=0.02, right=0.98, top=0.82, bottom=0.17, wspace=0.08)

    def draw(i):
        out = []
        for frames, sc, wl, bar, txt in arts:
            f = frames[i]
            sc.set_offsets(f["xyz"][:, :2])
            sc.set_color(np.where(f["rank"] % 2 == 0, EVEN, ODD))
            for line, w in zip(wl, f["walls"][1:-1]):
                line.set_xdata([w, w])
            counts = np.bincount(f["rank"], minlength=nranks)
            lam = counts.max() / counts.mean()
            bar.set_width(lam)
            txt.set_text(f"{lam:.2f}")
            out += [sc, bar, txt] + wl
        ttl.set_text(f"Moving walls follow the expanding slab   t = {arts[0][0][i]['time']:.1f}")
        return out

    anim = FuncAnimation(fig, draw, frames=nfr, blit=False)
    os.makedirs(os.path.dirname(a.out) or ".", exist_ok=True)
    anim.save(a.out, writer=PillowWriter(fps=a.fps), dpi=100)
    print(f"wrote {a.out} ({nfr} frames)")


if __name__ == "__main__":
    main()
