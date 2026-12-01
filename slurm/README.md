# CARC job scripts

Account `anakano_429` is shared by the whole class: every job here stays at **≤ 15 minutes and
≤ 4 nodes**, keeps all trials of an experiment in one job, and should be submitted only after checking
the queue (`squeue -A anakano_429`). Submit from the repository root on Discovery.

0. Get the code onto Discovery (USC VPN on): `git clone https://github.com/raghavsar/csci596-moving-walls.git ~/csci596/moving-walls`, or
   from the repository root, `rsync -a --exclude build --exclude tests/_work ./ discovery:csci596/moving-walls/`;
   copy results back the same way (`rsync -a discovery:csci596/moving-walls/results/ results/`).
1. `sinfo -o "%20N %10c %40f"`: pick one CPU model and set the same `--constraint` in every script
   (Dec 1, 2026: `epyc-7513`, the most common node type in `main`, 64 cores per node).
2. `sbatch slurm/pilot.sl`: hardware record, G2 on CARC, and timing of 1000 steps (sizes `STEPS`).
3. `sbatch slurm/e1_validate.sl`: all gates on CARC. **Submit it from a second clone**
   (e.g. `~/csci596/mw-validate`): gate G1 runs `make clean`, which would delete `build/mwmd` under any
   experiment running from the same folder.
4. E2-E6 (`e2_modes.sl` ... `e6_axes.sl`): each script names its hypothesis and how to pass `STEPS`.

Every run writes `results/v0.5/<experiment>/<case>_t<trial>/` (override with `TAG=...`) with the exact
input, command, git hash and host; each script copies itself next to its results. Summaries and plots
are made on the laptop after copying results back (Discovery's Python has no matplotlib).
