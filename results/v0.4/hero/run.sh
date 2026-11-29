#!/usr/bin/env bash
# Hero animation data: slab (inputs/slab_local.in), 8 ranks, LB off and LB count (K = 50),
# XYZ dump every 250 steps (40 frames). Dumps are git-ignored (about 20 MB per run);
# rerun this script, then:  python3 scripts/make_hero.py results/v0.4/hero/off results/v0.4/hero/count -o media/hero.gif
set -eu
D=results/v0.4/hero
make -s mwmd
for m in off count; do
  bash scripts/run_case.sh $D/$m 8 inputs/slab_local.in lb_mode=$m dump_prefix=dump dump_every=250
done
