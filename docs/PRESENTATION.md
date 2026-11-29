# One-minute presentation (Wed Dec 2, 2026)

**Rules:** the only allowed media is the GitHub repository itself (talking with nothing on screen is
also fine). **On screen:** the repo's README on GitHub, scrolled to the first figure.

## Spoken script (~155 words, about one minute)

**Who and what (0:00 to 0:05)**
Hi, I'm Raghav. My project is Moving Walls: load balancing for the parallel MD code from class.

**The problem (0:05 to 0:25)**
In the class code, the box is cut into equal slices, one per processor. Now picture a hot, dense block
of atoms in the middle of an empty box, like a material hit by a laser. With eight slices, only two
contain atoms. Those two do all the work; the other six just wait.

**The fix (0:25 to 0:40)**
My fix: let the walls between the slices move. Every few steps, the processors count where the atoms
are, slide the walls so each one gets an equal share, and hand off the atoms that changed owner. As the
block spreads out, the walls follow it.

**The question (0:40 to 0:50)**
The question is when this pays off: counting atoms versus measuring time, how often to move the walls,
and what it costs when the atoms are already spread evenly.

**First result (0:50 to 1:00)**
> *Fill in from the first result in `results/v0.3/` (never guess the numbers):*
> "On this plot, with **[P]** processors, the busiest processor starts with **[X]** times the average
> load. With moving walls, that drops to **[Y]**."

Thanks!

**If the first result is not ready**, replace the last part with:
"The code is written and checked against the class version; the timing runs on the USC cluster are next.
Thanks!"

## Notes

- "Only two of eight slices contain atoms" holds at the start: the block fills the middle quarter of the
  box, which is exactly two of eight equal slices.
- Read it aloud once with a timer; if it runs over, drop the laser comparison first.
