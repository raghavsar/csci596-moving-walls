#!/usr/bin/env bash
#----------------------------------------------------------------------
# Regenerate tests/reference/pmd_irecv_{8,16}.out from the UNCHANGED
# Assignment-4 baseline (baseline/pmd_irecv.c).  Input: tests/g2/pmd.in
# (pmd.in with StepAvg=10 so that energies are printed).
#----------------------------------------------------------------------
set -eu
cd "$(dirname "$0")/.."
ROOT=$PWD
MPIRUN=${MPIRUN:-mpirun --oversubscribe}
make -s baseline
mkdir -p tests/reference tests/_work
for P in 8 16; do
  d=tests/_work/ref_$P; rm -rf "$d"; mkdir -p "$d"
  cp tests/g2/pmd.in "$d/"
  out=tests/reference/pmd_irecv_$P.out
  {
    echo "# Reference output of baseline/pmd_irecv.c on $P ranks"
    echo "# generated: $(date -u +%Y-%m-%dT%H:%M:%SZ) on $(uname -sm)"
    echo "# compiler: $(mpicc --version 2>/dev/null | head -1)"
    echo "# mpi: $(mpirun --version 2>/dev/null | head -1)"
    echo "# git: $(git rev-parse --short HEAD 2>/dev/null || echo none)"
    echo "# input (tests/g2/pmd.in): $(tr '\n' ' ' < tests/g2/pmd.in)"
    (cd "$d" && $MPIRUN -n $P "$ROOT/build/pmd_irecv_$P")
  } > "$out"
  echo "wrote $out"
done
