#!/bin/bash
#SBATCH --nodes=1
#SBATCH --ntasks-per-node=16
#SBATCH --time=00:10:00
#SBATCH --output=pilot_%j.out
#SBATCH -A anakano_429
##SBATCH --constraint=CHOOSE_AFTER_SINFO   # pin one CPU model for all experiments
#----------------------------------------------------------------------
# Pilot (Batch 5): record the hardware, check G2 at P = 16 on CARC, and
# time one LB-off and one LB-count slab run at 1000 steps so the real
# experiments can be sized to stay under 15 minutes.
# Submit from the repository root:  sbatch slurm/pilot.sl
#----------------------------------------------------------------------
set -eu
module load usc
export MPIRUN="mpirun"
lscpu | head -20
make -s mwmd baseline
MPIRUN=mpirun bash tests/run_gates.sh G2
TAG=$(git describe --tags --always)
for m in off count; do
  bash scripts/run_case.sh results/$TAG/pilot/${m}_t1 16 inputs/slab_carc.in lb_mode=$m steps=1000
done
