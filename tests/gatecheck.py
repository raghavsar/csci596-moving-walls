#!/usr/bin/env python3
"""Checks used by tests/run_gates.sh (pure Python, no numpy needed).

  gatecheck.py compare A.csv B.csv [--rtol 1e-8]
      max relative difference of ke, pe, te between two runs (same steps).
  gatecheck.py drift A.csv
      energy drift of one run: |slope| of a least-squares line through
      te(t) (per unit time, per atom) and max |te(t) - te(first row)|.
  gatecheck.py drift-compare REF.csv NEW.csv [--factor 2]
      passes if maxdev(NEW) <= factor * maxdev(REF) and
      slope(NEW) <= factor * max(slope(REF), maxdev(REF) / duration).
      The floor maxdev/duration is the smallest slope that the run can
      tell apart from the energy fluctuations: below it, both slopes are
      noise, and comparing two noise values with a factor is meaningless.
"""
import argparse
import csv
import sys


def load(path):
    rows = []
    with open(path) as fh:
        lines = [ln for ln in fh if not ln.startswith("#")]
    for rec in csv.DictReader(lines):
        rows.append(rec)
    if not rows:
        sys.exit(f"{path}: no data rows")
    return rows


def col(rows, name):
    return [float(r[name]) for r in rows]


def drift(rows):
    t = col(rows, "time")
    e = col(rows, "te")
    nn = len(t)
    tm = sum(t) / nn
    em = sum(e) / nn
    sxx = sum((x - tm) ** 2 for x in t)
    sxy = sum((x - tm) * (y - em) for x, y in zip(t, e))
    slope = sxy / sxx if sxx > 0 else 0.0
    maxdev = max(abs(y - e[0]) for y in e)
    return abs(slope), maxdev


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("cmd", choices=["compare", "drift", "drift-compare"])
    ap.add_argument("files", nargs="+")
    ap.add_argument("--rtol", type=float, default=1e-8)
    ap.add_argument("--factor", type=float, default=2.0)
    a = ap.parse_args()

    if a.cmd == "compare":
        ra, rb = load(a.files[0]), load(a.files[1])
        if [r["step"] for r in ra] != [r["step"] for r in rb]:
            print("FAIL steps differ")
            return 1
        worst = 0.0
        for name in ("ke", "pe", "te"):
            for x, y in zip(col(ra, name), col(rb, name)):
                worst = max(worst, abs(x - y) / max(abs(x), abs(y), 1e-300))
        ok = worst <= a.rtol
        print(f"{'PASS' if ok else 'FAIL'} max_rel_diff={worst:.3e} rtol={a.rtol:.0e} rows={len(ra)}")
        return 0 if ok else 1

    if a.cmd == "drift":
        s, m = drift(load(a.files[0]))
        print(f"slope={s:.3e} maxdev={m:.3e}")
        return 0

    rrows = load(a.files[0])
    ref, new = drift(rrows), drift(load(a.files[1]))
    t = col(rrows, "time")
    floor = ref[1] / (t[-1] - t[0]) if t[-1] > t[0] else 0.0
    ok = new[0] <= a.factor * max(ref[0], floor) and new[1] <= a.factor * ref[1]
    print(f"{'PASS' if ok else 'FAIL'} slope {new[0]:.3e} vs ref {ref[0]:.3e} "
          f"(noise floor {floor:.1e}); maxdev {new[1]:.3e} vs ref {ref[1]:.3e}; factor {a.factor:g}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
