#!/bin/bash
#SBATCH --nodes=1
#SBATCH --ntasks-per-node=16
#SBATCH --time=00:15:00
#SBATCH --output=e1_%j.out
#SBATCH -A anakano_429
#SBATCH --constraint=epyc-7513    # one CPU model for every experiment (sinfo, Dec 1)
#----------------------------------------------------------------------
# E1: all validation gates (G1-G5) on CARC.  sbatch slurm/e1_validate.sl
#----------------------------------------------------------------------
set -u
module load usc
lscpu | head -20
MPIRUN="mpirun --bind-to core" bash tests/run_gates.sh | tee e1_gates_$SLURM_JOB_ID.md
