#!/bin/bash
#SBATCH --nodes=4
#SBATCH --ntasks-per-node=16
#SBATCH --time=00:15:00
#SBATCH --output=e5_%j.out
#SBATCH -A anakano_429
#SBATCH --constraint=epyc-7513    # one CPU model for every experiment (sinfo, Dec 1)
#----------------------------------------------------------------------
# E5 (H1): strong scaling, P = 1, 4 ... 64, the E2 system (73,728 atoms,
# 128 x 24 x 24 cells, f = 1/4), LB off vs the best setting from E2/E3
# (MODE, K), 3 trials. P = 1 is the serial reference T(1) (LB has no
# meaning there). The 16 x 2 x 2 grid keeps every equal-count x-width in
# the slab near 3.4 sigma (> RCUT). STEPS = 500 keeps the job near 11
# minutes (pilot: 8.5 s per 1000 steps balanced at P = 16).
#   sbatch --export=ALL,MODE=count,K=50 slurm/e5_scaling.sl
#----------------------------------------------------------------------
set -eu
module load usc
export MPIRUN="mpirun --bind-to core"
STEPS=${STEPS:-500}; MODE=${MODE:-time}; K=${K:-50}
make -s mwmd
D=results/${TAG:-v0.5}/e5_scaling
GRID=([1]=1,1,1 [4]=4,1,1 [8]=8,1,1 [16]=16,1,1 [32]=16,2,1 [64]=16,2,2)
for t in 1 2 3; do
  bash scripts/run_case.sh $D/P1_off_t$t 1 inputs/slab_carc.in steps=$STEPS vproc=${GRID[1]}
  for P in 4 8 16 32 64; do
    common="steps=$STEPS vproc=${GRID[$P]}"
    bash scripts/run_case.sh $D/P${P}_off_t$t $P inputs/slab_carc.in $common
    bash scripts/run_case.sh $D/P${P}_${MODE}_t$t $P inputs/slab_carc.in $common lb_mode=$MODE lb_every=$K lb_axes=xyz
  done
done
cp slurm/e5_scaling.sl $D/
