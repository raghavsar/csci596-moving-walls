#!/usr/bin/env python3
"""When do moving walls pay off? Speedup vs. how concentrated the atoms are (reads only from results/).

    python3 scripts/plot_fraction.py results/v0.5/e4_fraction_p16 -o media/fraction_p16.png

RUN_DIR holds f<frac>/ (one per slab fraction f), each with <mode>_t<n>/out.csv.
One panel: speedup T_off / T_mode per f (mean over trials; error bars propagate
the sample std of both means); the dotted line at 1 means "no gain". Also
writes RUN_DIR/fraction.csv.
"""
import argparse
import math
import os
import re
import statistics as st
import sys
from fractions import Fraction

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

    data, meta0 = {}, None   # data[f][mode] = [cpu times]
    for fd in sorted(os.listdir(a.run_dir)):
        mf = re.fullmatch(r"f([0-9.]+)", fd)
        if not mf:
            continue
        f = float(mf.group(1))
        for name in sorted(os.listdir(os.path.join(a.run_dir, fd))):
            m = re.fullmatch(r"(\w+?)_t\d+", name)
            p = os.path.join(a.run_dir, fd, name, "out.csv")
            if m and os.path.isfile(p):
                data.setdefault(f, {}).setdefault(m.group(1), []).append(footer(p)["cpu"])
                if meta0 is None:
                    meta0 = mwstyle.load_csv(p)[0]
    fs = sorted(data)
    modes = [md for md in ("count", "time") if any(md in data[f] for f in fs)]

    rows = []
    fig, ax = plt.subplots(figsize=(6.4, 3.9))
    for i, md in enumerate(modes):
        xs, ys, es = [], [], []
        for j, f in enumerate(fs):
            off, on = data[f]["off"], data[f][md]
            mo, mn = st.mean(off), st.mean(on)
            so = st.stdev(off) if len(off) > 1 else 0.0
            sn = st.stdev(on) if len(on) > 1 else 0.0
            s = mo / mn
            e = s * math.hypot(so / mo, sn / mn)
            xs.append(j + (i - 0.5) * 0.12)
            ys.append(s)
            es.append(e)
            rows.append((f, md, len(off), mo, so, mn, sn, s, e))
        ax.errorbar(xs, ys, yerr=es, color=mwstyle.MODE_COLOR[md], marker="o", ms=7, lw=2, capsize=3,
                    mec=mwstyle.SURFACE, mew=1.5, label=mwstyle.MODE_LABEL[md])
        for x, y in zip(xs, ys):
            ax.annotate(f"{y:.1f}×", (x, y), xytext=(0, 9) if i else (0, -16), textcoords="offset points",
                        ha="center", fontsize=9, color=mwstyle.INK2)
    ax.axhline(1, color=mwstyle.INK2, lw=1, ls=":")
    ax.set_xticks(range(len(fs)))
    ax.set_xticklabels([f"{Fraction(f).limit_denominator(64)}" + (" (uniform)" if f == 1 else "") for f in fs])
    ax.set_xlabel("slab fraction f (share of the box the atoms start in)")
    ax.set_ylabel("speedup over fixed walls")
    ax.set_ylim(0, max(r[7] + r[8] for r in rows) * 1.15)
    ax.legend(loc="upper right")
    P = 1
    for v in meta0.get("vproc", ["1"]):
        P *= int(v)
    n = rows[0][2]
    fig.suptitle("Moving walls pay off when the atoms are bunched up", x=0.01, ha="left",
                 fontsize=13, fontweight="bold")
    fig.text(0.01, 0.905, f"P = {P} ranks, {meta0.get('ucells', ['?'])[0]}×{meta0.get('ucells', ['?', '?'])[1]}×"
             f"{meta0.get('ucells', ['?', '?', '?'])[2]} cells, {meta0.get('steps', ['?'])[0]} steps, K = "
             f"{meta0.get('lb_every', ['?'])[0]}, mean ± std of {n} trials", ha="left", fontsize=9.5,
             color=mwstyle.INK2)
    fig.tight_layout(rect=(0, 0, 1, 0.89))
    mwstyle.save(fig, a.out)

    out = os.path.join(a.run_dir, "fraction.csv")
    with open(out, "w") as fh:
        fh.write("slab_frac,mode,trials,off_mean_s,off_std_s,mode_mean_s,mode_std_s,speedup,speedup_err\n")
        for r in rows:
            fh.write(",".join(f"{v:.6g}" if isinstance(v, float) else str(v) for v in r) + "\n")
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
