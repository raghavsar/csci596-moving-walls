#!/usr/bin/env python3
"""Run time vs. rebalancing interval K (H3); reads only from results/.

    python3 scripts/plot_interval.py results/v0.4/interval_p8 -o media/interval_p8.png

RUN_DIR holds off_t<n>/ and K<k>_t<n>/ (one per interval and trial) with an
out.csv each. One panel: mean MD-loop time (dots, error bars = sample std over
trials) against K on a log axis; the dotted line is LB off (band = its std).
"""
import argparse
import os
import re
import statistics as st
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mwstyle  # noqa: E402
from mwstyle import plt  # noqa: E402
from summarize import footer  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("run_dir")
    ap.add_argument("-o", "--out", required=True)
    a = ap.parse_args()
    mwstyle.setup()

    times, mode, meta0 = {}, None, None
    for name in sorted(os.listdir(a.run_dir)):
        m = re.fullmatch(r"(off|K(\d+))_t\d+", name)
        f = os.path.join(a.run_dir, name, "out.csv")
        if not (m and os.path.isfile(f)):
            continue
        key = "off" if m.group(1) == "off" else int(m.group(2))
        times.setdefault(key, []).append(footer(f)["cpu"])
        if key != "off" and mode is None:
            meta0 = mwstyle.load_csv(f)[0]
            mode = mwstyle.mode_of(meta0)
    ks = sorted(k for k in times if k != "off")
    mean = [st.mean(times[k]) for k in ks]
    sd = [st.stdev(times[k]) if len(times[k]) > 1 else 0 for k in ks]

    fig, ax = plt.subplots(figsize=(6.4, 3.9))
    if "off" in times:
        mo = st.mean(times["off"])
        so = st.stdev(times["off"]) if len(times["off"]) > 1 else 0
        ax.axhspan(mo - so, mo + so, color=mwstyle.MODE_COLOR["off"], alpha=0.12, lw=0)
        ax.axhline(mo, color=mwstyle.MODE_COLOR["off"], lw=1.6, ls=":")
        ax.annotate(mwstyle.MODE_LABEL["off"], (ks[-1], mo), xytext=(6, 6), textcoords="offset points",
                    fontsize=9, color=mwstyle.INK2, ha="right", va="bottom")
    col = mwstyle.MODE_COLOR.get(mode, "#6250d6")
    ax.errorbar(ks, mean, yerr=sd, color=col, marker="o", ms=7, lw=2, capsize=3,
                mec=mwstyle.SURFACE, mew=1.5, label=mwstyle.MODE_LABEL.get(mode, mode))
    best = ks[mean.index(min(mean))]
    ax.annotate(f"best K = {best}", (best, min(mean)), xytext=(0, -16), textcoords="offset points",
                ha="center", fontsize=9, color=mwstyle.INK2)
    ax.set_xscale("log")
    ax.set_xticks(ks)
    ax.set_xticklabels([str(k) for k in ks])
    ax.minorticks_off()
    ax.set_xlabel("rebalancing interval K (steps)")
    ax.set_ylabel("run time (s), mean ± std")
    ax.set_ylim(bottom=0)
    ax.legend(loc="lower left")
    n = len(times[ks[0]])
    P = 1
    for v in meta0.get("vproc", ["1"]):
        P *= int(v)
    fig.suptitle("How often should the walls move?", x=0.01, ha="left", fontsize=13, fontweight="bold")
    fig.text(0.01, 0.905, f"P = {P} ranks, N = {meta0.get('nglob', ['?'])[0]} atoms, "
             f"f = {meta0.get('slab_frac', ['?'])[0]}, {meta0.get('steps', ['?'])[0]} steps, "
             f"{n} trials", ha="left", fontsize=9.5, color=mwstyle.INK2)
    fig.tight_layout(rect=(0, 0, 1, 0.89))
    mwstyle.save(fig, a.out)


if __name__ == "__main__":
    main()
