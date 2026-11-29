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
