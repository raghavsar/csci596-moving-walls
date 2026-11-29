#!/usr/bin/env bash
# Does smoothing the time metric help? Force-time balancing with lb_smooth 0 vs 0.7,
# slab f = 1/4, K = 50, 4 ranks (= performance cores) and 8 ranks, 3 trials.
set -eu
D=results/v0.4.5/smooth
make -s mwmd
for t in 1 2 3; do
  for P in 4 8; do
    bash scripts/run_case.sh $D/p${P}_time_t$t        $P inputs/slab_local.in vproc=$P,1,1 lb_mode=time
    bash scripts/run_case.sh $D/p${P}_timesmooth_t$t  $P inputs/slab_local.in vproc=$P,1,1 lb_mode=time lb_smooth=0.7
  done
done
python3 scripts/summarize.py $D
