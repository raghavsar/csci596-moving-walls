# Iteration log

Every batch ends in a tested, tagged state. A batch is merged into `main` only when its gates pass.
Entry format: what changed · gate results · key numbers vs. previous best · decision.

## v0.0: Batch 0, setup and baseline (Nov 28, 2026)

**What changed**
- Repository skeleton (`src/ inputs/ slurm/ scripts/ tests/ results/ docs/ media/`).
- `baseline/`: Assignment-4 `pmd_irecv.c`, `pmd.h`, `pmd.in` copied unchanged
  (SHA-256 recorded in `baseline/SHA256SUMS`).
- Makefile targets `baseline`, `mwmd`, `debug`, `test`; gate runner `tests/run_gates.sh`;
  reference generator `tests/make_reference.sh`.
- README skeleton, `docs/PRESENTATION.md` placeholder.

**Environment (local):** Apple M5 (10 cores), macOS, Apple clang 17.0.0, Open MPI 5.0.11
(conda-forge, installed in a private workspace environment; `OMPI_CC=clang`).

**Gates**

| Check | Result |
|---|---|
| Baseline `pmd_irecv.c` builds unchanged (16 ranks, `vproc {2,2,4}`) and with `vproc {2,2,2}` (8 ranks) | PASS |
| Reference outputs, 1000 steps, 1728 atoms: `tests/reference/pmd_irecv_{8,16}.out` | written |

**Key numbers:** total energy per atom drifts from −3.821662 to −3.821329 over 1000 steps on 16 ranks
(`tests/reference/pmd_irecv_16.out`).

**Decision:** tagged v0.0.

## v0.1: Batch 1, global geometry (Nov 28, 2026)

**What changed**
- `src/mwmd.c`: MD core derived from `pmd_irecv.c`, with a global box (`ucells`), the rank grid
  `vproc` read at run time, growable arrays and named-source `MPI_Irecv`.
- `src/geom.c`: wall arrays `wall[a][0..P_a]` (uniform in this batch), per-rank `al/lc/rc`, shift
  vectors from unequal widths (DESIGN.md §3).
- `src/io.c`: key-value input with command-line overrides; CSV output.
- `init_mode pmd` (pmd's lattice and seeds, for G2) and `init_mode global` (decomposition-independent
  slab start).

**Gates**

| Gate | Result | Detail |
|---|---|---|
| G1 | PASS | `mwmd` and `mwmd_debug` build with `-Wall -Wextra -Werror`, 0 warnings |
| G2 | PASS | vs. unchanged `pmd_irecv.c`: P = 8, 100/100 energy lines identical; P = 16, 100/100 identical (1000 steps, 1728 atoms) |

**Decision:** merged, tagged v0.1 (first attempt).

## v0.2: Batch 2, fixed uneven walls (Nov 28, 2026)

**What changed**
- `walls_x/y/z` (explicit interior walls) and `wall_jitter` (random uneven walls, broadcast from rank 0).
- Gates G3 (atom conservation, ownership, energy drift) and G4 (uneven walls reproduce uniform walls).

**Gates**

| Gate | Result | Detail |
|---|---|---|
| G1 | PASS | 0 warnings with `-Wall -Wextra -Werror` |
| G2 | PASS | 100/100 energy lines identical to `pmd_irecv.c` at P = 8 and 16 |
| G3 | PASS | debug build checks atom count and ownership every step (2 × 2000 steps, P = 8, uniform and jittered walls); LB-off drift over 10^4 steps: slope 7.5e-07, max deviation 5.8e-04 (energy per atom) |
| G4 | PASS | jittered (P = 8), jittered 3D (P = 16, 4×2×2), explicit + jittered (P = 16, 8×2×1) and serial runs match uniform walls to ≤ 1.5e-14 relative over 100 steps; 10^4-step drift same as uniform (max deviation 5.74e-04 vs 5.77e-04) |

**Fix attempts:** 1 (test bugs, not code bugs): the 8×2×1 case listed 8 interior walls instead of 7,
and the drift comparison divided two slopes that were both below the run's noise floor
(max deviation / duration = 1.2e-05). The comparison now uses that floor (`tests/gatecheck.py`).

**Decision:** merged, tagged v0.2.

## v0.3: Batch 3, dynamic x-walls (Nov 29, 2026)

**What changed**
- `src/balance.c`: rebalancer every K steps (cost histogram, one `MPI_Allreduce` per axis, equal-share
  cuts, minimum width, damping, shift + migrate until clean). Metrics: atom count and measured force time.
- CSV instrumentation, x-density profile, per-rank CSV, XYZ dumps.
- Gate G5; `scripts/summarize.py`, `plot_imbalance.py`, `plot_walls.py`; README "Project in one minute";
  spoken script in `docs/PRESENTATION.md`; `docs/VALIDATION.md`.

**Gates** (source unchanged since the gate run)

| Gate | Result | Detail |
|---|---|---|
| G1 | PASS | 0 warnings with `-Wall -Wextra -Werror` |
| G2 | PASS | 100/100 energy lines identical to `pmd_irecv.c` at P = 8 and 16 |
| G3 | PASS | debug count + ownership checks pass; 10⁴-step drift LB on (count, K = 50): slope 4.3e-07, max deviation 5.77e-04 vs. LB off 7.5e-07, 5.77e-04 |
| G4 | PASS | unchanged from v0.2 (≤ 1.5e-14 relative) |
| G5 | PASS | median MD time LB on 0.501 s ≤ limit 0.797 s (LB off 0.756 s, rebalance 0.003 s) |

**Key numbers** (`results/v0.3/slab_p8/summary.csv`; laptop, 8 ranks, 9,216 atoms, 10⁴ steps, K = 50,
3 trials): run time 18.56 ± 0.19 s (off), 10.46 ± 0.14 s (count, 1.78×), 9.62 ± 0.13 s (time, 1.93×).
Atom-count imbalance at the first record 3.90 (off) vs. 1.00 (count). Force-time imbalance averaged over
the run 2.33 (off), 1.21 (count), 1.07 (time). All 201 rebalances together took 0.021 s.

**Caveat:** 4 performance + 6 efficiency cores, ranks not pinned; the time metric also corrects for slow
cores, so count vs. time is not yet a clean test of H2 (CARC, Batch 5).

**Decision:** merged, tagged v0.3 (first attempt).

## v0.4: Batch 4, 3-axis walls, time metric, damping (Nov 29, 2026)

**What changed**
- Gates extended: debug runs with moving walls (minimum-width clamp at 16 strips, 3-axis time metric,
  3-axis damped count), moving walls reproduce the fixed-wall trajectory (x count, xyz time, xyz damped),
  speed gate on a 4×2×1 grid with 3-axis walls.
- Fix: the initial balance is never damped (with `lb_alpha 0.5` damped runs started at imbalance 1.39).
- Local sweeps (`scripts/sweep_local.sh`): rebalancing interval K and damping; energy-conservation runs;
  hero animation, method diagram; README restructured into the final layout; CARC scripts for E1–E6.

**Gates** (after the fix; numbers in `results/v0.4/gates/gates.txt`)

| Gate | Result | Detail |
|---|---|---|
| G1 | PASS | 0 warnings with `-Wall -Wextra -Werror` |
| G2 | PASS | 100/100 energy lines identical to `pmd_irecv.c` at P = 8 and 16 |
| G3 | PASS | debug count + ownership every step, including the 3 moving-wall cases; drift LB on vs. off: max deviation 5.77e-04 vs. 5.77e-04 |
| G4 | PASS | 7 wall layouts (3 of them moving, 2 on all three axes) match uniform walls to ≤ 1.5e-14 relative |
| G5 | PASS | x walls 0.49 s ≤ limit 0.86 s; xyz walls (4×2×1) 0.39 s ≤ limit 0.56 s |

**Key numbers** (laptop, 8 ranks, 3 trials):
- K sweep (`results/v0.4/interval_p8/summary.csv`): off 18.97 ± 0.53 s; K = 10, 25, 50, 100, 250:
  10.18–10.91 s (overlapping error bars); K = 1000: 11.99 ± 0.70 s, average atom imbalance 1.37 vs. 1.00.
  1001 wall moves cost 0.055 s. Run before the damping fix, which does not affect undamped runs.
- Damping (`results/v0.4/damping_p8/summary.csv`): time α = 1 10.11 ± 1.23 s, time α = 0.5
  9.98 ± 0.82 s, count α = 0.5 10.53 ± 0.49 s: no measurable effect; default stays α = 1.

**Fix attempts:** 1 (initial damping), gates re-run and passed.

**Decision:** merged, tagged v0.4.

## v0.4.1: improvement cycle, scaling and metric evidence (Nov 29, 2026)

**What changed:** no source change. Local strong scaling (P = 1, 2, 4, 8; `scripts/plot_scaling.py`),
a 4-rank comparison of the two metrics (4 = number of performance cores), README results sections for H1
and H2, Slurm fixes, fresh-clone test.

**Gates:** source identical to v0.4; a fresh clone of v0.4 built and passed G1–G5 (`make test`), and the
README's reproduce commands ran.

**Key numbers**
- Scaling (`results/v0.4.1/scaling_local/scaling.csv`): T(1) = 43.37 ± 0.18 s. Fixed walls: efficiency
  94 %, 58 %, 29 % at P = 2, 4, 8 (P = 4 → 8 gains nothing: 18.61 → 18.45 s). Atom-count walls: 97 %,
  88 %, 52 %.
- Metrics at P = 4 (`results/v0.4.1/modes_p4/summary.csv`): off 18.40 ± 0.61 s, count 12.28 ± 0.27 s,
  time 11.63 ± 0.12 s; force-time imbalance 1.65 / 1.11 / 1.02.

**Decision:** merged, tagged v0.4.1.

## v0.4.2: improvement cycle, overhead at uniform density (Nov 29, 2026)

**What changed:** no source change. Uniform-density runs (H4) and README section; presentation notes
point at the hero animation.

**Gates:** source identical to v0.4 (G1–G5 PASS, fresh clone).

**Key numbers** (`results/v0.4.2/uniform_p8/summary.csv`; f = 1, 36,864 atoms, 8 ranks, 5000 steps,
3 trials): off 31.12 ± 2.22 s, count 30.34 ± 1.56 s, time 30.73 ± 1.99 s; 101 rebalances cost
0.013 s (count) and 0.015 s (time) in total.

**Decision:** merged, tagged v0.4.2.

## v0.4.3: improvement cycle, x-only vs 3-axis walls preview (Nov 29, 2026)

**What changed:** no source change. 16-rank imbalance comparison of x-only and 3-axis walls (E6 preview;
oversubscribed, so times are not reported).

**Key numbers** (`results/v0.4.3/axes_p16/summary.csv`): atom-count imbalance at the first record with
moving walls 1.47 (16 × 1 × 1; minimum-width bound 1.46) vs. 1.02 (4 × 2 × 2); averaged over 3000 steps
1.09 for both.

**Decision:** merged, tagged v0.4.3.

## v0.4.4: polish (Nov 29, 2026)

No source change. `make figures` regenerates every figure from `results/` (re-rendered
`media/interval_p8.png` without the "best K" label, which over-stated a difference inside the noise);
README wording fixes.

**Decision:** merged, tagged v0.4.4.

## v0.4.5 attempt: smoothing the time metric (Nov 29, 2026): NOT merged

**Idea:** with the time metric the walls of ranks holding few atoms zig-zag (jitter 1.95σ vs. 0.09σ with
atom count, `scripts/wall_jitter.py` on `results/v0.3/slab_p8`). Option `lb_smooth β` averages each
rank's cost estimate over rebalance windows (exponential, weight β on the previous estimate).

**Gates:** G1–G5 PASS with the change (off by default).

**Result** (branch `batch-4-5-smooth-time`, `results/v0.4.5/smooth/`, β = 0.7, K = 50, 3 trials): at 8 ranks
jitter fell from 1.84 ± 0.77 to 0.49 ± 0.13, at 4 ranks 0.87 ± 0.28 vs. 0.74 ± 0.85 (inconclusive). Run
time showed no gain (8 ranks: 10.21 and 9.49 s without, 10.26, 9.45 and 12.67 s with smoothing). Two trials stalled on
the machine (962 s and 105 s instead of about 10–13 s; one of them is the unchanged code path), so the
timing means in that summary are not usable.

**Decision:** not merged; no run-time benefit shown. Retry on CARC (identical cores, no stalls) if time
allows.

## Housekeeping: commit messages rewritten (Dec 1, 2026)

Every commit message was rewritten to drop an automatic co-author line (and one cherry-pick note was put
back on its own line). File contents did not change: every branch and tag has the same file tree as
before. Commit IDs did change; `docs/COMMIT_MAP.md` maps the IDs in earlier run records to the current
commits.

## v0.5: Batch 5, CARC experiments E1–E6 (Dec 1, 2026)

**Setup:** CARC Discovery, `main`, AMD EPYC 7513 (`--constraint=epyc-7513`), 16 ranks per node,
GCC 13.3.0, Open MPI 5.0.5, `mpirun --bind-to core`; 3 trials per case. The pilot (16 ranks, 1000 steps:
28.45 s fixed vs. 8.52 s atom count) sized every job under 15 minutes; E5 was moved from a 250k-atom
system (estimated 44 minutes) to the E2 system at 500 steps plus a serial reference. Never more than
4 nodes at once.

**Gates:** G1–G5 PASS on CARC (E1, `results/v0.5/e1_validate/`) and on the laptop.

**Key numbers** (`results/v0.5/*/summary.csv`, `fraction.csv`, `scaling.csv`):
* E2 (16 ranks, *f* = 1/4, 4000 steps): 73.47 ± 1.23 s fixed, 27.57 ± 0.11 s atom count, 24.92 ± 0.03 s
  force time; H2 confirmed on identical cores.
* E3: K = 10–250 equal (14.08–14.13 s), K = 1000 16.87 s.
* E4: speedup 4.3–4.4× at *f* = 1/8, 3.2–3.4× at 1/4, 1.8–2.0× at 1/2, 1.00–1.08× at 1 (H4).
* E5: efficiency at 64 ranks 21 % fixed vs. 69 % force time (H1).
* E6: 64 ranks, x-only walls stop at the minimum-width bound (2.96 vs. 2.92 predicted); 4 × 4 × 4 walls
  1.02; 3.89 s vs. 9.08 s.

**Process note:** the first E1 submission was cancelled before it started: G1 runs `make clean` and would
have deleted `build/mwmd` under E2 and E3 running from the same folder. E1 now runs from a second clone
(slurm/README.md).

**Decision:** merged, tagged v0.5.

## v1.0: final submission (Dec 10, 2026)

* After v0.5: the presentation script follows the course outline (problem, methods, expected results); a
  plain-language run-time figure (`media/fraction_bars_p16.png`, `plot_fraction.py --bars`, same E4 runs)
  sits before the E4 speedup plot; section 1 is renamed "Project Overview"; the README status says final.
* No simulation code, inputs or results changed since v0.5, so its gate results (G1–G5 PASS on CARC and
  the laptop) still apply.
* Not done: the longer runs mentioned in the Dec 2 talk. The short scaling runs are listed under
  Limitations.

**Decision:** tagged v1.0.
