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
