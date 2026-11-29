#!/usr/bin/env bash
#----------------------------------------------------------------------
# Run one mwmd case and keep everything needed to reproduce it.
#   scripts/run_case.sh OUTDIR NP INPUT [key=value ...]
# OUTDIR receives: input.in (copy), cmd.txt (exact command), git.txt
# (commit + number of uncommitted files), host.txt (CPU, OS, MPI),
# out.txt (stdout), out.csv, profile.csv, ranks.csv.
# Environment: MPIRUN (default "mpirun --oversubscribe"; on CARC "srun").
#----------------------------------------------------------------------
set -eu
OUT=$1; NP=$2; IN=$3; shift 3
ROOT=$(cd "$(dirname "$0")/.." && pwd)
MPIRUN=${MPIRUN:-mpirun --oversubscribe}
mkdir -p "$OUT"
cp "$IN" "$OUT/input.in"
ARGS=(csv=out.csv profile_csv=profile.csv rank_csv=ranks.csv "$@")
echo "$MPIRUN -n $NP build/mwmd input.in ${ARGS[*]}" > "$OUT/cmd.txt"
{ git -C "$ROOT" rev-parse HEAD; echo "uncommitted_files_outside_results $(git -C "$ROOT" status --porcelain -- . ':!results' | wc -l | tr -d ' ')"; } > "$OUT/git.txt"
{
  echo "date $(date -u +%Y-%m-%dT%H:%M:%SZ)"
  uname -a
  sysctl -n machdep.cpu.brand_string 2>/dev/null || grep -m1 'model name' /proc/cpuinfo || true
  echo "SLURM_JOB_ID=${SLURM_JOB_ID:-none} SLURM_NODELIST=${SLURM_NODELIST:-none}"
  mpirun --version 2>&1 | head -1 || true
} > "$OUT/host.txt"
(cd "$OUT" && $MPIRUN -n "$NP" "$ROOT/build/mwmd" input.in "${ARGS[@]}" > out.txt 2>&1)
echo "done: $OUT ($(grep 'CPU & COMT' "$OUT/out.txt"))"
