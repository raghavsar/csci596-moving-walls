# Moving Walls: Dynamic Load Balancing for Parallel Molecular Dynamics

**Question: when does moving the domain walls pay off?**

![Atoms colored by owner rank: fixed walls (left) vs. moving walls (right)](media/hero.gif)

*A hot, dense slab of atoms expands into empty space on 8 MPI ranks. Neighboring ranks alternate blue and
orange; black lines are the walls between them. Left: the walls are fixed, so a few ranks hold most of the
atoms. Right: the walls move every 50 steps so that every rank holds the same number. The bar shows the
busiest rank's atom count divided by the average (1 = perfectly balanced).*

> **Status (Nov 29, 2026, v0.4.3):** walls move on one or all three axes, balancing either atom count or
> measured time, and all validation gates pass. Results so far come from a laptop (1 to 16 ranks). The
> experiments on USC's CARC cluster come next ([slurm/](slurm/)).

## 1. Project in one minute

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

**First result:** with moving walls the run finishes **1.8 to 1.9 times faster**, and moving them costs
about 0.2 % of the run time (details in [Results](#3-results)).

## 2. Abstract

**Problem.** Parallel molecular dynamics (MD) divides space among processors. The simplest and most
common choice, also used by the course code `pmd.c`, gives every processor an equal box. Many interesting
simulations are not uniform: material expands into vacuum, droplets condense, cracks open. Every time
step ends with all processors waiting for the busiest one, so a few crowded boxes slow down the whole
run. A simple remedy, suggested among the CSCI 596 project ideas, is to keep the boxes' layout but let
their walls move ("movable but rigid partition boundaries"). What is not obvious is *when* this pays off: which load to balance (atom count or measured
time), how often to move the walls, and what it costs when nothing is imbalanced.

**Finding (laptop, preliminary).** For a hot slab filling a quarter of the box on 8 ranks, moving walls
cut the run time from 18.6 s to 10.5 s (atom count) or 9.6 s (measured time), with 201 wall moves costing
0.02 s in total; parallel efficiency at 8 ranks rises from 29 % to 52 %. Moving the walls every 10 to 250
steps works equally well within the noise; every 1000 steps is too slow to follow the expanding slab.

**So what.** A change of about 300 lines to the course code's decomposition (`src/geom.c`,
`src/balance.c`) recovers much of the lost speed, without changing its neighbor-to-neighbor
communication. The CARC experiments test whether this holds on identical cores, at larger scale and for
every slab width.

## 3. Results

### Hypotheses at a glance

| | Hypothesis | Status |
|---|---|---|
| **H1** | Without load balancing, efficiency is capped by the imbalance (*f* = 1/4 on 8 strips: only 2 ranks have work at the start, so ≤ 25 % then). | Laptop: 29 % efficiency at 8 ranks with fixed walls, 52 % with moving walls. CARC E4, E5 for larger P. |
| **H2** | Measured time beats atom count, because dense atoms cost more. | Laptop, 4 ranks: force-time imbalance 1.11 (count) vs. 1.02 (time); 12.28 s vs. 11.63 s. CARC E2 for identical cores. |
| **H3** | The interval K has a sweet spot. | Laptop: flat from K = 10 to 250, worse at 1000; the "too often" side is not visible at 9,216 atoms. CARC E3. |
| **H4** | At uniform density (*f* = 1), balancing costs very little. | Laptop: 101 wall moves take 0.013–0.015 s of a 30 s run (0.05 %); run times equal within noise. CARC E4. |

### Imbalance over time (8 ranks, slab fraction *f* = 1/4)

![Load imbalance over time](media/imbalance_p8.png)

| | Walls fixed | Walls balance atom count | Walls balance force time |
|---|---|---|---|
| Busiest rank's atoms ÷ average, at the start | 3.90 | 1.00 | 1.24 |
| Busiest rank's force time ÷ average, run average | 2.33 | 1.21 | 1.07 |
| Run time (s), mean ± std of 3 | 18.56 ± 0.19 | 10.46 ± 0.14 | 9.62 ± 0.13 |
| Speedup over fixed walls | 1 | 1.78× | 1.93× |
| Time spent moving walls (s, all 201 moves) | 0 | 0.021 | 0.022 |

Source: [`results/v0.3/slab_p8/summary.csv`](results/v0.3/slab_p8/summary.csv). Balancing on atom count
makes the counts equal but leaves the force time uneven (1.21): atoms inside the dense slab have more
neighbors and cost more. Balancing on measured time evens out the time instead (1.07). **Caveat:** this
laptop has 4 fast and 6 slower cores and the ranks are not pinned, so the time metric also corrects for a
rank that lands on a slow core. The CARC runs, on identical cores, will separate the two effects (H2).

### Atom count or measured time? (H2)

To reduce the mixed-core effect, the same comparison with 4 ranks (the laptop has 4 fast cores):

| 4 ranks | Walls fixed | Walls balance atom count | Walls balance force time |
|---|---|---|---|
| Run time (s), mean ± std of 3 | 18.40 ± 0.61 | 12.28 ± 0.27 | 11.63 ± 0.12 |
| Busiest rank's force time ÷ average, run average | 1.65 | 1.11 | 1.02 |
| Speedup over fixed walls | 1 | 1.50× | 1.58× |

Source: [`results/v0.4.1/modes_p4/summary.csv`](results/v0.4.1/modes_p4/summary.csv). Equal atom counts
still leave an 11 % force-time imbalance, because atoms in the dense slab have more neighbors; balancing
on measured time removes most of it and is about 5 % faster. macOS does not let a program pin ranks to
cores, so CARC (E2) remains the clean test.

### Strong scaling (H1)

![Speedup and parallel efficiency, fixed vs. moving walls](media/scaling_local.png)

| Ranks P | 1 | 2 | 4 | 8 |
|---|---|---|---|---|
| Walls fixed: run time (s), mean ± std of 3 | 43.37 ± 0.18 | 23.06 ± 0.85 | 18.61 ± 0.49 | 18.45 ± 0.49 |
| Walls fixed: parallel efficiency | 100 % | 94 % | 58 % | 29 % |
| Walls balance atom count: run time (s) | 43.37 ± 0.18 | 22.25 ± 0.37 | 12.31 ± 0.33 | 10.46 ± 0.27 |
| Walls balance atom count: parallel efficiency | 100 % | 97 % | 88 % | 52 % |

Source: [`results/v0.4.1/scaling_local/scaling.csv`](results/v0.4.1/scaling_local/scaling.csv)
(speedup S = T(1)/T(P) and efficiency S/P, as defined in class). With fixed walls, going from 4 to 8 ranks
buys nothing (18.61 s → 18.45 s): the 4 new ranks start with no atoms. With 2 ranks the single wall
already cuts the centered slab in half, so both versions are balanced. Part of the drop at 8 ranks with
moving walls comes from the laptop: it has only 4 fast cores.

### What does it cost when nothing is imbalanced? (H4)

Uniform density (the "slab" fills the whole box, 36,864 atoms), 8 ranks, 5000 steps:

| | Walls fixed | Walls balance atom count | Walls balance force time |
|---|---|---|---|
| Run time (s), mean ± std of 3 | 31.12 ± 2.22 | 30.34 ± 1.56 | 30.73 ± 1.99 |
| Time spent moving walls (s, all 101 moves) | 0 | 0.013 | 0.015 |

Source: [`results/v0.4.2/uniform_p8/summary.csv`](results/v0.4.2/uniform_p8/summary.csv). The walls cost
about 0.05 % of the run, far below the laptop's run-to-run noise (about 7 %).

### Walls on one axis or three? (E6 preview)

With 16 ranks the x-only walls run into the minimum width: 16 strips at least 2.5σ wide cannot all fit
inside the 27.4σ slab, so the busiest strip must hold at least 16 / (27.4 / 2.5) ≈ 1.46 times the average.
A 4 × 2 × 2 grid needs only 4 cuts along x.

| 16 ranks, atom-count balancing | x-only walls (16 × 1 × 1) | Walls on all axes (4 × 2 × 2) |
|---|---|---|
| Busiest rank's atoms ÷ average, at the start (fixed walls) | 3.99 | 2.08 |
| Busiest rank's atoms ÷ average, at the start (moving walls) | 1.47 | 1.02 |
| Same, averaged over 3000 steps (moving walls) | 1.09 | 1.09 |

Source: [`results/v0.4.3/axes_p16/summary.csv`](results/v0.4.3/axes_p16/summary.csv) (1 trial; 16 ranks
on 10 cores, so only the imbalance is reported, not times). The measured 1.47 matches the minimum-width
bound. Once the slab has expanded, x-only walls have room again and both layouts balance equally well.

### How often should the walls move? (H3)

![Run time vs. rebalancing interval](media/interval_p8.png)

| K (steps) | off | 10 | 25 | 50 | 100 | 250 | 1000 |
|---|---|---|---|---|---|---|---|
| Run time (s), mean ± std of 3 | 18.97 ± 0.53 | 10.42 ± 0.25 | 10.51 ± 0.81 | 10.18 ± 0.18 | 10.91 ± 1.22 | 10.80 ± 1.10 | 11.99 ± 0.70 |
| Busiest rank's atoms ÷ average, run average | 2.09 | 1.00 | 1.00 | 1.00 | 1.00 | 1.08 | 1.37 |
| Time spent moving walls (s) | 0 | 0.055 | 0.036 | 0.018 | 0.016 | 0.011 | 0.010 |

Source: [`results/v0.4/interval_p8/summary.csv`](results/v0.4/interval_p8/summary.csv) (atom-count
balancing, 8 ranks). Moving the walls is so cheap here (even 1001 moves take 0.055 s) that the "too
often" side of the sweet spot does not show up at this size; the "too rarely" side does at K = 1000.

### Damping

Damping moves each wall only part of the way to its new target (`lb_alpha` < 1), to smooth out jumps.

| | Force time, no damping | Force time, α = 0.5 | Atom count, α = 0.5 |
|---|---|---|---|
| Run time (s), mean ± std of 3 | 10.11 ± 1.23 | 9.98 ± 0.82 | 10.53 ± 0.49 |
| Busiest rank's force time ÷ average, run average | 1.06 | 1.09 | 1.19 |

Source: [`results/v0.4/damping_p8/summary.csv`](results/v0.4/damping_p8/summary.csv). No measurable
difference on the laptop, so damping stays off by default (`lb_alpha 1`).

<details>
<summary>Hardware and timing protocol</summary>

* **Laptop runs (v0.3, v0.4):** Apple M5 (4 performance + 6 efficiency cores, 16 GB), macOS, Apple clang
  17.0.0 `-O2`, Open MPI 5.0.11 (conda-forge), `mpirun --oversubscribe -n 8`, ranks not pinned.
* **Timed quantity:** `cpu` = wall-clock time of the MD loop (all steps after setup) on rank 0, from the
  CSV footer; the setup, including the initial balance, is excluded but reported as `total_s`.
* **Trials:** 3 per case, cases interleaved within each trial so that slow drift of the machine affects
  every case alike; tables give mean ± sample standard deviation.
* **Record:** every run directory holds the exact input, command line, git commit and host description
  (`input.in`, `cmd.txt`, `git.txt`, `host.txt`) next to its CSV output.
* **CARC runs (planned):** one CPU model pinned with `--constraint`, recorded with `lscpu`.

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

| Gate | Checks | Latest result |
|---|---|---|
| G1 | builds with `-Wall -Wextra -Werror` | 0 warnings |
| G2 | same energies as the unchanged course code at 8 and 16 ranks | 100/100 printed lines identical |
| G3 | no atom lost or misplaced; energy drift with moving walls ≤ 2 × fixed | count and ownership checked every step; drift equal |
| G4 | uneven, random and moving walls give the same trajectory as uniform walls | agree to ≤ 1.5e-14 relative |
| G5 | moving walls never slower than fixed walls plus the time spent moving them | 0.49 s vs. limit 0.86 s (x walls) |

Numbers from [`results/v0.4/gates/gates.txt`](results/v0.4/gates/gates.txt) (recomputed from the gate CSVs stored next to it).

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

# the results in this README (each script records input, command, git hash and host;
# hashes recorded before Dec 1, 2026 map to current commits in docs/COMMIT_MAP.md)
bash results/v0.3/slab_p8/run.sh                     # off / count / time, 3 trials
bash scripts/sweep_local.sh interval results/v0.4/interval_p8 count
bash scripts/sweep_local.sh damping  results/v0.4/damping_p8
bash results/v0.4/validation/run.sh                  # energy plot
bash results/v0.4/hero/run.sh                        # animation data (XYZ dumps)

# figures (read only from results/); `make figures` regenerates all of them
python3 scripts/summarize.py results/v0.3/slab_p8
python3 scripts/plot_imbalance.py results/v0.3/slab_p8/{off,count,time}_t1/out.csv -o media/imbalance_p8.png
python3 scripts/plot_walls.py results/v0.3/slab_p8/{off,count,time}_t1 -o media/walls_p8.png
python3 scripts/plot_interval.py results/v0.4/interval_p8 -o media/interval_p8.png
python3 scripts/make_hero.py results/v0.4/hero/off results/v0.4/hero/count -o media/hero.gif
```

Every input key can be overridden on the command line as `key=value`; see `src/io.c` for the list. CARC
job scripts and the submission order are in [slurm/README.md](slurm/README.md).

## 7. Limitations and future work

* **Laptop only so far.** Mixed fast and slow cores blur the comparison of the two metrics; CARC runs
  will use one CPU model.
* **Tensor-product walls balance projections.** A cut along *x* balances the load summed over *y* and
  *z*; a load that is not separable (for example a sphere) cannot be balanced box by box. Recursive
  bisection or space-filling curves would be the next step.
* **Minimum width.** Every box must be at least the cutoff wide, so x-only walls cannot pack more than
  (slab width ÷ cutoff) ranks into a thin slab; walls on all three axes (experiment E6) avoid this.
* **The first and last walls are pinned** at 0 and L. A rotating origin would let them move too.
* **Time metric noise.** Timing a rank with few atoms is noisy, which makes those walls jitter (right
  panel of the wall figure).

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
docs/       DESIGN.md, VALIDATION.md, ITERATIONS.md, PRESENTATION.md
media/      figures and animation
```

## 9. Credits and references

**Who did what.** Solo project by **Raghav Sarmukaddam** (MS CS, USC), CSCI 596, Fall 2026.

**Acknowledgments.** The MD core is derived from `pmd.c` by **Prof. Aiichiro Nakano** (CSCI 596, USC), via
the author's Assignment-4 asynchronous-message version (`baseline/`). Developed with AI assistance
(Claude); every number in this README comes from a CSV file under `results/`.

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
