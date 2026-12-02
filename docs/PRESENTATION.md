# One-minute presentation (Wed Dec 2, 2026)

**What the professor asked for:** a brief (about one minute), informal, high-level outline of the
project: *what is the problem, what methods are used, and what are the expected results.* The only thing
allowed on screen is the "very preliminary" GitHub repository; the final submission is due Fri Dec 11.

**On screen:** the repo's README on GitHub.
- *Problem* and *methods*: the animation at the top (left: fixed walls, right: moving walls).
- *Expected results*: scroll to "When does it pay off?" in Results, to the bar figure ("Run time on 16
  processors: fixed walls vs. moving walls"): one row per starting layout, the speedup on the right.

## Spoken script (~165 words, about one minute)

**Who and what (0:00 to 0:05)**
Hi, I'm Raghav. My project is Moving Walls: load balancing for the parallel MD code from class.

**The problem (0:05 to 0:20)**
The class code cuts the box into equal slices, one per processor. Now picture a hot, dense block of
atoms in the middle of an empty box. With eight slices, only two hold atoms. Those two do all the work;
the other six wait.

**Methods (0:20 to 0:40)**
My fix: let the walls between slices move. Every fifty steps, the processors count their atoms or time
their force calculation, slide the walls to even out the work, and hand off atoms that changed owner. I
test this against fixed walls on USC's cluster, on up to sixty-four processors.

**Expected results (0:40 to 0:55)**
I expect the gain to grow the more bunched up the atoms are, at almost no cost when they're spread out.
First runs agree: over four times faster on sixteen processors when the atoms start in an eighth of the
box, and no loss when they fill it.

**Close (0:55 to 1:00)**
Next: longer runs and the final write-up. Thanks!

> *Sources: `results/v0.5/e4_fraction_p16/fraction.csv` (CARC, 16 ranks, mean of 3 trials): atoms
> starting in 1/8 of the box 4.34× (atom count) and 4.37× (measured time) faster than fixed walls; atoms
> filling the box 1.00× and 1.08×. The 64-processor runs are in `results/v0.5/e5_scaling/`.*
>
> *If asked: at 64 processors fixed walls reach 21 % parallel efficiency, moving walls 69 %
> (`results/v0.5/e5_scaling/scaling.csv`). Timing the force calculation beats counting atoms by about
> 10 % at 16 processors (`results/v0.5/e2_modes_p16/summary.csv`).*

## Notes

- "Only two of eight slices hold atoms" holds at the start: the block fills the middle quarter of the
  box, which is exactly two of eight equal slices.
- The three parts match the professor's three questions: problem, methods, expected results. Keep the
  results line framed as "expected, and first runs agree", since this is the preliminary check-in.
- Read it aloud once with a timer; if it runs over, drop "when the atoms start in an eighth of the box"
  first, then "on up to sixty-four processors".
