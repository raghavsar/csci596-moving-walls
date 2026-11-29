#!/usr/bin/env bash
#----------------------------------------------------------------------
# Local sweeps on one machine (the CARC versions are in slurm/).
#   bash scripts/sweep_local.sh interval OUTDIR [MODE]   # H3: K sweep + off
#   bash scripts/sweep_local.sh damping  OUTDIR          # time metric, alpha 1 vs 0.5
# 3 trials, trials outermost so slow drift of the machine hits every case.
#----------------------------------------------------------------------
set -eu
cd "$(dirname "$0")/.."
WHAT=$1; D=$2; MODE=${3:-count}
IN=inputs/slab_local.in
make -s mwmd
mkdir -p "$D"; cp "$0" "$D/"
for t in 1 2 3; do
  case $WHAT in
    interval)
      bash scripts/run_case.sh "$D/off_t$t" 8 $IN
      for K in 10 25 50 100 250 1000; do
        bash scripts/run_case.sh "$D/K${K}_t$t" 8 $IN lb_mode=$MODE lb_every=$K
      done ;;
    damping)
      bash scripts/run_case.sh "$D/time_a1_t$t" 8 $IN lb_mode=time lb_alpha=1
      bash scripts/run_case.sh "$D/time_a0.5_t$t" 8 $IN lb_mode=time lb_alpha=0.5
      bash scripts/run_case.sh "$D/count_a0.5_t$t" 8 $IN lb_mode=count lb_alpha=0.5 ;;
    *) echo "unknown sweep $WHAT"; exit 1 ;;
  esac
done
python3 scripts/summarize.py "$D"
