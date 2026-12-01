#!/bin/bash
#SBATCH --nodes=4
#SBATCH --ntasks-per-node=16
#SBATCH --time=00:15:00
#SBATCH --output=e5_%j.out
#SBATCH -A anakano_429
#SBATCH --constraint=epyc-7513    # one CPU model for every experiment (sinfo, Dec 1)
#----------------------------------------------------------------------
# E5: strong scaling, P = 4 ... 64, ~250k atoms (192 x 36 x 36 cells, f = 1/4),
# LB off vs the best setting from E2/E3 (MODE, K), 3 trials.
# 3-axis grids keep every uniform width >= RCUT.
#   sbatch --export=ALL,STEPS=1000,MODE=time,K=50 slurm/e5_scaling.sl
#----------------------------------------------------------------------
set -eu
module load usc
export MPIRUN="mpirun --bind-to core"
STEPS=${STEPS:-1000}; MODE=${MODE:-time}; K=${K:-50}
make -s mwmd
D=results/${TAG:-v0.5}/e5_scaling
GRID=([4]=4,1,1 [8]=8,1,1 [16]=16,1,1 [32]=16,2,1 [64]=16,2,2)
for t in 1 2 3; do
  for P in 4 8 16 32 64; do
    common="steps=$STEPS ucells=192,36,36 vproc=${GRID[$P]}"
    bash scripts/run_case.sh $D/P${P}_off_t$t $P inputs/slab_carc.in $common
    bash scripts/run_case.sh $D/P${P}_${MODE}_t$t $P inputs/slab_carc.in $common lb_mode=$MODE lb_every=$K lb_axes=xyz
  done
done
cp slurm/e5_scaling.sl $D/
