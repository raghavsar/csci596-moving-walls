# Design notes

This file records every design decision and every deviation from `pmd_irecv.c`, with the reason.

## 1. Global geometry

* **Box.** `ucells nx ny nz` gives the *global* number of FCC unit cells; the box is
  `Lbox[a] = ucells[a] / (density/4)^(1/3)`, the same formula `pmd.c` uses per processor.
  Specifying unit cells (rather than lengths) keeps the lattice commensurate with the periodic
  box along *y* and *z*, so the slab has no defects at the periodic boundary.
* **Run-time rank grid.** `vproc` is read from the input; it must multiply to the MPI size.
  Rank ordering (`vid`) is the same as `pmd.c`.
* **Input format.** One `key value…` per line, `#` comments; any `key=value` command-line
  argument overrides the file, so parameter sweeps need no extra input files.

## 2. Walls

* Every rank holds `wall[a][0..P_a]` (global frame, `wall[a][0]=0`, `wall[a][P_a]=Lbox[a]`) and
  `width[a][0..P_a-1]`. Rank `vid` owns `[wall[a][vid[a]], wall[a][vid[a]+1])` on each axis
  (tensor-product walls). The six face neighbors are fixed; only widths change.
* **Uniform walls use `width = Lbox/P` exactly**, not `wall[k+1]-wall[k]`. For `P` a power of
  two this is bit-identical to `pmd.c`'s `al[]`, which is what lets G2 compare outputs exactly.
  Uneven or moved walls use `width = wall[k+1]-wall[k]`.
* The MD only ever uses widths: a rank's local frame `[0, al)` is linked to its neighbors'
  frames by the shift vectors.

## 3. Shift vectors with unequal widths

`pmd.c` packs `r - sv[ku]` when sending to neighbor `ku`. For a neighbor along axis `a`:

| Direction | New local coordinate | `sv[ku][a]` |
|---|---|---|
| high side | `x' = x - al[a]` (my width) | `+al[a]` |
| low side | `x' = x + width[a][vid-1]` (that neighbor's width) | `-width[a][vid-1]` |

The low-side formula is the same at the periodic wrap: rank 0's low neighbor is rank `P-1`,
whose frame starts at `Lbox - width[P-1]`, and the periodic image adds `Lbox`, so
`x' = x + Lbox - (Lbox - width[P-1]) = x + width[P-1]`. With `vproc[a]==1` both formulas
reduce to `pmd.c`'s `±al`.

**Minimum width.** The halo is `RCUT` thick and copies are not forwarded along the same axis,
so every sub-domain must be at least `RCUT` wide (also needed for `lc >= 1`). Enforced at start-up
and by the rebalancer (`lb_min_width`, default `RCUT`).

**Tested choice: `RCUT`, not `2·RCUT`.** In the Batch 3 slab run (P = 8, f = 1/4) the count-balanced
strips inside the slab are 3.40σ wide (narrowest strip over the whole run,
`results/v0.3/slab_p8/count_t1/out.csv`), i.e. between `RCUT` = 2.5σ and `2·RCUT` = 5σ. A 2000-step run
of the debug build with these walls checks atom count and ownership after every step and passes, and the
10⁴-step energy drift with balancing is the same as without (gate G3). A `2·RCUT` floor would not be
safer, only worse: at the start the 27.4σ-wide slab would span only about 5.5 strip widths, so the
busiest strip would carry at least 1/5.5 of the atoms, an atom-count imbalance of at least
8/5.5 ≈ 1.45.

## 4. Changes inside the MD core (vs. `pmd_irecv.c`)

| Change | Why |
|---|---|
| Dynamic, growable arrays for atoms, `lsb`, `mvque`, `head` and message buffers | An imbalanced start puts most atoms on a few ranks; static `NMAX`-style limits would either overflow or waste memory on every rank. |
| `MPI_Irecv` names its source (`nn[ku^1]`, the opposite neighbor) instead of `MPI_ANY_SOURCE` | Same messages; makes matching explicit and robust if the barrier is ever removed. |
| `bmv()` uses the half-open interval: moves when `x >= al` (was `x > al`) | Ownership must be one consistent half-open interval so that "migrate until clean" terminates. Differs from `pmd.c` only for an atom *exactly* at `al`. |
| Cell indices clamped (residents to `1..lc`, copies to `0..lc+1`) | Guards against round-off placing an atom at `x≈al` in a halo cell. No effect otherwise. |
| `compute_accel()` local work is timed with `MPI_Wtime` (the trailing `MPI_Allreduce` is excluded) | Load metric for the time-based balancer and for λ = max/avg force time. |
| `atom_copy`/`atom_move` accumulate their own communication times | Separates copy, move and rebalance costs in the CSV. |

## 5. Initial conditions

* `init_mode pmd`: `pmd.c`'s `init_conf` verbatim (per-rank lattice, seed `13597+sid`). Only
  valid with uniform walls and `slab_frac 1`; used for G2.
* `init_mode global` (default): FCC sites of a centered slab of `round(f·ucells_x)` unit cells
  (full box along *y*, *z*); each rank keeps the sites inside its walls. Every atom's velocity
  direction comes from a counter-based RNG (splitmix64) keyed by its **global** site index, so the
  initial state is identical for any rank count and any wall positions (needed for G4).
  Speed `sqrt(3T)` and zero total momentum as in `pmd.c`.

## 6. Fixed uneven walls (Batch 2)

* `walls_x a1 a2 …` (likewise `walls_y`, `walls_z`) gives the `P-1` interior walls of an axis.
* `wall_jitter J` (J < 0.5) displaces every uniform wall by a random amount in `[-J, +J)` times
  the uniform width; drawn on rank 0 with `wall_seed` and broadcast. Used by gate G4.
* Every width is validated to be `>= RCUT` at start-up.

## 7. The rebalancer (Batch 3)

Called right **after `atom_move` and before `atom_copy`** on steps that are multiples of
`lb_every` (K). The halo exchange and force computation of that same step then already use the
new partition, so a rebalance costs no extra force evaluation.

1. **Cost per atom.** `count`: 1. `time`: this rank's `compute_accel` time since the last rebalance
   divided by the sum of its atom count over those steps (seconds per atom-step). A rank that had no
   atoms in the window uses the global average.
2. **Histogram.** Each rank bins its atoms' *global* coordinate along every balanced axis on a fine
   grid (`lb_bins`, default 1024) weighted by the cost; **one `MPI_Allreduce` per axis**.
3. **New walls (rank 0, then `MPI_Bcast`).** Interior wall `k` goes where the cumulative load reaches
   `k/P` of the total (linear interpolation inside the bin). Then:
   * **minimum width** `lb_min_width` (default `RCUT`, clamped to `L/P`) by a forward pass
     (push walls up) and a backward pass (pull them down); feasible whenever `P·wmin ≤ L`;
   * **damping**: `wall ← wall_old + α (target − wall_old)`, `lb_alpha` α ∈ (0, 1]; a convex
     combination of two feasible wall sets is feasible, so damping never breaks the minimum width;
   * a final check that every width `≥ RCUT`; otherwise the old walls are kept.

   Walls are computed on rank 0 and broadcast (instead of on every rank from the all-reduced
   histogram) so that every rank holds **bit-identical** walls even if `MPI_Allreduce` were to
   round differently on different ranks.
4. **Apply.** Every rank shifts its local coordinates by `old_lo − new_lo`, recomputes
   `al, lc, rc, sv` (`set_geometry`) and calls `migrate_until_clean`: `atom_move` repeated until an
   `MPI_Allreduce` of the out-of-bounds count is zero. A wall can move past several ranks, and one
   `atom_move` pass moves an atom by at most one rank per axis, so a single pass is not enough. The
   pass count is bounded by `vproc[0]+vproc[1]+vproc[2]+3` (abort beyond, never seen).

`wall[a][0] = 0` and `wall[a][P] = L` stay fixed. For a centered slab the pinned wall starts in vacuum.
Later the two expanding fronts meet across the periodic boundary (around t ≈ 30 in the Batch 3 run,
`media/walls_p8.png`); the dense region is then split between the first and the last slice, which the
equal-share cuts handle like any other region (the atom-count imbalance stays at 1.00). A rotating origin
is a possible extension.

**Tensor product.** The cut along axis *a* balances the load *projected* onto *a*: every slab of ranks
sharing `vid[a]` gets an equal share. Individual boxes are balanced only if the load is separable
(true for the slab: density varies along *x* only).

**Relation to LAMMPS.** The `shift` style of the LAMMPS `balance` command is also a "grid" method that
keeps a logical 3-D processor grid and moves the cutting planes one dimension at a time, keeping
adjacent planes at least a minimum distance apart; its `time` weight style likewise gives every particle
on a processor the same weight derived from that processor's compute time
([LAMMPS `balance` documentation](https://docs.lammps.org/balance.html)). LAMMPS locates the planes by
an iterative recursive multisectioning (up to `Niter` iterations, stopping at `stopthresh`); here each
plane is placed in one shot from a fine all-reduced histogram.

**Initial balance.** With `lb_initial 1` (default) the walls are count-balanced once before step 1
(no timings exist yet). The time spent is included in `t_rebal_total` but, like the rest of the
set-up, not in the MD-loop time `cpu`; the CSV footer also reports the whole-program time `total_s`.

## 8. Instrumentation

* **CSV** (`csv`, rank 0, every `step_avg` steps): energies at full precision; force time max/avg over
  ranks; copy, move and rebalance time (max over ranks); `lambda = max/avg force time`,
  `lambda_atoms = max/avg atom count`; max/min atom count; cumulative rebalances and migration passes;
  interior walls. Parameters are written as `#` comment lines at the top and a timing summary at the end.
  Exact atom-count conservation is checked on every record.
* **Per-rank CSV** (`rank_csv`): atom count, force time and box of every rank.
* **x-density profile** (`profile_csv`): atoms per bin along *x*; for the wall kymograph.
* **XYZ dumps** (`dump_every`, `dump_prefix`): extended XYZ in global coordinates with the owner rank
  as a per-atom property and the walls in the comment line (OVITO/ASE readable).

## 9. Walls on all three axes (Batch 4)

`lb_axes xyz` balances every axis with more than one rank, one after the other, in the same call: each
axis gets its own cost histogram and one `MPI_Allreduce`, then its walls move, local coordinates shift,
and atoms migrate before the next axis is processed. Because the walls are a tensor product, the cut on
axis *a* balances the load projected onto *a*; a single box is balanced only when the load is separable.
For the slab (density varies along *x* only) the *y* and *z* walls stay close to uniform and the *x* walls
do the work, so 3-axis walls matter when *x* alone runs out of room: with many strips along *x*, the
minimum width stops the walls from packing into the slab (16 strips in a 41σ box: imbalance 2.00 → 1.66
at most, `tests/_work` stress case in gate G3); a 4×4×4 grid needs only 4 cuts along *x* (experiment E6).

Gate coverage added in this batch: the debug build (count and ownership after every step) with the
minimum-width clamp active, 3-axis walls with the time metric, and 3-axis walls with damping (G3); moving
walls reproduce the fixed-wall trajectory to 1e-8 for x-only count, 3-axis time and 3-axis damped count
balancing (G4); and the speed gate on a 4×2×1 grid with 3-axis walls (G5).
