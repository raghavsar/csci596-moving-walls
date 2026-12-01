#!/bin/bash
#SBATCH --nodes=4
#SBATCH --ntasks-per-node=16
#SBATCH --time=00:15:00
#SBATCH --output=e6_%j.out
#SBATCH -A anakano_429
#SBATCH --constraint=epyc-7513    # one CPU model for every experiment (sinfo, Dec 1)
#----------------------------------------------------------------------
# E6: x-only walls (64 strips) vs 3-axis walls (4 x 4 x 4), P = 64, f = 1/4.
# With 64 strips the minimum width (RCUT) stops the x-walls from packing
# into the slab; a 4x4x4 grid needs only 4 x-cuts.
#   sbatch --export=ALL,MODE=count slurm/e6_axes.sl   (STEPS = 2000, ~4 min)
#----------------------------------------------------------------------
set -eu
module load usc
export MPIRUN="mpirun --bind-to core"
STEPS=${STEPS:-2000}; MODE=${MODE:-count}
make -s mwmd
D=results/${TAG:-v0.5}/e6_axes_p64
for t in 1 2 3; do
  bash scripts/run_case.sh $D/x_off_t$t   64 inputs/slab_carc.in steps=$STEPS vproc=64,1,1
  bash scripts/run_case.sh $D/x_${MODE}_t$t 64 inputs/slab_carc.in steps=$STEPS vproc=64,1,1 lb_mode=$MODE
  bash scripts/run_case.sh $D/xyz_off_t$t  64 inputs/slab_carc.in steps=$STEPS vproc=4,4,4
  bash scripts/run_case.sh $D/xyz_${MODE}_t$t 64 inputs/slab_carc.in steps=$STEPS vproc=4,4,4 lb_mode=$MODE lb_axes=xyz
done
cp slurm/e6_axes.sl $D/
