# One-minute presentation (Wed Dec 2, 2026)

**Rules:** the only allowed media is the GitHub repository itself (talking with nothing on screen is
also fine). **On screen:** the repo's README on GitHub. The animation at the top plays during "the
problem" and "the fix" (left: fixed walls, right: moving walls); scroll to the imbalance plot in
Results for the last line.

## Spoken script (~160 words, about one minute)

**Who and what (0:00 to 0:05)**
Hi, I'm Raghav. My project is Moving Walls: load balancing for the parallel MD code from class.

**The problem (0:05 to 0:25)**
The class code cuts the box into equal slices, one per processor. Picture a hot, dense block
of atoms in the middle of an empty box, like a material hit by a laser. With eight slices, only two
contain atoms. Those two do all the work; the other six just wait.

**The fix (0:25 to 0:40)**
So I let the walls between slices move. Every few steps, the processors count where the atoms are,
slide the walls to give each an equal share, and hand off atoms that changed owner. As the block
spreads, the walls follow it.

**The question (0:40 to 0:50)**
The question: when does this pay off? Counting atoms or measuring time, how often to move the walls,
and what it costs when atoms are already even.

**First result (0:50 to 1:00)**
On this plot, with eight processors, the busiest one starts at almost four times the average load.
Moving walls bring it down to one, and the run finishes 1.8 times faster. Thanks!

> *Sources: `results/v0.3/slab_p8/summary.csv`: atom-count imbalance at the first record 3.90 (fixed) vs.
> 1.00 (count); run time 18.56 s vs. 10.46 s = 1.78× (mean of 3 trials, laptop, 8 ranks).*

## Notes

- "Only two of eight slices contain atoms" holds at the start: the block fills the middle quarter of the
  box, which is exactly two of eight equal slices.
- Read it aloud once with a timer; if it runs over, drop the laser comparison first.
