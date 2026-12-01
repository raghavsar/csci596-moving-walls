#!/bin/bash
#SBATCH --nodes=1
#SBATCH --ntasks-per-node=16
#SBATCH --time=00:15:00
#SBATCH --output=e3_%j.out
#SBATCH -A anakano_429
#SBATCH --constraint=epyc-7513    # one CPU model for every experiment (sinfo, Dec 1)
#----------------------------------------------------------------------
# E3 (H3): rebalancing interval K in {10,25,50,100,250,1000} plus LB off,
# P = 16 strips, f = 1/4, 3 trials. STEPS from the pilot (stay < 15 min).
#   sbatch --export=ALL,STEPS=2000,MODE=count slurm/e3_interval.sl
#----------------------------------------------------------------------
set -eu
module load usc
export MPIRUN="mpirun --bind-to core"
STEPS=${STEPS:-2000}; MODE=${MODE:-count}
make -s mwmd
D=results/${TAG:-v0.5}/e3_interval_p16_$MODE
for t in 1 2 3; do
  bash scripts/run_case.sh $D/off_t$t 16 inputs/slab_carc.in steps=$STEPS
  for K in 10 25 50 100 250 1000; do
    bash scripts/run_case.sh $D/K${K}_t$t 16 inputs/slab_carc.in steps=$STEPS lb_mode=$MODE lb_every=$K
  done
done
cp slurm/e3_interval.sl $D/
