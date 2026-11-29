#!/usr/bin/env bash
# Energy conservation, 10^4 steps on the gate input (tests/g34/slab.in: 1728 atoms, f = 1/2,
# T = 2, grid 4x2x1), LB off vs count (K = 50, x) vs time (K = 50, xyz).
set -eu
D=results/v0.4/validation
make -s mwmd
bash scripts/run_case.sh $D/off   8 tests/g34/slab.in steps=10000 step_avg=50
bash scripts/run_case.sh $D/count 8 tests/g34/slab.in steps=10000 step_avg=50 lb_mode=count lb_every=50
bash scripts/run_case.sh $D/time  8 tests/g34/slab.in steps=10000 step_avg=50 lb_mode=time lb_every=50 lb_axes=xyz
python3 scripts/plot_energy.py $D/off/out.csv $D/count/out.csv $D/time/out.csv -o media/energy.png
