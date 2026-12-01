# One-minute presentation (Wed Dec 2, 2026)

**Rules:** the only allowed media is the GitHub repository itself (talking with nothing on screen is
also fine). **On screen:** the repo's README on GitHub. The animation at the top plays during "the
problem" and "the fix" (left: fixed walls, right: moving walls); scroll to the first plot in Results
("Moving walls pay off when the atoms are bunched up") for the last line.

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

**The answer (0:50 to 1:00)**
On USC's cluster, the more bunched up the atoms, the bigger the win: over four times faster on sixteen
processors, and nothing lost when they're already even. Thanks!

> *Sources: `results/v0.5/e4_fraction_p16/fraction.csv` (CARC, 16 ranks, mean of 3 trials): atoms
> starting in 1/8 of the box 4.34× (atom count) and 4.37× (measured time) faster than fixed walls; atoms
> filling the box 1.00× and 1.08×.*
>
> *If asked: at 64 processors fixed walls reach 21 % parallel efficiency, moving walls 69 %
> (`results/v0.5/e5_scaling/scaling.csv`).*

## Notes

- "Only two of eight slices contain atoms" holds at the start: the block fills the middle quarter of the
  box, which is exactly two of eight equal slices.
- Read it aloud once with a timer; if it runs over, drop the laser comparison first.
