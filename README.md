# Moving Walls: Dynamic Load Balancing for Parallel Molecular Dynamics

**Question: when does moving the domain walls pay off?**

![Atoms colored by owner rank: fixed walls (left) vs. moving walls (right)](media/hero.gif)

*A hot, dense slab of atoms expands into empty space on 8 MPI ranks. Neighboring ranks alternate blue and
orange; black lines are the walls between them. Left: the walls are fixed, so a few ranks hold most of the
atoms. Right: the walls move every 50 steps so that every rank holds the same number. The bar shows the
busiest rank's atom count divided by the average (1 = perfectly balanced).*

> **Final submission (Dec 10, 2026, v1.0):** walls move on one or all three axes, balancing either atom
> count or measured time; all validation gates pass on a laptop and on USC's CARC cluster, and
> experiments E1–E6 ran on CARC with up to 64 ranks. Open questions are listed under
> [Limitations](#7-limitations-and-future-work).

## 1. Project Overview

**The problem.** The parallel MD code from class cuts the box into equal slices, one per processor.
Start with a hot, dense block of atoms in the middle quarter of an empty box: with 8 slices, only the
middle 2 contain atoms. Those 2 do all the work while the other 6 wait.

**The fix.** Let the walls between slices move. Every 50 steps the processors count where the atoms are,
slide the walls so that each slice holds an equal share, and hand over the atoms that changed owner. As
the block spreads, the walls follow it (middle and right panels):

![Wall positions over time on top of the atom density](media/walls_p8.png)

*Atom density along x (darker = more atoms) as the block expands; black-and-white lines are the 7 walls
between the 8 slices. Left: fixed walls. Middle: walls balance the atom count. Right: walls balance the
measured force-computation time.*

**Main result (CARC cluster, identical cores):** on 16 processors, moving walls make the run **2.7 to 2.9
times faster**; on 64 processors they keep **69 %** parallel efficiency where fixed walls fall to **21 %**.
Moving the walls costs about 0.1 % of the run time. The payoff grows with how bunched up the atoms are
(details in [Results](#3-results)).

## 2. Abstract

**Problem.** Parallel molecular dynamics (MD) divides space among processors. The simplest and most
common choice, also used by the course code `pmd.c`, gives every processor an equal box. Many interesting
simulations are not uniform: material expands into vacuum, droplets condense, cracks open. Every time
step ends with all processors waiting for the busiest one, so a few crowded boxes slow down the whole
run. A simple remedy, suggested among the CSCI 596 project ideas, is to keep the boxes' layout but let
their walls move ("movable but rigid partition boundaries"). What is not obvious is *when* this pays off:
which load to balance (atom count or measured time), how often to move the walls, and what it costs when
nothing is imbalanced.

**Finding.** On CARC (AMD EPYC 7513, 3 trials per case), a hot slab filling a quarter of the box on 16
ranks runs in 73.5 s with fixed walls, 27.6 s with walls that balance atom count and 24.9 s with walls
that balance measured time; the 81 wall moves cost 0.035 s. The payoff follows the imbalance that fixed
walls leave: 4.4× when the atoms start in 1/8 of the box, 3.4× at 1/4, 2.0× at 1/2, and no loss
(1.0–1.1×) when they fill it. From 8 to 64 ranks, fixed walls stay near 21–24 % parallel efficiency;
moving walls keep 69–87 %. Measured time beats atom count by up to about 10 %, because atoms in dense
regions cost more. Moving the walls every 10 to 250 steps works equally well; every 1000 steps is too slow.

**So what.** Moving walls pay off whenever the fixed slices give the busiest processor clearly more than
its share, roughly in proportion to that excess, and cost nothing measurable when they do not. The one
limit is room: every slice must stay at least one cutoff wide, so x-only walls cannot share a thin slab
among many processors; moving walls on all three axes remove that limit (2.3× faster at 64 ranks). The
change is about 300 lines in the course code's decomposition (`src/geom.c`, `src/balance.c`) and keeps
its neighbor-to-neighbor communication.

## 3. Results

All numbers in this section come from USC CARC Discovery (one CPU model, ranks pinned to cores,
hardware in the box at the end of this section). Earlier laptop results are kept
[below](#earlier-laptop-results); they agree in every direction.

### Hypotheses at a glance

| | Hypothesis | Result (CARC) |
|---|---|---|
| **H1** | Without load balancing, efficiency is capped by the imbalance (*f* = 1/4: the busiest rank starts with 4× the average). | **Confirmed.** Fixed walls: 21–24 % efficiency from 8 to 64 ranks; moving walls: 69–87 % (E5). |
| **H2** | Measured time beats atom count, because dense atoms cost more. | **Confirmed.** 16 ranks: 24.92 ± 0.03 s vs. 27.57 ± 0.11 s, force-time imbalance 1.03 vs. 1.15 (E2); time ≥ count at every slab width (E4). |
| **H3** | The rebalancing interval K has a sweet spot. | **Half confirmed.** K = 10 to 250 are equal within noise (14.08–14.13 s); K = 1000 is 20 % slower. Moving too often never hurts here: 201 moves cost 0.043 s (E3). |
| **H4** | At uniform density (*f* = 1), balancing costs very little. | **Confirmed.** Atom-count walls 49.92 ± 0.07 s vs. fixed 49.87 ± 0.23 s; 31 moves cost 0.014 s (E4). |

### When does it pay off? Slab width (E4, H1, H4)

The short version first. Each row is one test on 16 processors: the sketch shows where the atoms start,
and the two bars are the run times with fixed and with moving walls.

![Run time with fixed vs. moving walls for each starting layout of the atoms](media/fraction_bars_p16.png)

The same runs as speedups, for both ways of moving the walls (balancing the atom count or the measured
time):

![Speedup over fixed walls vs. slab fraction](media/fraction_p16.png)

16 ranks (16 strips along x), 128 × 24 × 24 unit cells, 1500 steps, walls move every 50 steps. The atoms
start in a fraction *f* of the box, so the atom count grows with *f*.

| Slab fraction *f* (atoms) | 1/8 (36,864) | 1/4 (73,728) | 1/2 (147,456) | 1, uniform (294,912) |
|---|---|---|---|---|
| Busiest rank's atoms ÷ average at the start, fixed walls | 7.81 | 4.01 | 2.00 | 1.00 |
| Walls fixed: run time (s), mean ± std of 3 | 28.03 ± 0.09 | 39.20 ± 0.07 | 44.84 ± 2.69 | 49.87 ± 0.23 |
| Walls balance atom count: run time (s) | 6.45 ± 0.02 | 12.21 ± 0.08 | 25.14 ± 1.51 | 49.92 ± 0.07 |
| Walls balance force time: run time (s) | 6.42 ± 0.02 | 11.46 ± 0.21 | 22.78 ± 1.33 | 45.98 ± 0.19 |
| Speedup over fixed walls (count / time) | 4.34× / 4.37× | 3.21× / 3.42× | 1.78× / 1.97× | 1.00× / 1.08× |

Source: [`results/v0.5/e4_fraction_p16/fraction.csv`](results/v0.5/e4_fraction_p16/fraction.csv) and the
`summary.csv` in each `f*/` folder. The speedup follows the imbalance that fixed walls leave behind. At
*f* = 1/8 it stays below that imbalance for a reason we can predict: the slab is 27.4σ wide, and 16 strips
at least 2.5σ (one cutoff) wide cannot all fit inside it, so the busiest strip must start with at least
16 / (27.4 / 2.5) ≈ 1.46 times the average; measured: 1.47. At *f* = 1 the atoms are already even, so atom
counting changes nothing, while measured time still gains 8 %: with equal atom counts the force time was
uneven by 11 % (likely uneven core speed on the shared nodes; see [Limitations](#7-limitations-and-future-work)).

### Imbalance over time, 16 ranks (E2, H2)

![Load imbalance over time, 16 ranks](media/imbalance_p16.png)

![Wall positions over time, 16 ranks](media/walls_p16.png)

*f* = 1/4, 73,728 atoms, 4000 steps, walls move every 50 steps.

| | Walls fixed | Walls balance atom count | Walls balance force time |
|---|---|---|---|
| Busiest rank's atoms ÷ average, at the start | 4.01 | 1.00 | 1.35 |
| Busiest rank's force time ÷ average, run average | 3.20 | 1.15 | 1.03 |
| Run time (s), mean ± std of 3 | 73.47 ± 1.23 | 27.57 ± 0.11 | 24.92 ± 0.03 |
| Speedup over fixed walls | 1 | 2.66× | 2.95× |
| Time spent moving walls (s, all 81 moves) | 0 | 0.035 | 0.035 |

Source: [`results/v0.5/e2_modes_p16/summary.csv`](results/v0.5/e2_modes_p16/summary.csv). Equal atom
counts still leave the force time 15 % uneven: atoms inside the dense slab have more neighbors and cost
more. Balancing measured time gives the dense ranks slightly fewer atoms (1.35 at the start) and evens out
the time instead, which makes the run 10 % faster. On these identical, pinned cores the difference is far
larger than the trial-to-trial spread, so H2 holds without the laptop's mixed-core caveat.

### Strong scaling up to 64 ranks (E5, H1)

![Speedup and parallel efficiency, fixed vs. moving walls, up to 64 ranks](media/scaling_p64.png)

*f* = 1/4, 73,728 atoms, 500 steps, walls balance force time every 50 steps. P ≤ 16 are strips along x;
P = 32 and 64 use 16 × 2 × 1 and 16 × 2 × 2 grids with walls on all axes; 16 ranks per node.

| Ranks P | 1 | 4 | 8 | 16 | 32 | 64 |
|---|---|---|---|---|---|---|
| Walls fixed: run time (s), mean ± std of 3 | 48.053 ± 0.049 | 24.941 ± 0.025 | 24.860 ± 0.010 | 13.650 ± 0.022 | 6.967 ± 0.012 | 3.649 ± 0.066 |
| Walls fixed: parallel efficiency | 100 % | 48 % | 24 % | 22 % | 22 % | 21 % |
| Walls balance force time: run time (s) | 48.053 ± 0.049 | 12.729 ± 0.003 | 6.920 ± 0.004 | 3.657 ± 0.002 | 1.925 ± 0.001 | 1.082 ± 0.002 |
| Walls balance force time: parallel efficiency | 100 % | 94 % | 87 % | 82 % | 78 % | 69 % |

Source: [`results/v0.5/e5_scaling/scaling.csv`](results/v0.5/e5_scaling/scaling.csv) (speedup S =
T(1)/T(P) and efficiency S/P, as defined in class; P = 1 is the serial run). With fixed walls the busiest
rank always holds about 4× its share, so efficiency settles near 1/4, and going from 4 to 8 ranks buys
nothing (24.94 s → 24.86 s): the 4 new ranks start with no atoms. Moving walls reach 44× speedup on 64
ranks against 13× with fixed walls; what remains is communication, which grows as each rank's share
shrinks.

### Walls on one axis or three? (E6)

64 ranks, *f* = 1/4, 73,728 atoms, 2000 steps, walls balance atom count. With 64 strips along x the
minimum width bites: at most 54.7σ / 2.5σ ≈ 21.9 strips fit inside the slab, so the busiest strip must
start with at least 64 / 21.9 ≈ 2.92 times the average. A 4 × 4 × 4 grid needs only 4 cuts along x.

| 64 ranks | 64 strips along x | 4 × 4 × 4 grid, walls on all axes |
|---|---|---|
| Busiest rank's atoms ÷ average at the start, fixed walls | 4.02 | 2.06 |
| Same, moving walls (minimum-width bound for strips: 2.92) | 2.96 | 1.02 |
| Same, averaged over the run, moving walls | 2.51 | 1.04 |
| Walls fixed: run time (s), mean ± std of 3 | 12.24 ± 0.01 | 6.54 ± 0.04 |
| Walls move: run time (s) | 9.08 ± 0.003 | 3.89 ± 0.02 |
| Speedup from moving the walls | 1.35× | 1.68× |

Source: [`results/v0.5/e6_axes_p64/summary.csv`](results/v0.5/e6_axes_p64/summary.csv). The measured 2.96
matches the bound. Moving walls on all three axes run 2.3 times faster than moving x-only walls
(9.08 s → 3.89 s).

### How often should the walls move? (E3, H3)

![Run time vs. rebalancing interval, 16 ranks](media/interval_p16.png)

16 ranks, *f* = 1/4, 73,728 atoms, 2000 steps, walls balance atom count.

| K (steps) | off | 10 | 25 | 50 | 100 | 250 | 1000 |
|---|---|---|---|---|---|---|---|
| Run time (s), mean ± std of 3 | 43.45 ± 0.53 | 14.13 ± 0.17 | 14.08 ± 0.13 | 14.10 ± 0.14 | 14.13 ± 0.09 | 14.09 ± 0.27 | 16.87 ± 0.13 |
| Busiest rank's atoms ÷ average, run average | 3.35 | 1.00 | 1.00 | 1.00 | 1.00 | 1.14 | 1.60 |
| Wall moves | 0 | 201 | 81 | 41 | 21 | 9 | 3 |
| Time spent moving walls (s) | 0 | 0.043 | 0.028 | 0.022 | 0.020 | 0.018 | 0.019 |

Source: [`results/v0.5/e3_interval_p16_count/summary.csv`](results/v0.5/e3_interval_p16_count/summary.csv).
A wall move costs about 0.2 ms here, so even moving every 10 steps costs 0.3 % of the run: the "too
often" side of a sweet spot does not appear at this size. Waiting 1000 steps lets the slab outrun the
walls (imbalance 1.60 on average).

<details>
<summary>Hardware and timing protocol</summary>

* **CARC runs (v0.5):** USC CARC Discovery, partition `main`, AMD EPYC 7513 (2 × 32 cores per node,
  `--constraint=epyc-7513`), 16 ranks per node (`--ntasks-per-node=16`; nodes not reserved, so other
  jobs may share them),
  GCC 13.3.0 `-O2`, Open MPI 5.0.5, `mpirun --bind-to core`. Job logs (with `lscpu`) are stored next to
  each experiment's results.
* **Laptop runs (v0.3, v0.4):** Apple M5 (4 performance + 6 efficiency cores, 16 GB), macOS, Apple clang
  17.0.0 `-O2`, Open MPI 5.0.11 (conda-forge), `mpirun --oversubscribe`, ranks not pinned.
* **Timed quantity:** `cpu` = wall-clock time of the MD loop (all steps after setup) on rank 0, from the
  CSV footer; the setup, including the initial balance, is excluded but reported as `total_s`.
* **Trials:** 3 per case, cases interleaved within each trial so that slow drift of the machine affects
  every case alike; tables give mean ± sample standard deviation.
* **Record:** every run directory holds the exact input, command line, git commit and host description
  (`input.in`, `cmd.txt`, `git.txt`, `host.txt`) next to its CSV output.

</details>

### Earlier laptop results

<details>
<summary>8 ranks on a laptop (v0.3–v0.4.3): imbalance, metric, scaling, uniform density, axes, interval, damping</summary>

These came first and point the same way as the CARC results. The laptop has 4 fast and 6 slower cores
and macOS does not pin ranks, so its times mix core speed with load.

**Imbalance over time, 8 ranks, *f* = 1/4** ([`results/v0.3/slab_p8/summary.csv`](results/v0.3/slab_p8/summary.csv))

![Load imbalance over time, 8 ranks](media/imbalance_p8.png)

| | Walls fixed | Walls balance atom count | Walls balance force time |
|---|---|---|---|
| Busiest rank's atoms ÷ average, at the start | 3.90 | 1.00 | 1.24 |
| Busiest rank's force time ÷ average, run average | 2.33 | 1.21 | 1.07 |
| Run time (s), mean ± std of 3 | 18.56 ± 0.19 | 10.46 ± 0.14 | 9.62 ± 0.13 |
| Speedup over fixed walls | 1 | 1.78× | 1.93× |
| Time spent moving walls (s, all 201 moves) | 0 | 0.021 | 0.022 |

**Atom count or measured time, 4 ranks** ([`results/v0.4.1/modes_p4/summary.csv`](results/v0.4.1/modes_p4/summary.csv)):
18.40 ± 0.61 s fixed, 12.28 ± 0.27 s atom count, 11.63 ± 0.12 s force time; force-time imbalance 1.65,
1.11 and 1.02.

**Strong scaling, 1 to 8 ranks** ([`results/v0.4.1/scaling_local/scaling.csv`](results/v0.4.1/scaling_local/scaling.csv))

![Speedup and parallel efficiency on the laptop](media/scaling_local.png)

| Ranks P | 1 | 2 | 4 | 8 |
|---|---|---|---|---|
| Walls fixed: run time (s), mean ± std of 3 | 43.37 ± 0.18 | 23.06 ± 0.85 | 18.61 ± 0.49 | 18.45 ± 0.49 |
| Walls fixed: parallel efficiency | 100 % | 94 % | 58 % | 29 % |
| Walls balance atom count: run time (s) | 43.37 ± 0.18 | 22.25 ± 0.37 | 12.31 ± 0.33 | 10.46 ± 0.27 |
| Walls balance atom count: parallel efficiency | 100 % | 97 % | 88 % | 52 % |

**Uniform density, 8 ranks, 36,864 atoms** ([`results/v0.4.2/uniform_p8/summary.csv`](results/v0.4.2/uniform_p8/summary.csv)):
31.12 ± 2.22 s fixed, 30.34 ± 1.56 s atom count, 30.73 ± 1.99 s force time; 101 wall moves cost
0.013–0.015 s (0.05 %).

**x-only vs. 3-axis walls, 16 ranks** ([`results/v0.4.3/axes_p16/summary.csv`](results/v0.4.3/axes_p16/summary.csv), 1 trial, imbalance only):
busiest rank's atoms ÷ average at the start with moving walls 1.47 (16 × 1 × 1; minimum-width bound 1.46)
vs. 1.02 (4 × 2 × 2).

**Rebalancing interval, 8 ranks** ([`results/v0.4/interval_p8/summary.csv`](results/v0.4/interval_p8/summary.csv))

![Run time vs. rebalancing interval, laptop](media/interval_p8.png)

| K (steps) | off | 10 | 25 | 50 | 100 | 250 | 1000 |
|---|---|---|---|---|---|---|---|
| Run time (s), mean ± std of 3 | 18.97 ± 0.53 | 10.42 ± 0.25 | 10.51 ± 0.81 | 10.18 ± 0.18 | 10.91 ± 1.22 | 10.80 ± 1.10 | 11.99 ± 0.70 |

**Damping** ([`results/v0.4/damping_p8/summary.csv`](results/v0.4/damping_p8/summary.csv)): moving each
wall only half way to its target (`lb_alpha 0.5`) made no measurable difference (10.11 ± 1.23 s without,
9.98 ± 0.82 s with, force time), so damping stays off by default.

</details>

## 4. Method

![How the walls move](media/method.png)

* **Global box, run-time rank grid.** The box is set in global unit cells; `vproc` is read from the
  input, so one executable runs on any rank grid.
* **Tensor-product walls.** Each axis has a sorted list of wall positions shared by all ranks; rank
  (i, j, k) owns the box between walls i and i+1 on *x*, j and j+1 on *y*, k and k+1 on *z*. Neighbors never
  change, only widths do, so `pmd.c`'s halo exchange and atom migration are reused unchanged.
* **Shift vectors with unequal widths.** An atom sent to the high-side neighbor has its coordinate shifted
  by *my* width; one sent to the low-side neighbor by *that neighbor's* width (also across the periodic
  boundary).
* **Rebalancing every K steps.** Histogram of the per-atom cost along each balanced axis (one
  `MPI_Allreduce`), new walls at the equal-share points of the cumulative cost, minimum width = cutoff
  (2.5σ, tested against 2 × cutoff), optional damping, then shift and migrate until every atom is inside
  its owner's walls.
* **Load metrics.** Atom count, or each rank's measured force-computation time divided by its atom count.

All design decisions and every deviation from `pmd_irecv.c` are in [docs/DESIGN.md](docs/DESIGN.md).

## 5. Validation

Every batch is merged only when all five gates pass ([docs/VALIDATION.md](docs/VALIDATION.md),
[docs/ITERATIONS.md](docs/ITERATIONS.md)); `make test` runs them all.

| Gate | Checks | Laptop (v0.4) | CARC (v0.5, E1) |
|---|---|---|---|
| G1 | builds with `-Wall -Wextra -Werror` | 0 warnings (clang 17) | 0 warnings (GCC 13.3) |
| G2 | same energies as the unchanged course code at 8 and 16 ranks | 100/100 printed lines identical | 100/100 identical |
| G3 | no atom lost or misplaced; energy drift with moving walls ≤ 2 × fixed | count and ownership checked every step; drift equal | same, drift equal |
| G4 | uneven, random and moving walls give the same trajectory as uniform walls | agree to ≤ 1.5e-14 relative | agree to ≤ 1.5e-14 relative |
| G5 | moving walls never slower than fixed walls plus the time spent moving them | 0.49 s vs. limit 0.86 s (x walls) | 0.81 s vs. limit 1.49 s (x walls) |

Numbers from [`results/v0.4/gates/gates.txt`](results/v0.4/gates/gates.txt) and
[`results/v0.5/e1_validate/e1_gates_15228612.md`](results/v0.5/e1_validate/e1_gates_15228612.md).

![Energy conservation with and without moving walls](media/energy.png)

*Total energy per atom relative to its first record, 10,000 steps, 1,728 atoms
([`results/v0.4/validation/`](results/v0.4/validation/)). The three lines are indistinguishable. The rise
during the first 3 time units is the hot, dense start colliding violently with the same time step (it
happens with fixed walls too); after that the energy stays flat.*

## 6. Reproduce

```bash
git clone https://github.com/raghavsar/csci596-moving-walls.git && cd csci596-moving-walls

# build and validate (needs an MPI compiler wrapper `mpicc` and `mpirun`)
make                      # build/mwmd
make test                 # gates G1-G5, ~1-2 minutes on 8 cores

# one run: 8 ranks, slab of 1/4 of the box, walls balancing atom count every 50 steps
mpirun -n 8 build/mwmd inputs/slab_local.in lb_mode=count lb_every=50 csv=out.csv

# CARC experiments (results/v0.5; details and etiquette in slurm/README.md)
sbatch slurm/pilot.sl
sbatch slurm/e1_validate.sl                                 # from a second clone
sbatch slurm/e2_modes.sl
sbatch --export=ALL,STEPS=2000,MODE=count slurm/e3_interval.sl
sbatch slurm/e4_fraction.sl
sbatch --export=ALL,MODE=time,K=50 slurm/e5_scaling.sl
sbatch --export=ALL,MODE=count slurm/e6_axes.sl

# laptop results (each script records input, command, git hash and host;
# hashes recorded before Dec 1, 2026 map to current commits in docs/COMMIT_MAP.md)
bash results/v0.3/slab_p8/run.sh                     # off / count / time, 3 trials
bash scripts/sweep_local.sh interval results/v0.4/interval_p8 count
bash scripts/sweep_local.sh damping  results/v0.4/damping_p8
bash results/v0.4/validation/run.sh                  # energy plot
bash results/v0.4/hero/run.sh                        # animation data (XYZ dumps)

# summaries and figures read only from results/; `make figures` regenerates every figure
python3 scripts/summarize.py results/v0.5/e2_modes_p16
python3 scripts/plot_fraction.py results/v0.5/e4_fraction_p16 -o media/fraction_p16.png --bars media/fraction_bars_p16.png
python3 scripts/plot_scaling.py results/v0.5/e5_scaling -o media/scaling_p64.png
```

Every input key can be overridden on the command line as `key=value`; see `src/io.c` for the list.

## 7. Limitations and future work

* **Shared nodes.** Each CARC job used 16 of a node's 64 cores; other users' jobs on the same node can
  slow some cores. That is the likely reason measured time still helps at uniform density (*f* = 1), but
  it was not tested (whole-node jobs would separate the two).
* **One system size, short scaling runs.** Strong scaling used 73,728 atoms and 500 steps (the slab barely
  expands in that time); weak scaling and larger systems were not run. Each case has 3 trials.
* **Tensor-product walls balance projections.** A cut along *x* balances the load summed over *y* and
  *z*; a load that is not separable (for example a sphere) cannot be balanced box by box. Recursive
  bisection or space-filling curves would be the next step.
* **Minimum width.** Every box must be at least the cutoff wide, so x-only walls cannot pack more than
  (slab width ÷ cutoff) ranks into a thin slab (E4 at *f* = 1/8, E6); walls on all three axes avoid this.
* **The first and last walls are pinned** at 0 and L. A rotating origin would let them move too.
* **Time metric noise.** Timing a rank with few atoms is noisy, which makes those walls jitter (right
  panel of the wall figures). Smoothing the measurement reduced the jitter on the laptop but did not
  speed up the run, so it was not merged ([docs/ITERATIONS.md](docs/ITERATIONS.md)).

## 8. Repository layout

```
baseline/   Assignment-4 pmd_irecv.c, pmd.h, pmd.in, unchanged (reference for gate G2)
src/        mwmd.c (MD core, derived from pmd.c), geom.c (walls, shift vectors, migration),
            balance.c (rebalancer), io.c (input, CSV, XYZ dumps)
inputs/     input decks (laptop and CARC scale)
tests/      validation gates (make test), stored reference outputs
slurm/      CARC Discovery job scripts (pilot, E1-E6)
scripts/    run wrappers, sweeps, analysis and plotting
results/    raw data per version: results/<tag>/ (CSV + exact input + command + git hash + host)
docs/       DESIGN.md, VALIDATION.md, ITERATIONS.md, PRESENTATION.md, COMMIT_MAP.md
media/      figures and animation
```

## 9. Credits and references

**Who did what.** Solo project by **Raghav Sarmukaddam** (MS CS, USC), CSCI 596, Fall 2026.

**Acknowledgments.** The MD core is derived from `pmd.c` by **Prof. Aiichiro Nakano** (CSCI 596, USC), via
the author's Assignment-4 asynchronous-message version (`baseline/`). Computing time on USC's Center for
Advanced Research Computing (CARC) through the course allocation. Developed with AI assistance (Claude);
every number in this README comes from a CSV file under `results/`.

**References**

1. S. Plimpton, "Fast Parallel Algorithms for Short-Range Molecular Dynamics," *J. Comput. Phys.* **117**,
   1–19 (1995). [doi:10.1006/jcph.1995.1039](https://doi.org/10.1006/jcph.1995.1039)
2. A. Nakano and T. Campbell, "An adaptive curvilinear-coordinate approach to dynamic load balancing of
   parallel multiresolution molecular dynamics," *Parallel Computing* **23**, 1461–1478 (1997).
   [PDF](https://www.cacs.usc.edu/files/2020/12/Nakano-LB-ParCo97.pdf)
3. LAMMPS documentation, `balance` command (the `shift` style is the closest relative of these walls).
   <https://docs.lammps.org/balance.html>
4. A. Nakano, CSCI 596: Scientific Computing and Visualization, lecture notes and `pmd.c`, University of
   Southern California, Fall 2026.
