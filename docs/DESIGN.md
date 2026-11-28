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
and by the rebalancer (`lb_min_width`, default `RCUT`; see Batch 3 for the tested choice).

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
