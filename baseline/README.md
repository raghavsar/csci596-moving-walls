# Baseline (reference for gate G2)

`pmd_irecv.c`, `pmd.h` and `pmd.in` are copied **unchanged** from the author's CSCI 596
Assignment 4 (`csci596-as04/`). `pmd_irecv.c` is the asynchronous-message version
(MPI_Irecv → MPI_Send → MPI_Wait) of `pmd.c` by Prof. Aiichiro Nakano.

Integrity: `shasum -a 256 -c SHA256SUMS`.

`pmd.h` hard-codes `vproc = {2,2,4}` (16 ranks). `make baseline` builds that file as-is
(`build/pmd_irecv_16`) and an 8-rank variant from a generated copy of `pmd.h` with
`vproc = {2,2,2}` (`build/pmd_irecv_8`); the files in this folder are never edited.
The reference outputs in `tests/reference/` use `tests/g2/pmd.in`, which is this `pmd.in`
with `StepAvg = 10` so that energies are printed.
