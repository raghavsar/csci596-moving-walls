#!/usr/bin/env python3
"""Summarize repeated trials into one table (reads only from results/).

    python3 scripts/summarize.py results/v0.3/slab_p8 [-o summary.csv]

RUN_DIR holds one sub-directory per run, named <case>_t<trial> (for example
off_t1, count_t2), each with an out.csv written by mwmd. For every case this
prints and writes (default RUN_DIR/summary.csv): the number of trials, the
MD-loop time `cpu` (mean and sample std), communication and rebalance time,
the speedup over the case named `off` (or `<prefix>_off` for `<prefix>_<mode>`;
ratio of mean times), and the imbalance measures averaged over the run.
"""
import argparse
import os
import re
import statistics as st
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mwstyle  # noqa: E402


def footer(path):
    with open(path) as fh:
        for ln in fh:
            if ln.startswith("# cpu "):
                p = ln[1:].split()
                return {p[i]: float(p[i + 1]) for i in range(0, len(p) - 1, 2)}
    sys.exit(f"{path}: no timing footer")


def mean_std(xs):
    return st.mean(xs), (st.stdev(xs) if len(xs) > 1 else 0.0)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("run_dir")
    ap.add_argument("-o", "--out")
    a = ap.parse_args()

    cases = {}
    for name in sorted(os.listdir(a.run_dir)):
        m = re.fullmatch(r"(.+)_t(\d+)", name)
        f = os.path.join(a.run_dir, name, "out.csv")
        if m and os.path.isfile(f):
            cases.setdefault(m.group(1), []).append(f)
    if not cases:
        sys.exit(f"no <case>_t<n>/out.csv under {a.run_dir}")

    rows = []
    for case, files in cases.items():
        ft = [footer(f) for f in files]
        data = [mwstyle.load_csv(f)[1] for f in files]
        cpu = mean_std([x["cpu"] for x in ft])
        rows.append({
            "case": case,
            "trials": len(files),
            "cpu_mean_s": cpu[0],
            "cpu_std_s": cpu[1],
            "comt_mean_s": st.mean(x["comt"] for x in ft),
            "rebal_mean_s": st.mean(x["t_rebal_total"] for x in ft),
            "n_rebal": int(ft[0]["n_rebal"]),
            "lambda_atoms_first": data[0]["lambda_atoms"][0],
            "lambda_atoms_avg": st.mean(st.mean(d["lambda_atoms"]) for d in data),
            "lambda_force_avg": st.mean(st.mean(d["lambda"]) for d in data),
        })
    by_case = {r["case"]: r for r in rows}
    for r in rows:   # reference: the case `off`, or `<prefix>_off` for a case `<prefix>_<mode>`
        pre = r["case"].rsplit("_", 1)[0] + "_" if "_" in r["case"] else ""
        off = by_case.get(pre + "off") or by_case.get("off")
        r["speedup_vs_off"] = off["cpu_mean_s"] / r["cpu_mean_s"] if off else float("nan")

    order = {"off": 0, "count": 1, "time": 2}
    rows.sort(key=lambda r: (order.get(r["case"], 9), r["case"]))
    keys = list(rows[0])
    out = a.out or os.path.join(a.run_dir, "summary.csv")
    with open(out, "w") as fh:
        fh.write(",".join(keys) + "\n")
        for r in rows:
            fh.write(",".join(f"{r[k]:.6g}" if isinstance(r[k], float) else str(r[k]) for k in keys) + "\n")
    w = max(len(k) for k in keys)
    for k in keys:
        print(k.ljust(w), *[(f"{r[k]:.4g}" if isinstance(r[k], float) else str(r[k])).rjust(10) for r in rows])
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
