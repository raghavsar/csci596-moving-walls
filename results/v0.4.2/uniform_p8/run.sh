#!/usr/bin/env bash
# H4 on the laptop: uniform density (slab_frac 1, 36,864 atoms), 8 strips along x, 5000 steps,
# LB off vs atom count vs force time, K = 50, 3 trials. Measures what balancing costs when
# there is nothing to balance.
set -eu
D=results/v0.4.2/uniform_p8
make -s mwmd
for t in 1 2 3; do
  for m in off count time; do
    bash scripts/run_case.sh $D/${m}_t$t 8 inputs/slab_local.in slab_frac=1 steps=5000 lb_mode=$m
  done
done
python3 scripts/summarize.py $D
