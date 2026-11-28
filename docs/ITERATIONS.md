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

**Gates:** (pending local MPI; see below)

**Decision:** _pending_
