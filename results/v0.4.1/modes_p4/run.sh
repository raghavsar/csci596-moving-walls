#!/usr/bin/env bash
# H2 on the laptop with fewer mixed cores: 4 ranks (the machine has 4 performance cores),
# 4 strips along x, f = 1/4, LB off vs atom count vs force time, K = 50, 3 trials.
set -eu
D=results/v0.4.1/modes_p4
make -s mwmd
for t in 1 2 3; do
  for m in off count time; do
    bash scripts/run_case.sh $D/${m}_t$t 4 inputs/slab_local.in vproc=4,1,1 lb_mode=$m
  done
done
python3 scripts/summarize.py $D
