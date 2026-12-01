# Commit map (history rewrite of Dec 1, 2026)

On Dec 1, 2026 every commit message was rewritten to drop an automatic co-author line. File contents are
unchanged: every branch and tag has the same file tree as before. Commit IDs changed, so the IDs that run
records wrote before that date (`results/**/git.txt`, `results/v0.4/gates/gates.txt`,
`tests/reference/*.out`) refer to the old history. This table maps each old ID to the current one; rows
marked **used** are IDs that appear in those records.

| old | current | used | subject |
|-----|---------|------|---------|
| `5aa5562` | `a645ecc` | **used** | Import Assignment-4 baseline and project skeleton |
| `a0100b8` | `7e0d649` |  | Add mwmd MD core derived from pmd_irecv.c |
| `f138a95` | `b9d7214` |  | Add tensor-product wall arrays and per-rank geometry |
| `dd4ea87` | `60cf88e` |  | Add key-value input parser and CSV instrumentation |
| `8b723fe` | `dc8c5a4` |  | Document geometry, shift-vector and core-change decisions |
| `f176d6d` | `01a3825` |  | Read fixed walls from input; add random uneven walls |
| `7cc3379` | `1985268` |  | Add gates G3 (conservation) and G4 (arbitrary walls) |
| `334ac17` | `cc52ce8` |  | Add the wall rebalancer (count and time metrics) |
| `62848fb` | `4d5ee07` |  | Add XYZ dumps, x-density profile and migration counters |
| `0b3c2f9` | `0a18b13` |  | Add gate G5: LB-on time within off time plus rebalance time |
| `0d6bcea` | `03e285b` |  | Add plot style module and imbalance-over-time figure script |
| `5ce55cf` | `00c29ea` |  | Document fixed walls, the rebalancer and instrumentation |
| `06aa7d2` | `1723ac3` |  | Cite and compare with the LAMMPS balance shift style |
| `8f34cd4` | `cc924c6` |  | Add reproducible run wrapper, wall kymograph and local slab input |
| `04dfe45` | `4c1041e` |  | Make plotting scripts executable |
| `401af1e` | `7ccc044` |  | Write the one-minute presentation script |
| `0b49ff0` | `329d757` |  | Tighten the presentation script to about one minute |
| `840866a` | `97c8fd0` |  | Add baseline reference outputs at 8 and 16 ranks |
| `17807c7` | `0b3c5f9` |  | Merge branch 'main' into batch-1-geometry |
| `9d5c1da` | `43a7eeb` |  | Record Batch 1 gate results |
| `7c4f78a` | `4598600` |  | Merge batch-1-geometry: global geometry (G1, G2 pass) |
| `8e09b36` | `c0ac436` |  | Merge branch 'main' into batch-2-walls |
| `8f7843c` | `18eb249` |  | Fix G4 wall count and add a noise floor to the drift comparison |
| `4c48960` | `f99d41b` |  | Record Batch 2 gate results |
| `05265b9` | `731e16a` |  | Merge batch-2-walls: fixed uneven walls (G1-G4 pass) |
| `27850b7` | `77a6bc8` |  | Merge branch 'main' into batch-3-dynamic-walls |
| `c9ab880` | `b2586c2` | **used** | Add the Batch 3 local run script (slab, P = 8, off/count/time) |
| `9122bdb` | `cc07c5b` |  | Add trial summarizer; record uncommitted files outside results/ only |
| `6f976c1` | `ebb5e79` |  | Add first result: slab, 8 ranks, LB off vs count vs time, 3 trials |
| `21c3533` | `886e23a` |  | Render the first imbalance and wall figures; keep end labels apart |
| `9597b1f` | `8ceddc8` |  | Add Project in one minute to README; fill the pitch result line |
| `9278717` | `c69a8ae` |  | Document the gates and the tested minimum wall width |
| `c9553ee` | `3f3b5aa` |  | Add CARC-scale slab input and pilot/E2 Slurm scripts |
| `f67b889` | `b0d4196` |  | Record Batch 3 gate results and first numbers |
| `7c5b1ac` | `d1631de` |  | Merge batch-3-dynamic-walls: moving x-walls, first result (G1-G5 pass) |
| `c92b8b3` | `838c762` |  | Gates: moving walls in debug, LB-on trajectory equality, 3-axis speed |
| `32b24b8` | `c3be463` |  | Document 3-axis walls and the new gate coverage |
| `9a41acd` | `23880ef` |  | Add CARC scripts for E1 and E3-E6 and a slurm README |
| `94792dc` | `1e04f34` | **used** | Add local K/damping sweeps and the interval plot |
| `5e4c6b1` | `06efa06` |  | Add local K sweep (count, P = 8, 3 trials) |
| `8e7fad4` | `a4763de` |  | Never damp the initial balance |
| `123edac` | `719da3d` | **used** | Add hero animation, energy plot, method diagram and their run scripts |
| `164b516` | `414d7fe` |  | Add damping comparison after the initial-balance fix (3 trials) |
| `bef94e8` | `28102f6` |  | Add energy-conservation runs and stored gate CSVs with recomputed numbers |
| `76b2346` | `1af7b3f` |  | Add hero run records (XYZ dumps are regenerated, not committed) |
| `dbda0d3` | `fb61403` |  | Render hero GIF, K-sweep, energy and method figures |
| `b5163e3` | `a816e72` |  | Restructure README into the final ten-part layout with v0.4 results |
| `6b011f8` | `a660fb1` |  | Record Batch 4 gate results and sweeps |
| `be8c750` | `15a6768` |  | Merge batch-4-3d-walls: 3-axis walls, K and damping sweeps (G1-G5 pass) |
| `32575ce` | `af9d305` | **used** | Add local strong-scaling run script (P = 1-8, off vs count) |
| `6bb60df` | `aabdd41` | **used** | slurm: copy the script by name; explain getting the code onto Discovery |
| `4b6eeb9` | `d4990ef` |  | Add strong-scaling plot (speedup and efficiency, course definitions) |
| `269c4e5` | `8f4d7d8` | **used** | Add local strong-scaling results and the P = 4 metric comparison script |
| `3cf2add` | `b09146d` |  | Add H1 scaling and H2 four-rank results to README; record v0.4.1 |
| `257ca3f` | `4422731` |  | Merge batch-4-1-scaling: local scaling and metric evidence |
| `de41f54` | `1114296` | **used** | Add uniform-density overhead run script (H4, laptop) |
| `8105fa7` | `b82cc66` | **used** | Presentation: use the hero animation while speaking |
| `0cd5767` | `d455abe` |  | Add uniform-density overhead result (H4); record v0.4.2 |
| `a54d33c` | `65caa22` |  | Merge batch-4-2-overhead: overhead at uniform density |
| `7b877c6` | `cfcdd66` | **used** | Add x-only vs 3-axis wall imbalance preview script (16 ranks) |
| `48c4b7d` | `93d4050` |  | Add x-only vs 3-axis wall imbalance preview (E6); record v0.4.3 |
| `94c92e7` | `92107ab` |  | Merge batch-4-3-axes: x-only vs 3-axis walls preview |
| `2007ede` | `c01ce91` |  | Add make figures; re-render K plot; README wording |
| `357f4ba` | `aa35cc9` |  | Merge batch-4-4-polish |
| `e72bc82` | `7560805` |  | Add optional exponential smoothing of the time metric (lb_smooth, off by default) |
| `1370953` | `c49a7e9` | **used** | Add time-metric smoothing comparison script |
| `6bcc53e` | `ff299c2` |  | Add wall-jitter measure (mean absolute second difference of x-walls) |
| `cd8af6f` | `44f75d9` |  | Add time-metric smoothing comparison (two trials stalled by the machine) |
| `68d7111` | `a617b2f` |  | Add wall-jitter measure (mean absolute second difference of x-walls) |
| `0907b59` | `6c09016` |  | Record the time-metric smoothing attempt (not merged) |
| `b2e1eed` | `09f266d` |  | ITERATIONS: exact trial times for the smoothing attempt |
| `c59ad65` | `69dfe3d` |  | slurm README: rsync from the repository root, not a fixed path |
| `fc76f97` | `61c7c21` |  | README and slurm README: add the GitHub clone URL |
| `0c2cbf2` | `e1c5f5a` |  | slurm README: repo is public, clone works directly |
