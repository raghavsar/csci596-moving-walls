#!/bin/bash
#SBATCH --nodes=1
#SBATCH --ntasks-per-node=16
#SBATCH --time=00:15:00
#SBATCH --output=e4_%j.out
#SBATCH -A anakano_429
#SBATCH --array=0-3
#SBATCH --constraint=epyc-7513    # one CPU model for every experiment (sinfo, Dec 1)
#----------------------------------------------------------------------
# E4 (H1, H4): slab fraction f in {1/8, 1/4, 1/2, 1}, one array task per f;
# LB off vs count vs time, P = 16 strips, 3 trials. f = 1 measures the
# overhead when nothing is imbalanced.
#   sbatch slurm/e4_fraction.sl   (STEPS = 1500: f = 1 has 4x the atoms; ~8 min)
#----------------------------------------------------------------------
set -eu
module load usc
export MPIRUN="mpirun --bind-to core"
STEPS=${STEPS:-1500}
FS=(0.125 0.25 0.5 1.0)
F=${FS[$SLURM_ARRAY_TASK_ID]}
make -s mwmd
D=results/${TAG:-v0.5}/e4_fraction_p16/f$F
for t in 1 2 3; do
  for m in off count time; do
    bash scripts/run_case.sh $D/${m}_t$t 16 inputs/slab_carc.in steps=$STEPS slab_frac=$F lb_mode=$m
  done
done
cp slurm/e4_fraction.sl $D/
