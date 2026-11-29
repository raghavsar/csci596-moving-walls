#!/usr/bin/env bash
# E6 preview on the laptop (imbalance only; 16 ranks on 10 cores, so times are NOT meaningful):
# x-only walls (16 strips) vs walls on all three axes (4 x 2 x 2), slab f = 1/4, atom count, K = 50,
# 3000 steps, 1 trial. Compares the atom-count imbalance, which does not depend on timing.
set -eu
D=results/v0.4.3/axes_p16
make -s mwmd
bash scripts/run_case.sh $D/x_off_t1     16 inputs/slab_local.in vproc=16,1,1 steps=3000
bash scripts/run_case.sh $D/x_count_t1   16 inputs/slab_local.in vproc=16,1,1 steps=3000 lb_mode=count
bash scripts/run_case.sh $D/xyz_off_t1   16 inputs/slab_local.in vproc=4,2,2 steps=3000
bash scripts/run_case.sh $D/xyz_count_t1 16 inputs/slab_local.in vproc=4,2,2 steps=3000 lb_mode=count lb_axes=xyz
python3 scripts/summarize.py $D
