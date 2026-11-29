# One-minute presentation (Wed Dec 2, 2026)

**Rules:** the only allowed media is the GitHub repository itself (talking with nothing on screen is
also fine). **On screen:** the repo's README on GitHub, scrolled to the first figure.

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
> *Fill in from the first result in `results/v0.3/` (never guess the numbers):*
> "On this plot, with **[P]** processors, the busiest one starts at **[X]** times the average load;
> moving walls bring it down to **[Y]**."

Thanks!

**If the first result is not ready**, replace the last part with:
"The code is written and checked against the class version; the timing runs on the USC cluster are next.
Thanks!"

## Notes

- "Only two of eight slices contain atoms" holds at the start: the block fills the middle quarter of the
  box, which is exactly two of eight equal slices.
- Read it aloud once with a timer; if it runs over, drop the laser comparison first.
