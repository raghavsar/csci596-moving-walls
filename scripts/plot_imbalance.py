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
    fig, axes = plt.subplots(1, 2, figsize=(10, 3.8), sharex=True)
    panels = [("lambda_atoms", "Atom-count imbalance  max/avg"),
              ("lambda", "Force-time imbalance  max/avg")]
    for ax, (key, title) in zip(axes, panels):
        for mode, meta, cols, path in runs:
            ax.plot(cols["time"], cols[key], color=mwstyle.MODE_COLOR.get(mode, "#6250d6"),
                    label=mwstyle.MODE_LABEL.get(mode, mode))
            ax.annotate(mwstyle.MODE_LABEL.get(mode, mode), (cols["time"][-1], cols[key][-1]),
                        xytext=(4, 0), textcoords="offset points", va="center",
                        fontsize=9, color=mwstyle.INK2)
        ax.axhline(1.0, color=mwstyle.INK2, lw=1, ls=":")
        ax.set_title(title, loc="left")
        ax.set_xlabel("simulated time (LJ units)")
        ax.set_ylim(bottom=0)
    axes[0].set_ylabel("max / avg over ranks")
    axes[0].legend(loc="upper right")
    sub = (f"P = {P} ranks (vproc {' '.join(meta0.get('vproc', []))}), "
           f"N = {meta0.get('nglob', ['?'])[0]} atoms, slab fraction f = {meta0.get('slab_frac', ['?'])[0]}")
    fig.suptitle(a.title or "Load imbalance of the expanding slab", x=0.01, ha="left",
                 fontsize=13, fontweight="bold")
    fig.text(0.01, 0.90, sub, ha="left", fontsize=9.5, color=mwstyle.INK2)
    fig.tight_layout(rect=(0, 0, 0.95, 0.90))
    mwstyle.save(fig, a.out)


if __name__ == "__main__":
    main()
