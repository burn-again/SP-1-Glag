# The next test: open water

The plan. What was built, and where it differs, is in [Open water](../OPEN_WATER.md); keeping a zone with the power off was not built.

For a test firmware on top of Quadrants 0.22 (`f46d6bf`). It is about the middle: two, three and four sliders partway, glues on top of each other, and hands that
don't wait. Three things are wanted: no hiccup, no silence, and a way to keep what turns up.

## Where it stands

`f46d6bf` ran 49 minutes on an SP-1: nothing late, nothing behind. The SP-1 now takes about what the model says (side A 0.91 of its plan, side C 1.04). Nearly every
place between harbors measured so far has one slider partway; four at once were tried at four harbors.

### Room, by harbor

Load on the SP-1 at x1 in percent; *room* is up to 64: the limit of 66, less 2 for headphones. Side C is measured on 0.22. Side A is 0.21's reading times 0.92 on
average and 0.90 at worst, what the three places measured on both came to.

| side C | average | worst block | room | | side A | average | worst block | room |
|---|---|---|---|---|---|---|---|---|
| dripping | 37 | 58 | 27 | | Cut-up kit | 36 | 48 | 28 |
| glass | 37 | 54 | 27 | | Bells and skins | 36 | 46 | 28 |
| aurora | 38 | 60 | 26 | | Hammer room | 38 | 48 | 26 |
| Geiger | 39 | 63 | 25 | | Clashing loops | 38 | 49 | 26 |
| wind | 40 | 55 | 24 | | Parts taking turns | 38 | 56 | 26 |
| lamplight | 40 | 63 | 24 | | Rotating kit | 38 | 48 | 26 |
| monolith | 40 | 59 | 24 | | Dub | 43 | 58 | 21 |
| fog | 43 | 72 | 21 | | Doom | 45 | 56 | 19 |
| room tone | 44 | 59 | 20 | | Off-world | 46 | 55 | 18 |
| off-world | 44 | 61 | 20 | | Room tone | 47 | 58 | 17 |
| tide | 45 | 57 | 19 | | Heavy dub | 47 | 57 | 17 |
| full bloom | 50 | 82 | 14 | | City pop | 47 | 58 | 17 |
| umbrella | 52 | 71 | 12 | | Everything | 49 | 62 | 15 |
| | | | | | Doom strums, bouncing | 52 | 60 | 12 |
| | | | | | Lush arps | 55 | 65 | 9 |

For scale: a glue takes 0 to 7.5 points, a kit 4 to 9, an arp voice 4 to 12, most pads 5 to 10. Fog and full bloom have room on average and little in their worst
block: nothing there that begins on a chord.

### What the middle does today

960 random places, played on a computer (`water/sweep.c`), and every pull of one slider in steps (`water/place.c`). By the table and by level; the loads there are plans.

- **Nothing is too heavy.** The most is 66 points on side A, where the limit holds it, and 54 on side C.
- **Side C empties out instead.** With four sliders partway its places take 44 points on average, have a part sitting out in 94 of 95, and are 8 dB under home in the
  middle of the range; 13 of 95 are silent more than half the time. (Aurora left out: its home is silent at first.) The parts sit out by how many sliders are partway,
  whatever they cost (`rests_c`), so some 20 points go unused. (Side A counts the same way, in `rests`.)
- **Side C's middle does not change more with more sliders.** Difference to home in ten bands: 2.0 dB with one slider, 1.9 with four. Side A goes from 2.5 to 4.0.
- **At side C the glue hangs on the slider furthest from home, not the one nearest its middle.** At 0.80 0.44 0.60 0.24 from room tone there is none.
- **Some ways are nearly silent.** The load can't show it: they are cheap. A few more
  are 9 to 10 dB under. It comes with the crossings: in the released firmware the first two below stay within 4 dB of home.

| From | Slider | How far | To | Against home |
|---|---|---|---|---|
| A Off-world | F3 | 40 to 90 % | Room tone | -18 to -28 dB |
| A Dub | F2 | 40 to 80 % | Off-world | -16 to -20 dB |
| A Rotating kit | F2 | 88 % | Room tone | -20 dB |
| A Clashing loops | F1 | 88 % | Room tone | -16 dB |
| A Cut-up kit | F2 | 88 % | Hammer room | -11 dB |
| A Lush arps | F1 | 70 to 88 % | Off-world | -10 to -11 dB |
| A Hammer room | F4 | 88 % | Room tone | -10 dB |
| C Geiger | F3 | 88 % | side A | -42 dB |
| C room tone | F4 | 88 % | side A | -16 dB |
| C umbrella | F2 | 88 % | room tone | -12 dB |
| C room tone | F2 | 50 to 70 % | umbrella | -11 dB |
| C lamplight | F4 | 50 to 70 % | side A | -11 dB |

- **Tide clips** on F1 on its way to wind (at 88 %: 1,666 samples in 24 s), and at 0.20 0.44 0.73 0.00.

## Before the test

1. **The middle thins by load, not by count.** A part sits out only while the plan is over 62. If it is, the heaviest rest in turn, as now. Both sides.
2. **Two glues at once.** One from the slider nearest its middle, one from the next. One of each kind at most: a texture (grains, tape haze, frozen chord) and a room
   or echo (echo swell, remix, echo slice, held reverb). Twelve pairs, 0 to 12.8 points on top. The second one only while the plan stays under 62, and at 60 % of its strength.
3. **The glue follows the slider nearest its middle** on side C too.
4. **No way more than 9 dB under home**, by `water/place.c`, for as long as a slider rests there. What is short there is what goes on playing: home's part should not
   leave before the new one is heard. Where the next harbor has little, the glue is fed more.
5. **Tide's ways** down until none of them clips; its home stays as it is. Levels are settled beforehand, on a computer, not by a limiter on the SP-1.
6. Run `water/sweep.c` again, 480 places a side. Wanted: with four sliders partway, no more than 3 in 100 silent for half the time, and the difference to home growing with
   the number of sliders on side C as well.

Home does not change: with all four sliders at an end, every sample is 0.22's.

## The tour, about 26 minutes

Everything at x1. No x4 and no 1/8 anywhere: they have been measured twice.

| Part | What | Time |
|---|---|---|
| 1. Places | 40 from the sweep, 20 a side: by plan the 8 heaviest, then the 4 loudest, the 4 quietest and the 4 furthest from home, no harbor more than twice in a kind | 10 min |
| 2. Drift | 8 harbors; all four sliders wander through the middle by themselves, each on its own slow wave, a minute each | 8 min |
| 3. Rough hands | a slider thrown end to end in 60 ms; back and forth over a part's change, four times a second; all four thrown at once; out again during the four bars into a harbor; the side turned over in mid-water; frozen, and each punch-in, in mid-water | 2 min |
| 4. Pairs | the twelve pairs of glues, 10 s each, once on Everything and once on umbrella | 4 min |
| 5. The ladder | empty work added to every block, 3 points every 4 s, until the sound is 6 ms behind (half of what it has in hand) or a load of 92 %; on Lush arps and on full bloom | 2 min |

The ladder is the only part that looks for a choke on purpose. It says where the limit really is; 66 is an estimate. It should end before anything is heard.

## The log

The place lines as they are, and also:

- `lev`: how loud the place was, in dB, and its difference to home. Every 16th sample is enough.
- Both glues.
- **A line for every hiccup**, at once: a block over 100 %, or more than 4 ms behind. When, side, home, the four sliders, glues, what changed in the last bar, and the loads of
  the eight blocks before it. One a second at most, and how many were not written.
- At each step of the ladder: load, worst block, behind, whether side C's notes were late.
- A `QZ1` line for every place and every 10 s of drift, so that it can be played again on a computer.

## Buttons, in this firmware only

- **T4: keep this.** Whoever found it, the tour or a hand. The lights answer as for a saved place.
- **T3: I heard a hiccup.** The log gets the last 5 s: loads, sliders, changes. An ear hears clicks that a load doesn't show.
- **T1: play the kept ones**, one after another, a tap each. 60 s after the last touch the tour goes on.
- A slider or any other button takes the instrument, as now.

## What a kept zone is

Everything that decides how the place sounds, in 64 bytes: side, home, the four sliders, the rocker's stop, frozen or not, key, tempo, seed, whose instrument plays each part, both
glues, the four waves with their phase and how much they are stirred, the chord. Played again it is the same place with the same players. The notes go on being made up, so it is
not the same recording; the last seconds of echo and room come back by themselves.

As text, for the log and for a chat: `QZ1|0010A|f=0,0,520,0|stop=0|key=11|seed=…|at=2,2,0,0|glue=held,-|w=…`

### Keeping it with the power off

- On the 4 GB chip, as one file on the FAT volume that Wakes makes there, its full size from the first write (4,096 zones, 256 KB). It outlives a new firmware too.
- **Never format, never write a block outside that file.** No volume there: say so in the log, and keep the zones in RAM and in the log until power-off.
- In a thread below the sound and the controls, the chip powered only while it is read or written.
- Test: save at the heaviest place, and log the worst block and how far behind in the 2 s around it. At power-on, log how many zones were found and whether each one's checksum holds.
- **The driver is not in this repository.** `sp1_emmc.h`, `sp1_store.h` and `sp1_prst.h` are; `sp1_emmc.c` and `sp1_store.c` have to come from Wakes (MIT; its notice is already in
  `../../living_lfo/device/LICENSES`).
- The tour firmware takes 248 KB of 256. If the file system and its thread don't fit, this part gets a firmware of its own; T4 writes to the log in the first.

## How much to test

What changed: `place.c` for the ways in the table above, the sweep once, home against 0.22 sample for sample, the tour once on a computer, and the check that the image is safe to
flash. Not every harbor at every stop.
