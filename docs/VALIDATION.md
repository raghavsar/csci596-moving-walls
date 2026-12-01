# Validation gates

`make test` (= `bash tests/run_gates.sh`) runs every gate and prints a results table; the exit code is
the number of failed gates. Run a subset with `bash tests/run_gates.sh G2 G4`. On CARC the job script
`slurm/e1_validate.sl` sets `MPIRUN="mpirun --bind-to core"`. Work files go to `tests/_work/`
(git-ignored). Each batch is merged only when all of its gates pass; results per batch are in
[ITERATIONS.md](ITERATIONS.md).

All five gates pass on the laptop (clang 17, Open MPI 5.0.11;
[`results/v0.4/gates/gates.txt`](../results/v0.4/gates/gates.txt)) and on CARC Discovery (GCC 13.3,
Open MPI 5.0.5, AMD EPYC 7513;
[`results/v0.5/e1_validate/e1_gates_15228612.md`](../results/v0.5/e1_validate/e1_gates_15228612.md)).

| Gate | Question | How it is checked | Pass criterion |
|---|---|---|---|
| **G1** | Does it build cleanly? | `make clean`, then `mwmd` and the debug build with `-Wall -Wextra -Werror` | no warnings |
| **G2** | Is the new code the same MD as the course code? | `baseline/pmd_irecv.c` (unchanged) and `mwmd` with `init_mode pmd` on the same input, P = 8 (2×2×2) and P = 16 (2×2×4), 1000 steps | every printed energy line identical |
| **G3** | Are atoms conserved, and is energy conserved as well with balancing as without? | (a) debug build (`-DMWMD_DEBUG`) checks after **every** step that the global atom count is unchanged and every atom lies inside its owner's walls; uniform and jittered walls, 2 × 2000 steps, P = 8. (b) 10⁴-step energy drift with LB off and on (atom count, every 50 steps) | (a) no abort; (b) drift with LB on ≤ 2 × drift with LB off (see below) |
| **G4** | Do arbitrary walls give the same physics? | slab start that does not depend on the decomposition (`init_mode global`); uniform walls (P = 8) vs. random uneven walls (P = 8 along *x*; P = 16 on 4×2×2; P = 16 on 8×2×1 with explicit *x* walls plus random *y* walls) and serial; 100 steps; then 10⁴-step drift, uniform vs. uneven | kinetic, potential and total energy agree to 1e-8 relative; drift within a factor 2 both ways |
| **G5** | Does balancing never cost more than it saves? | slab, P = 8 strips, f = 1/4, 3000 steps, 3 trials each LB off and LB on (atom count, K = 50) | median MD time with LB on ≤ median off + median rebalance time + 5 % of off |

Every CSV record also checks exact atom-count conservation (the run aborts on a mismatch).

## Drift measures

For a run, `tests/gatecheck.py` fits a straight line to the total energy per atom against time (|slope|)
and takes the largest deviation from the first record (max deviation). "Drift A ≤ 2 × drift B" means:

* max deviation(A) ≤ 2 × max deviation(B), and
* slope(A) ≤ 2 × max(slope(B), floor), with floor = max deviation(B) / run duration.

The floor is the smallest slope a run of that length can tell apart from the normal energy fluctuations.
Without it, two slopes that are both pure noise (for example 2e-8 and 7.5e-7, against a floor of 1.2e-5)
would be compared, and the result would be random.
