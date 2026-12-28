# Side C for the SP-1

What to build from this, and in what order: `BUILD.md`. The ways between harbors: `OPEN-WATER.md`. What each piece is made of, for a version that keeps changing: `RECIPES.md`. How to get there: `KEEP-CHANGING.md`.

**2026-12-28:** a thirteenth tuning came in, `1010` tide. It is in `codes.txt` and `settings.json`, but not in `notes.json.gz` or the tables below. The loops there also lack some notes (`RECIPES.md`, at the end).

Twelve tuned harbors of the Living LFO v23 (`codes.txt`, from the side C tuner), for Quadrants beside its own sixteen. A plan with measurements: nothing here has run on an SP-1, and it is not in the firmware yet.

None of the twelve uses a sound of v23's any more: every part is on a voice of Glag's or Quadrants', and wind and hammer on the light copies in `lq.c`. All that is left of v23 is its note engine, 13 to 14 points. The pieces play 0.2 to 25 events a second at x1, so the firmware can keep the notes in flash and needs none of it.

## Where it goes

- FFWD once past x4 turns the harbor over: the same sliders, side C's piece, from the next bar line, at x1, in its own key and tempo. Side A's echo and room ring out over it. Past x4 again: side A.
- RWD once past 1/8: the page's x8 stop (no drums, only the atmosphere). The firmware has no x8.
- `0001`, `1101` and `1110` have no tuning yet and stay side A only. `1010` came later and is not in the test bin.
- From side C the sliders lead to side C where there is one, and to side A where not. The rules and glues of the open water are side A's. `1001`, `1100` and `1111` have no echo: a frozen reverb or a remix there, not the echo's glues.

## What it takes

`weigh.c` on the cycle model, 30 s at x1 and 15 s at x4, a block of 2 ms, everything in it: the players, echo, room and last stage. On the SP-1, Quadrants 0.21 took 1.10 times the model on average and 1.16 times in its worst blocks (63 places, 2026-12-28).

| | x1 average | worst block, x1 | worst block, x4 |
| --- | --- | --- | --- |
| 0000 room tone | 49.9 | 64.1 | 67.1 |
| 0010 wind | 46.6 | 63.2 | 63.3 |
| 0011 Geiger | 44.1 | 67.8 | 73.8 |
| 0100 umbrella | 64.2 | 84.7 | 83.5 |
| 0101 dripping | 42.6 | 68.7 | 68.6 |
| 0110 glass | 43.6 | 62.8 | 59.2 |
| 0111 aurora | 37.4 | 63.1 | 65.5 |
| 1000 monolith | 46.3 | 70.0 | 75.5 |
| 1001 fog | 47.7 | 77.1 | 81.0 |
| 1011 off-world | 48.6 | 65.4 | 65.1 |
| 1100 lamplight | 44.4 | 70.1 | 70.9 |
| 1111 full bloom | 55.1 | 82.9 | 77.4 |

- **One note begins a 2 ms block** (`SPREAD` in `lq.c`). When all of a chord began at once, umbrella's worst block was 102 and full bloom's 93.
- **Memory**, an estimate: no harbor needs more than three tiny players' places at about 1 KB each. With 24 held notes and the parts' settings that is about 7.5 KB of the 12 KB that 0.21 leaves. The code is about 37 KB more, and the notes 178 KB (below): about 720 KB in all, some 81 % of the room.

## lean.patch

On the tuner's tree (`firmware/living_lfo/tuner/README.md`), `patch -p1 < lean.patch`: the tuner's player engine without what only a page needs (what rings following the dials, the ears of the Caught players, the estimates). It also has the sound of the page:

- In the tuner a channel of Glag's that nobody has takes over the echo and room dials of the part with its number (`tt_step()` in `tune_glag2.h`), for the first four parts. Their echo and room are up to 9 dB louder or softer than set. The pieces were tuned by ear like that, so `heard_()` in `lq.c` plays them the same.
- Against the tuner, in seven bands over 27 s, eleven of the twelve are within about 1 dB overall. Glass is 2.5 dB down in all.
- The soft clip of the last stage is gone (1.3 points). The clamp to 16 bits before it stays.

## Levels, set beforehand

Measured without the clip (`low.sh`, `norm.js`): -32 to -7 LUFS, and seven of the twelve peak over full scale. Each gets one fixed level, that of side A's harbor at the same sliders (-24 to -17 LUFS):

| 0000 | 0010 | 0011 | 0100 | 0101 | 0110 | 0111 | 1000 | 1001 | 1011 | 1100 | 1111 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| -1.0 | -6.3 | -9.3 | +6.9 | -12.5 | +12.5 | -4.4 | +2.4 | -9.4 | -9.9 | -5.2 | -3.3 |

What still passes -1 dBFS then (mainly in dripping and full bloom) is a few notes: turn those down in the stored notes. Side A's harbors need the same check before the clip goes there: `0101`, `0111`, `1000`, `1101`, `1110` and `1111` pass full scale without it.

## The test bin

As 0.21's tour, `LIMIT` at 66, about 55 minutes, the risky places first:

1. 7 minutes: umbrella, full bloom, fog and monolith at x1 and x4; Room tone at 1/8, Everything, Lush arps and City pop at x4; the six heaviest trips.
2. 13 minutes: the twelve at x1, x4, 1/8 and frozen, and turned over both ways.
3. 5 minutes: side A at x1 and frozen.
4. 25 minutes: every trip with its glue at 25, 50 and 75 %: 31 on side A, 17 between side Cs, 14 from side C to side A.
5. 5 minutes: all four sliders in the middle on both sides, fast sweeps, FFWD's build and the punch-ins in the busiest places.

A line names the side, the trip and the glue. T4 marks the place in the log and the tour goes on; any other button or slider takes over, as in 0.21.

## The notes

`notes.json.gz` has them for all twelve at the six speeds: `[code][k]`, k from -3 (1/8) to 2 (x4). Each is one loop.

- `ticks`: its length, a tick being 10 ms. `at`: where it began in the recording. `start`: the chord to set when it begins.
- `ev`: tick, then the nine numbers of an event as in `lt.h` (sample in the tick, kind, part, and what the kind has). Notes of parts that are off are left out.
- `ctl`, `sp`: v23's sixteen movements and six of its echo and room, as points between which straight lines run.
- `bytes`: with 7 bytes a note, 3 a hit, 6 a chord and 3 a point. 178 KB in all; the loops are 26 s to almost 3 minutes long.

A loop ends where the four seconds after it are most like the four after its start. The figure of likeness is low in full bloom at every speed but x1, so listen to those seams first. Played back from this form (`back.py`, `host.c`), all twelve are within 0.5 dB of the recording at x1. At x4 nine are within 1 dB, or were not compared (Geiger), and aurora, fog and monolith within 1.6.

`settings.json` has each piece's players and dials as `lq_set()` and `lq_world()` take them.

## The scripts

They stand as they were used, with `@TUNER@` for the tuner's tree, `@LEAN@` for a copy of it with the patch, and `@HERE@` for a working folder. `grab.js` takes the settings out of the tuner page (a copy of it with `window.__go = go`), `ev.js` the notes for a weighing, `nt.js` and `cut.py` the loops, `one.sh` weighs a piece on the model, `host.c` plays it on a computer.
