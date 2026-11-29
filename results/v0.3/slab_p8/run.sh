#!/usr/bin/env bash
# Batch 3 first result (local machine): hot slab, f = 1/4, P = 8 strips along x,
# LB off vs atom-count vs force-time balancing, K = 50, 3 trials each, 10^4 steps.
# Run from the repository root:  bash results/v0.3/slab_p8/run.sh
set -eu
D=results/v0.3/slab_p8
make -s mwmd
for t in 1 2 3; do
  for m in off count time; do
    bash scripts/run_case.sh "$D/${m}_t$t" 8 inputs/slab_local.in lb_mode=$m
  done
done
