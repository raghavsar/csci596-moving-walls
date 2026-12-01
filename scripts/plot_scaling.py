#!/usr/bin/env python3
"""Strong scaling: speedup and parallel efficiency, LB off vs on (reads only from results/).

    python3 scripts/plot_scaling.py results/v0.4.1/scaling_local -o media/scaling_local.png

RUN_DIR holds P<p>_<mode>_t<n>/out.csv. The serial run P1_off is the
reference for every mode: S_P = T(1) / T(P) and E_P = S_P / P (course
definitions, fixed problem size). Two panels, one measure each; the dotted
lines are ideal scaling. Also writes RUN_DIR/scaling.csv.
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

    t = {}
    meta0, grid, host = None, {}, ""
    for name in sorted(os.listdir(a.run_dir)):
        m = re.fullmatch(r"P(\d+)_(\w+?)_t\d+", name)
        f = os.path.join(a.run_dir, name, "out.csv")
        if m and os.path.isfile(f):
            t.setdefault((int(m.group(1)), m.group(2)), []).append(footer(f)["cpu"])
            meta = mwstyle.load_csv(f)[0]
            grid[int(m.group(1))] = [int(v) for v in meta.get("vproc", ["1", "1", "1"])]
            if meta0 is None:
                meta0 = meta
                hp = os.path.join(a.run_dir, name, "host.txt")
                host = open(hp).read() if os.path.isfile(hp) else ""
    t1 = st.mean(t[(1, "off")])
    modes = sorted({md for (_, md) in t}, key=lambda md: {"off": 0, "count": 1, "time": 2}.get(md, 9))

    rows = []
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(10, 3.9))
    for md in modes:
        ps = sorted({1} | {p for (p, mm) in t if mm == md})
        tp = [st.mean(t[(p, md)]) if (p, md) in t else t1 for p in ps]
        sp = [t1 / x for x in tp]
        ep = [s / p for s, p in zip(sp, ps)]
        for p, x, s, e in zip(ps, tp, sp, ep):
            sd = st.stdev(t[(p, md)]) if (p, md) in t and len(t[(p, md)]) > 1 else 0.0
            rows.append((md, p, x, sd, s, e))
        c = mwstyle.MODE_COLOR.get(md, "#6250d6")
        lab = mwstyle.MODE_LABEL.get(md, md)
        ax1.plot(ps, sp, marker="o", ms=7, color=c, label=lab, mec=mwstyle.SURFACE, mew=1.5)
        ax2.plot(ps, ep, marker="o", ms=7, color=c, label=lab, mec=mwstyle.SURFACE, mew=1.5)
        ax2.annotate(f"{ep[-1]:.0%}", (ps[-1], ep[-1]), xytext=(6, 0), textcoords="offset points",
                     va="center", fontsize=9, color=mwstyle.INK2)
    pall = sorted({p for p, _ in t} | {1})
    ax1.plot(pall, pall, color=mwstyle.INK2, lw=1, ls=":")   # ideal S = P at the measured P
    ax1.annotate("ideal", (pall[-1], pall[-1]), xytext=(-4, 0), textcoords="offset points",
                 ha="right", va="center", fontsize=9, color=mwstyle.INK2)
    ax2.axhline(1, color=mwstyle.INK2, lw=1, ls=":")
    ps_all = sorted({p for p, _ in t})
    grids = [f"{p} = {'×'.join(map(str, grid[p]))}" for p in ps_all if grid[p][1:] != [1, 1]]
    for ax in (ax1, ax2):
        ax.set_xscale("log", base=2)
        ax.set_xticks(ps_all)
        ax.set_xticklabels([str(p) for p in ps_all])
        ax.minorticks_off()
        ax.set_xlabel("ranks P")
    ax1.set_title("Speedup  T(1) / T(P)", loc="left")
    ax2.set_title("Parallel efficiency  speedup / P", loc="left")
    ax1.set_ylim(bottom=0)
    ax2.set_ylim(0, 1.1)
    ax2.yaxis.set_major_formatter(plt.FuncFormatter(lambda v, _: f"{v:.0%}"))
    ax1.legend(loc="upper left")
    fig.suptitle("Strong scaling of the expanding slab", x=0.01, ha="left", fontsize=13, fontweight="bold")
    n = len(t[(1, "off")])
    if "SLURM_JOB_ID=none" not in host and "model name" in host:   # cluster run: name the CPU
        cpu = re.search(r"model name\s*:\s*(.+)", host).group(1).strip()
        hw = f"CARC Discovery, {cpu}, 16 ranks per node"
    else:
        hw = "laptop (4 performance + 6 efficiency cores)"
    layout = "P strips along x" + (f" ({', '.join(grids)} grids)" if grids else "")
    fig.text(0.01, 0.9, f"N = {meta0.get('nglob', ['?'])[0]} atoms, f = {meta0.get('slab_frac', ['?'])[0]}, "
             f"{meta0.get('steps', ['?'])[0]} steps, mean of {n} trials; {layout}\n{hw}", ha="left",
             va="top", fontsize=9.5, color=mwstyle.INK2)
    fig.tight_layout(rect=(0, 0, 0.97, 0.84))
    mwstyle.save(fig, a.out)

    out = os.path.join(a.run_dir, "scaling.csv")
    with open(out, "w") as fh:
        fh.write("mode,P,cpu_mean_s,cpu_std_s,speedup,efficiency\n")
        for md, p, x, sd, s, e in rows:
            fh.write(f"{md},{p},{x:.6g},{sd:.6g},{s:.6g},{e:.6g}\n")
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
