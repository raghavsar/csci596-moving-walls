# Moving Walls: Dynamic Load Balancing for Parallel Molecular Dynamics

**Question: when does moving the domain walls pay off?**

> **Status (Nov 29, 2026, v0.3):** the walls move, and all five validation gates pass
> ([docs/VALIDATION.md](docs/VALIDATION.md)). The first result below comes from a laptop (8 MPI ranks);
> the experiments on USC's CARC cluster come next.

## Project in one minute

**The problem.** The parallel MD code from class cuts the box into equal slices, one per processor.
Start with a hot, dense block of atoms in the middle quarter of an empty box: with 8 slices, only the
middle 2 contain atoms. Those 2 do all the work while the other 6 wait.

**The fix.** Let the walls between slices move. Every 50 steps the processors count where the atoms are,
slide the walls so that each slice holds an equal share, and hand over the atoms that changed owner. As
the block spreads, the walls follow it:

![Wall positions over time on top of the atom density](media/walls_p8.png)

*Atom density along x (darker = more atoms) as the block expands; black-and-white lines are the 7 walls
between the 8 slices. Left: fixed walls. Middle: walls balance the atom count. Right: walls balance the
measured force-computation time.*

**First result** (8 ranks, 9,216 atoms, 10,000 steps, 3 trials each;
[`results/v0.3/slab_p8/summary.csv`](results/v0.3/slab_p8/summary.csv)):

![Load imbalance over time](media/imbalance_p8.png)

| | Walls fixed | Walls balance atom count | Walls balance force time |
|---|---|---|---|
| Busiest rank's atoms ÷ average, at the start | 3.90 | 1.00 | 1.24 |
| Busiest rank's force time ÷ average, run average | 2.33 | 1.21 | 1.07 |
| Run time (s), mean ± std of 3 | 18.56 ± 0.19 | 10.46 ± 0.14 | 9.62 ± 0.13 |
| Speedup over fixed walls | 1 | 1.78× | 1.93× |
| Time spent moving walls (s, all 201 moves) | 0 | 0.021 | 0.022 |

Moving the walls costs about 0.2 % of the run and makes it 1.8 to 1.9 times faster. **Caveat:** this
laptop has 4 fast and 6 slower cores, and the 8 ranks are not pinned to cores. Balancing on measured time
also compensates for a rank that lands on a slower core, so the gap between "count" and "time" here mixes
two effects. The CARC runs, on identical cores, will separate them.

## The problem in one paragraph

The parallel molecular-dynamics code from CSCI 596 (`pmd.c`) splits the periodic simulation box into
equal sub-boxes, one per MPI rank. That is ideal when atoms are spread evenly, but real simulations are
not even: material expands into vacuum, droplets condense, cracks open. Because every rank must finish
its force computation before the next time step can begin, the rank holding the most atoms sets the pace
and every other rank waits. This project replaces the fixed, equal partition with **rigid but movable
partition planes ("walls")** that slide every *K* steps so that each rank carries an equal share of the
work, and measures when that is worth its cost.

## Showcase system

A hot, dense Lennard-Jones slab expanding into vacuum (a toy model of laser ablation) in a periodic box.
The slab starts centered and fills a fraction *f* of the box along *x*. The load starts concentrated on a
few ranks and spreads out as the slab expands.

## Hypotheses

| | Hypothesis |
|---|---|
| **H1** | Without load balancing, parallel efficiency is capped by the imbalance (e.g. *f* = 1/4 with 8 strips along *x*: only 2 ranks have work, so efficiency ≤ ~25 %). |
| **H2** | Balancing by atom count is not enough: atoms in dense regions have more neighbors and cost more, so balancing on *measured force time* should beat balancing on atom count. |
| **H3** | The rebalancing interval *K* has a sweet spot: too often wastes time on collectives and migration, too rarely lets the imbalance drift back. |
| **H4** | When the density is already uniform (*f* = 1), load balancing should cost very little; we measure exactly how little. |

## Planned method

1. **Global geometry.** A global box and run-time rank grid (`vproc`) replace the per-processor unit-cell
   count of `pmd.c`.
2. **Tensor-product walls.** Each axis *a* has a sorted wall array `wall[a][0..P_a]` that every rank holds;
   rank `vid` owns `[wall[a][vid[a]], wall[a][vid[a]+1])` on every axis. The six face neighbors never
   change; only the widths do, so `pmd.c`'s communication pattern survives intact.
3. **Shift vectors with unequal widths.** Sending to the high-side neighbor subtracts *my* width; sending
   to the low-side neighbor adds *that neighbor's* width (including the periodic wrap).
4. **Rebalancer (every *K* steps).** Histogram the per-atom cost on a fine 1-D grid along each axis
   (one `MPI_Allreduce`), place new walls at the equal-share points of the cumulative load (minimum width
   ≥ the cutoff, optional damping), shift local coordinates and migrate atoms until every atom is inside
   its owner's walls.
5. **Load metrics.** (i) atom count; (ii) measured `compute_accel` time per rank, converted to a cost per atom.

## Planned figures

- Hero animation: atoms colored by owner rank, walls sliding with the expanding front, λ(t) alongside.
- Imbalance λ = max/avg force time vs. time: LB off vs. count-based vs. time-based.
- Time to solution vs. rebalancing interval *K* (H3).
- Overhead at uniform density, *f* = 1 (H4).
- Strong scaling, *P* = 4 … 64, LB off vs. best LB setting.
- *x*-only walls vs. walls on all three axes.

## Repository layout

```
baseline/   Assignment-4 pmd_irecv.c, pmd.h, pmd.in -- unchanged (reference for gate G2)
src/        mwmd.c (MD core, derived from pmd.c), geom.c (walls), io.c (input/CSV)
inputs/     input decks
tests/      validation gates (make test), stored reference outputs
slurm/      CARC Discovery job scripts
scripts/    analysis and plotting
results/    versioned raw data: results/<tag>/ (CSV + exact input + job script + git hash)
docs/       DESIGN.md, ITERATIONS.md, PRESENTATION.md
media/      figures and animations
```

## Build

```bash
make            # build/mwmd
make test       # validation gates
mpirun -n 16 build/mwmd tests/g2/mwmd16.in
```

## Credits

Solo project by **Raghav Sarmukaddam** (MS CS, USC). The MD core is derived from `pmd.c` by
**Prof. Aiichiro Nakano** (CSCI 596, USC) via the author's Assignment-4 asynchronous-message version.
Developed with AI assistance (Claude); all results are generated by the code and data in this repository.
