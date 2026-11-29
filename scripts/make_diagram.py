#!/usr/bin/env python3
"""Method diagram (schematic, not data): how the walls are placed and how
coordinates are shifted between neighbors with unequal widths.

    python3 scripts/make_diagram.py -o media/method.png

Top: a schematic load profile along x (a dense slab) and its cumulative sum;
the walls go where the cumulative load crosses k/P of the total (P = 4).
Bottom: rank 1's local frame [0, al) and the two shift rules used when atoms
are copied or moved to a neighbor.
"""
import argparse
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mwstyle  # noqa: E402
from mwstyle import plt  # noqa: E402
from matplotlib.patches import FancyArrowPatch, Rectangle  # noqa: E402

FILL = ["#d6e6f9", "#fde2d6"]   # light tints of categorical slots 1 and 2, alternating by rank


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-o", "--out", required=True)
    a = ap.parse_args()
    mwstyle.setup()

    L, P = 10.0, 4
    x = np.linspace(0, L, 1001)
    load = 0.08 + np.exp(-((x - 5.0) / 1.3) ** 4)          # schematic slab
    cum = np.concatenate([[0], np.cumsum(0.5 * (load[1:] + load[:-1]) * np.diff(x))])
    cum /= cum[-1]
    walls = [0.0] + [float(np.interp(k / P, cum, x)) for k in range(1, P)] + [L]

    fig = plt.figure(figsize=(9.6, 6.2))
    gs = fig.add_gridspec(3, 1, height_ratios=[1.1, 1.1, 1.3], hspace=0.55)
    ax0, ax1, ax2 = (fig.add_subplot(gs[i]) for i in range(3))

    # 1. load profile with the strips
    for k in range(P):
        ax0.axvspan(walls[k], walls[k + 1], color=FILL[k % 2], lw=0)
        ax0.text(0.5 * (walls[k] + walls[k + 1]), 1.12, f"rank {k}", ha="center", fontsize=9,
                 color=mwstyle.INK)
    ax0.plot(x, load, color=mwstyle.INK, lw=1.8)
    for w in walls[1:-1]:
        ax0.axvline(w, color=mwstyle.INK, lw=1.4)
    ax0.set_xlim(0, L); ax0.set_ylim(0, 1.3)
    ax0.set_yticks([]); ax0.set_xticks([]); ax0.grid(False)
    ax0.set_title("1. Each rank bins the cost of its atoms along x; one MPI_Allreduce sums the bins",
                  loc="left", fontsize=10.5)
    ax0.set_ylabel("load")

    # 2. cumulative load and equal-share cuts
    ax1.plot(x, cum, color=mwstyle.INK, lw=1.8)
    for k in range(1, P):
        ax1.plot([0, walls[k]], [k / P, k / P], color=mwstyle.INK2, lw=1, ls=":")
        ax1.plot([walls[k], walls[k]], [0, k / P], color=mwstyle.INK, lw=1.4)
        ax1.text(walls[k], -0.2, f"wall[{k}]", ha="center", va="top", fontsize=9)
        ax1.text(0.1, k / P + 0.03, f"{k}/{P}", fontsize=8.5, color=mwstyle.INK2)
    ax1.set_xlim(0, L); ax1.set_ylim(0, 1.05)
    ax1.set_xticks([]); ax1.set_yticks([]); ax1.grid(False)
    ax1.set_ylabel("cumulative")
    ax1.set_title("2. New walls where the cumulative load reaches k/P (min width ≥ cutoff, optional damping)",
                  loc="left", fontsize=10.5)

    # 3. local frame and shift rules for rank 1
    w0, w1, w2 = walls[1] - walls[0], walls[2] - walls[1], walls[3] - walls[2]
    for k in range(P):
        ax2.add_patch(Rectangle((walls[k], 0.3), walls[k + 1] - walls[k], 0.5, color=FILL[k % 2], lw=0))
        ax2.text(0.5 * (walls[k] + walls[k + 1]), 0.55, f"rank {k}", ha="center", va="center", fontsize=9)
    for w in walls[1:-1]:
        ax2.plot([w, w], [0.3, 0.8], color=mwstyle.INK, lw=1.4)
    ax2.annotate("", xy=(walls[2], 0.95), xytext=(walls[1], 0.95),
                 arrowprops=dict(arrowstyle="<->", color=mwstyle.INK, lw=1.2))
    ax2.text(0.5 * (walls[1] + walls[2]), 1.0, "rank 1's local frame  0 ≤ x < al = its width",
             ha="center", va="bottom", fontsize=9.5)
    arr = dict(arrowstyle="-|>", mutation_scale=14, lw=1.6, color=mwstyle.INK)
    ax2.add_patch(FancyArrowPatch((walls[2] - 0.3, 0.2), (walls[2] + 0.5, -0.05),
                                  connectionstyle="arc3,rad=0.3", **arr))
    ax2.text(walls[2] + 0.6, -0.12, "to the high neighbor:  x' = x − al  (my width)",
             ha="left", va="top", fontsize=9.5)
    ax2.add_patch(FancyArrowPatch((walls[1] + 0.3, 0.2), (walls[1] - 0.5, -0.05),
                                  connectionstyle="arc3,rad=-0.3", **arr))
    ax2.text(walls[1] - 0.6, -0.12, "to the low neighbor:  x' = x + width[0]\n(that neighbor's width)",
             ha="right", va="top", fontsize=9.5)
    ax2.set_xlim(0, L); ax2.set_ylim(-0.55, 1.2); ax2.axis("off")
    ax2.set_title("3. Every rank shifts its atoms into the new frames and atom_move runs until every atom "
                  "is inside its owner's walls", loc="left", fontsize=10.5)
    fig.suptitle("How the walls move (schematic, P = 4)", x=0.01, ha="left", fontsize=13, fontweight="bold")
    del w0, w1, w2
    mwstyle.save(fig, a.out)


if __name__ == "__main__":
    main()
