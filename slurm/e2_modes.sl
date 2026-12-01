#!/bin/bash
#SBATCH --nodes=1
#SBATCH --ntasks-per-node=16
#SBATCH --time=00:15:00
#SBATCH --output=e2_%j.out
#SBATCH -A anakano_429
#SBATCH --constraint=epyc-7513    # one CPU model for every experiment (sinfo, Dec 1)
#----------------------------------------------------------------------
# E2: P = 16 strips along x, f = 1/4: LB off vs atom count vs force time,
# K = 50, 3 trials (interleaved so slow drift of the node hits all modes).
#----------------------------------------------------------------------
set -eu
module load usc
export MPIRUN="mpirun --bind-to core"
make -s mwmd
D=results/${TAG:-v0.5}/e2_modes_p16
for t in 1 2 3; do
  for m in off count time; do
    bash scripts/run_case.sh $D/${m}_t$t 16 inputs/slab_carc.in lb_mode=$m
  done
done
cp slurm/e2_modes.sl $D/
