#!/usr/bin/env bash
# Local strong scaling (H1 preview): slab f = 1/4, 9,216 atoms, 10^4 steps, strips along x,
# P = 1, 2, 4, 8; LB off vs atom count (K = 50); 3 trials, trials outermost.
# Laptop caveat: 4 performance + 6 efficiency cores, ranks not pinned.
set -eu
D=results/v0.4.1/scaling_local
make -s mwmd
for t in 1 2 3; do
  bash scripts/run_case.sh $D/P1_off_t$t 1 inputs/slab_local.in vproc=1,1,1
  for P in 2 4 8; do
    bash scripts/run_case.sh $D/P${P}_off_t$t   $P inputs/slab_local.in vproc=$P,1,1
    bash scripts/run_case.sh $D/P${P}_count_t$t $P inputs/slab_local.in vproc=$P,1,1 lb_mode=count
  done
done
python3 scripts/summarize.py $D
