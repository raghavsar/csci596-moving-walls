#!/usr/bin/env python3
"""Energy conservation with and without moving walls (reads only from results/).

    python3 scripts/plot_energy.py results/v0.4/validation/{off,count,time}/out.csv -o media/energy.png

One panel: total energy per atom minus its first recorded value, against
simulated time, one line per run colored by its load-balancing mode.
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
    a = ap.parse_args()
    mwstyle.setup()

    runs = []
    for p in a.csv:
        meta, cols = mwstyle.load_csv(p)
        runs.append((mwstyle.mode_of(meta), meta, cols))
    order = {"off": 0, "count": 1, "time": 2}
    runs.sort(key=lambda r: order.get(r[0], 9))

    fig, ax = plt.subplots(figsize=(7.2, 3.6))
    for mode, meta, cols in runs:
        e0 = cols["te"][0]
        ax.plot(cols["time"], [e - e0 for e in cols["te"]], lw=1.6,
                color=mwstyle.MODE_COLOR.get(mode, "#6250d6"), label=mwstyle.MODE_LABEL.get(mode, mode))
    ax.axhline(0, color=mwstyle.INK2, lw=1, ls=":")
    ax.set_xlabel("simulated time (LJ units)")
    ax.set_ylabel("E(t) − E(first record)\n(LJ energy per atom)")
    ax.legend(loc="best")
    m = runs[0][1]
    P = 1
    for v in m.get("vproc", ["1"]):
        P *= int(v)
    fig.suptitle("Moving walls do not change energy conservation", x=0.01, ha="left",
                 fontsize=13, fontweight="bold")
    fig.text(0.01, 0.9, f"P = {P} ranks (vproc {' '.join(m.get('vproc', []))}), N = {m.get('nglob', ['?'])[0]} "
             f"atoms, f = {m.get('slab_frac', ['?'])[0]}, dt = {m.get('dt', ['?'])[0]}, "
             f"{m.get('steps', ['?'])[0]} steps", ha="left", fontsize=9.5, color=mwstyle.INK2)
    fig.tight_layout(rect=(0, 0, 1, 0.88))
    mwstyle.save(fig, a.out)


if __name__ == "__main__":
    main()
