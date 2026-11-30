# CARC job scripts

Account `anakano_429` is shared by the whole class: every job here stays at **≤ 15 minutes and
≤ 4 nodes**, keeps all trials of an experiment in one job, and should be submitted only after checking
the queue (`squeue -A anakano_429`). Submit from the repository root on Discovery.

0. Get the code onto Discovery (USC VPN on): `git clone https://github.com/raghavsar/csci596-moving-walls.git ~/csci596/moving-walls`
   (works once the repo is public; while it is private use rsync), or
   from the repository root, `rsync -a --exclude build --exclude tests/_work ./ discovery:csci596/moving-walls/`;
   copy results back the same way (`rsync -a discovery:csci596/moving-walls/results/ results/`).
1. `sinfo -o "%20N %10c %40f"`: pick one CPU model and set the same `--constraint` in every script.
2. `sbatch slurm/pilot.sl`: hardware record, G2 on CARC, and timing of 1000 steps (sizes `STEPS`).
3. `sbatch slurm/e1_validate.sl`: all gates on CARC.
4. E2-E6 (`e2_modes.sl` ... `e6_axes.sl`): each script names its hypothesis and how to pass `STEPS`.

Every run writes `results/<git tag>/<experiment>/<case>_t<trial>/` with the exact input, command, git
hash and host; each script copies itself next to its results.
