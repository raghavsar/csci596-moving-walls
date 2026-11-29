#!/usr/bin/env python3
"""Imbalance over time, LB off vs on (reads only from results/).

    python3 scripts/plot_imbalance.py results/v0.3/slab_p16/*.csv -o media/imbalance.png

Each CSV is one run; its lb_mode (from the CSV metadata) picks the color.
Two panels, one measure each (never a dual axis):
  left : lambda_atoms = max/avg resident-atom count over ranks
  right: lambda       = max/avg force-computation time over ranks
The dotted line at 1 is perfect balance.
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mwstyle  # noqa: E402
from mwstyle import plt  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("csv", nargs="+")
    ap.add_argument("-o", "--out", required=True)
    ap.add_argument("--title", default=None)
    a = ap.parse_args()

    mwstyle.setup()
    runs = []
    for path in a.csv:
        meta, cols = mwstyle.load_csv(path)
        runs.append((mwstyle.mode_of(meta), meta, cols, path))
    order = {"off": 0, "count": 1, "time": 2}
    runs.sort(key=lambda r: order.get(r[0], 9))

    meta0 = runs[0][1]
    P = 1
    for v in meta0.get("vproc", ["1", "1", "1"]):
        P *= int(v)
    fig, axes = plt.subplots(1, 2, figsize=(10.5, 3.9), sharex=True)
    panels = [("lambda_atoms", "Atom-count imbalance  max/avg"),
              ("lambda", "Force-time imbalance  max/avg")]
    ymax = max(max(c[k]) for _, _, c, _ in runs for k, _ in panels)
    for ax, (key, title) in zip(axes, panels):
        ends = []
        for mode, meta, cols, path in runs:
            ax.plot(cols["time"], cols[key], color=mwstyle.MODE_COLOR.get(mode, "#6250d6"),
                    label=mwstyle.MODE_LABEL.get(mode, mode))
            ends.append([cols[key][-1], mwstyle.MODE_LABEL.get(mode, mode), cols["time"][-1]])
        # direct end labels, pushed apart so they never overlap
        ends.sort()
        gap = 0.075 * ymax * 1.05
        for i in range(1, len(ends)):
            ends[i][0] = max(ends[i][0], ends[i - 1][0] + gap)
        for y, label, x in ends:
            ax.annotate(label, (x, y), xytext=(4, 0), textcoords="offset points", va="center",
                        fontsize=9, color=mwstyle.INK2, annotation_clip=False)
        ax.axhline(1.0, color=mwstyle.INK2, lw=1, ls=":")
        ax.set_title(title, loc="left")
        ax.set_xlabel("simulated time (LJ units)")
        ax.set_ylim(0, ymax * 1.05)
    axes[0].set_ylabel("max / avg over ranks")
    axes[0].legend(loc="upper right")
    sub = (f"P = {P} ranks (vproc {' '.join(meta0.get('vproc', []))}), "
           f"N = {meta0.get('nglob', ['?'])[0]} atoms, slab fraction f = {meta0.get('slab_frac', ['?'])[0]}")
    fig.suptitle(a.title or "Load imbalance of the expanding slab", x=0.01, ha="left",
                 fontsize=13, fontweight="bold")
    fig.text(0.01, 0.905, sub, ha="left", fontsize=9.5, color=mwstyle.INK2)
    fig.tight_layout(rect=(0, 0, 0.93, 0.89))
    mwstyle.save(fig, a.out)


if __name__ == "__main__":
    main()
