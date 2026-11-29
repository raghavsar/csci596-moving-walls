#!/usr/bin/env python3
"""Wall jitter per case (reads only from results/).

    python3 scripts/wall_jitter.py results/v0.4.5/smooth

For every <case>_t<n>/out.csv: the mean absolute second difference of each
interior x-wall over consecutive CSV records, |w[k+1] - 2 w[k] + w[k-1]|,
averaged over walls and records (LJ length units). A wall that follows the
expanding slab smoothly scores near 0; a zig-zagging wall scores high.
Prints mean ± std over trials and writes RUN_DIR/jitter.csv.
"""
import os
import re
import statistics as st
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mwstyle  # noqa: E402


def jitter(path):
    _, cols = mwstyle.load_csv(path)
    ws = [cols[k] for k in cols if re.fullmatch(r"wx\d+", k)]
    vals = [abs(w[i + 1] - 2 * w[i] + w[i - 1]) for w in ws for i in range(1, len(w) - 1)]
    return st.mean(vals) if vals else 0.0


def main():
    d = sys.argv[1]
    cases = {}
    for name in sorted(os.listdir(d)):
        m = re.fullmatch(r"(.+)_t\d+", name)
        f = os.path.join(d, name, "out.csv")
        if m and os.path.isfile(f):
            cases.setdefault(m.group(1), []).append(jitter(f))
    out = os.path.join(d, "jitter.csv")
    with open(out, "w") as fh:
        fh.write("case,trials,jitter_mean,jitter_std\n")
        for c, v in cases.items():
            sd = st.stdev(v) if len(v) > 1 else 0.0
            fh.write(f"{c},{len(v)},{st.mean(v):.6g},{sd:.6g}\n")
            print(f"{c:20s} jitter {st.mean(v):.4f} ± {sd:.4f} (n={len(v)})")
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
