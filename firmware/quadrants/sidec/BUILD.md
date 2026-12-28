# The test bin: what to build

One tour bin for the SP-1, on top of Quadrants 0.21, that shows whether anything chokes: side C, side A at the higher limit, and every way between harbors with its glue. `README.md` has side C, `OPEN-WATER.md` the crossings.

## In this order

1. **The limit.** `LIMIT` 57.5 becomes 66. The SP-1 read 1.10 times the model on average and 1.16 times in worst blocks (0.21's tour, 63 places, 36 minutes, no late block), not 1.42 to 1.46; correct that in the README. Two entries of the cost table: Doom strums, bouncing at 1/8 was planned at 48.4 and read 60.1 % (as x1, 53.4 and 61.1 %), so it is about 6 points too cheap; Parts taking turns at x4 was planned at 56.4 and read 45.5 %, so it is about 15 too dear.
2. **Side C's player**: the engine of `lean.patch`, `settings.json`, and the loops of `notes.json.gz` in flash. Not v23's note engine. (Built so. Since 2026-12-28 the pieces are to keep changing instead: `KEEP-CHANGING.md`.)
3. **Levels, beforehand.** One fixed level a piece (table in `README.md`), the few notes that still pass -1 dBFS turned down in the stored notes, for each speed. The same check for side A's six that pass full scale. Then the soft clip goes and a plain clamp stays. No limiter, no compressor and no loudness measuring on the chip.
4. **The rocker.** FFWD once past x4: side C at x1 from the next bar line, side A's echo and room ringing out; the same again leads back. RWD once past 1/8: frozen, no drums, only the atmosphere, on both sides. Without a side C the stop past x4 does nothing.
5. **Open water** on side A, then between side Cs, then from side C to side A.
6. **The tour** (`README.md`, "The test bin"): the risky places first. A line names side, harbor, the trip and its place, the glue, the stop, plan, average, maximum, late blocks, what sat out, and marks. T4 marks; anything else takes over as before. The table comes again at the end of each part, not only after the whole round, so that a listener can stop after part 1.

Steps 1 to 4 are a bin of their own: side C, turned over both ways, and side A at 66 with 0.21's exits. Hand that over as soon as it is ready, because it already answers the question for the twelve, and go on with 5 without waiting.

## What must hold

- Side A at home sounds as in 0.21, apart from what no longer sits out.
- The twelve sound as in the tuner: the same players, dials and notes, nothing added. Compare each with `host.c`'s output and list what still differs.
- No click, jump in level or stuck note at a turn-over, at a loop's seam, or at a change of player.
- On paper: average under 66 points and no 2 ms block over 86 (100 % on the SP-1). Umbrella is nearest (64.2 and 84.7), so nothing goes on top of it without something else leaving: in its open water a part sits out while a glue sounds.
- RAM: about 7.5 KB of 0.21's 12 KB free. One recorder at a time.
- The flashing rules as before: nothing below 0x20000, page 0xFF untouched, the power gestures kept, the file checked before it is handed over.

## How much to test

Only what changed. The model for the four hottest pieces and the six heaviest trips, one run of the tour on a computer from start to end, and the comparisons above. No sweep over all sixteen harbors: the tour on the SP-1 is that test.
