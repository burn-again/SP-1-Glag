# Side C tuner

A page that opens with the thirteen pieces of [side C](../../quadrants/SIDE_C.md) as an SP-1 plays them on Quadrants 0.22, and has all sixteen harbors of the Living LFO v23 in their full sound, `0000` to `1111`. Each part can go to a slim copy of itself or to a cheap player from Glag or Quadrants, and each effect to a slim copy or one of Glag's, while the page counts what the SP-1's processor would have to do. The notes, chords and tempo stay v23's. It gives a line of code per harbor to build in.

It is built on top of Quadrants 0.22 (`dd2b01e`) with side A's `firmware/quadrants/tuner/tuner.patch`. That tree still has v23's own engine and page unchanged:

    git apply firmware/quadrants/tuner/tuner.patch
    cp -r firmware/living_lfo/tuner/measured firmware/living_lfo/tuner/build
    sh firmware/living_lfo/tuner/build_c.sh       # -> firmware/living_lfo/tuner/build/side-c.html

The page is put together from the measurements in `measured/`. What takes them again: `t/reach.c`, `t/survey.c`, `t/poly.js`, `t/shed.c`, `t/dials.c`, `t/match.sh`, `cpu/all.sh`, `cpu/after.sh`, `cpu/extra.sh`, `cpu/slim.sh`, `t/sdial.js`, and `t/ctx_grab.js` then `t/ctx.js` (which dials are heard in a harbor's full mix). The checks: `t/same.c` and `t/wsame.js` (untouched it is v23), `t/swap.js`, `t/click.js` and `t/slick.js` (no clicks), `t/slims.js` (every harbor slimmed and undone, codes there and back), `t/hang.js` (nothing keeps sounding), `t/stand.js`, `t/use.js` and `t/look.js` (the page itself), `t/live.js` (the page with its sound on: what each press does to the sound, and how soon), `t/fit.js` (Make it fit in every harbor), `t/vis.js` (which dials each card shows).

## As the SP-1 plays it

- **Notes**: the same. The SP-1's rules are v23's ([RULES.md](../../quadrants/RULES.md)), and the page starts v23 from the same place, 7 plus the harbor's number.
- **Settings**: `sp1.json`, in the page's own terms. What `told()` in `page.js` makes of them is `quadrants/sidec/settings.json`, number for number. Off-world's arpeggio is left out, as there.
- **Levels and ceilings**: `page.py` reads them from `sidec/pack.py` and `sidec/tops.json`. A ceiling holds for a part as long as it has the player it has on the SP-1. v23 is turned up or down by the same amount, so that the two can be compared.
- **The last stage** is side C's, without the soft clip (`GL_HOST_PLAIN`). The page's limiter is behind it.
- **Echo and room of the first four parts**: where no part has the Glag channel of that number, they were tuned with up to 2.9 times as much as their dials say. The page did that by mistake: an idle channel's sends stood for the part's, in what makes ringing sound follow the dials, and then everything that rang was that much too loud. The SP-1 has it for the part itself (`heard()` in `pack.py`), and now the page has just that (`over()` in `lq.c`). Glass differs most from the page before: its ribbon line rings less.
- **Two drums in one moment** go on from one another without a click (`QD_TWICE`).

`t/sp1.sh` compares the page's engine with side C's own code, 50 seconds of each piece at x1. The loudness is within 1.2 dB (glass; most within 0.8), and each of six bands beyond that within 1.3 (wind, 150 to 400 Hz). The page is in stereo, like the headphones; the speaker's mono sound is not in it.

**Load.** What makes up the notes counts 3.2 points when nothing of v23's plays, and v23's note engine otherwise. `sp1_cost.json` brings each piece's sum to what the cycle model says for 0.22. The SP-1's own reading is worked out: 1.1 times the points, less 4.

What an earlier page kept in the browser goes to the takes, and the harbor opens as on the SP-1. Harbors 0001, 1101 and 1110 are not on side C and stay as they were left.

## Two engines in one page

- **L** is v23, all of it, with hooks (`hook.py` puts them into a copy of `ll_synth.c`; `lt_*.h`, `lt_page.c`, `lt_glag.c`). Untouched it is v23 sample for sample. A part that is let go is no longer worked out, and its notes and swells come out as events instead.
- **Q** plays them: Quadrants' Glag with four channels, one light pad and one light kit (`lq.c`). It sits idle until something is swapped. The tiny hits, Caught notes and the Caught kit each have a place of their own beside the four channels, so they can go on any part however many are in use.
- `core.js` runs both in an AudioWorklet and adds them.

When the last part of v23's own goes, its chorus, delay, reverb and tape stop, and so does the work that only served them.

v23 has a governor that drops layers by its own estimate of the load. With parts let go it would count too few and bring layers back, so it then follows what it did in that harbor with everything there (`lt_shed.h`).

The tiny hits with a pitch, Caught notes, the Caught kit and Grains are Glag voices added for the pages: see `firmware/quadrants/tuner/README.md`. The catchers hear v23's sound as well (`lq_heard()`, filled by `core.js`). `-DNEW` makes `t/dials.c` and `t/reach.c` measure only those, and `-DNEW='33, 59'` makes `t/match.c` measure those numbers and the Caught kit.

## Who has room

Nothing in the lists is greyed out. A fifth of Glag's bigger instruments, a second light pad or a second light kit takes the place of the part that had it, and that part goes to the closest player there is room for (`makeRoom()` in `page.js`). The page says so, and Undo brings it back.

On the SP-1 a tiny player's own place needs about 1 KB of RAM, and the test firmware with side C leaves about 8 KB. Tiny string is the exception: it needs the string memory of one of Glag's four channels, so it counts as one of them.

## The small room, and Size and Tail

`GL_ROOMS` (tuning pages only) adds a fifth room to `glag_space.h`: four short delay lines and two diffusers in one pass, inside the memory the others already have. In the whole engine it takes 6.6 points less than the Chamber (279.4 against 286.0 in the same harbor), so about 6 to 7 where the Chamber takes 13. By itself it is 3.6 against 10.1. It rings for 0.8 s at 40 % and up to 1.6 s at 100 %, at Tail in the middle.

Size (15 to 100 %) and Tail (a quarter to four times) work on every one of Glag's rooms. **They save no processor time and no memory**: the same delay lines are read however long they are. The saving is in the small room doing fewer steps. It has not run on an SP-1.

## The load over the whole piece

`sweep()` in `page.js` runs the first three minutes silently in a second copy of the player engine, at the present tempo, and draws half a second a column: the average, and the busiest 2 ms. New players are counted note by note. v23's own parts and the slim copies are spread over the notes they play from what `cpu/` measured for them, so there it is an estimate. "Hear it from" plays both engines silently up to that spot (`go` with `at` in `core.js`); fog's long swell is short of its full level for about 3 s after a jump.

"By cost" puts the parts that take the most first and lists the players from the cheapest up.

## Slim copies

Everything here runs at half v23's rate (24 kHz), in `slim/ls24.h` and `lt_slim.h`. The notes, envelopes, sweeps and levels are v23's.

- **Pitched parts** play one cycle of v23's own sound, recorded at up to six moments of a note and crossfaded. There are 55 instruments in 129 ranges of pitch, 31 KB of flash (`slim/lt_tab.h`). `slim/cap.c` captures the notes from v23, `slim/make.py` makes the table, `slim/cal.py` fits the levels, and `slim/cmp.c` with `cmp.py` compares the result with v23.
- **Drums, hats, wind, siren and hammer** are v23's own code at half rate.
- **Effects** are v23's at half rate, with fewer steps where that is not heard.

At x1, all slim, by the cycle model (`measured/z*.cyc`; v23 whole is 376 to 857):

| Harbor | v23 | All slim | | Harbor | v23 | All slim |
| --- | --- | --- | --- | --- | --- | --- |
| 0000 Room tone | 385 | 77 | | 1001 Fog | 857 | 133 |
| 0010 Wind | 376 | 68 | | 1010 Tide | 542 | 79 |
| 0011 Geiger | 426 | 83 | | 1011 Off-world | 633 | 90 |
| 0100 Umbrella | 651 | 97 | | 1100 Lamplight | 577 | 97 |
| 0101 Dripping | 454 | 80 | | 1101 Submerged | 780 | 110 |
| 0110 Glass | 567 | 72 | | 1110 Sequencer | 618 | 99 |
| 0111 Aurora | 378 | 61 | | 1111 Full bloom | 635 | 99 |
| 1000 Monolith | 734 | 112 | | | | |

So none of them fits in 66 points on slim copies alone. A few parts have to be left out or given to a stand-in. 13 to 17 points of each total are v23's note engine.

**What differs from v23.** Everything above 12 kHz is gone and the top octave below that is softer. Each part is within about 2 dB of v23 over its notes, mostly within 1. Slow movement inside a sound follows at most six moments instead of moving all the time. With every part slim, a few of the notes that chance decides fall at other moments.

**Memory.** A pitched range takes 3 KB of RAM while it plays, and a harbor has up to 21 of them, so on the SP-1 they would have to be read from flash. The slim echo takes 65 KB, the room 34 KB, the chorus 4 KB and the tape 2 KB. The test firmware with side C leaves about 8 KB of RAM, so **the slim echo and room are for listening only**. Glag's echo (5.6 points) and Chamber (13) are in the firmware already and cost about the same as the slim ones (4.8 and 12.6).

## Dials are heard at once

A volume is there in 20 to 30 ms, and the echo and the room of the part with it (`t/quick.js`), without a click (`t/click.js`).

- The page sends a slider's change first and draws after. The estimate works in slices of 7 ms (`t/drag.js` drags every slider on a slowed-down processor).
- What already rings follows the dials: `quadrants/tune_glag2.h` for the new players, in five bands, and `lt_tail()` in `lt_ms.h` for the volumes of v23's own parts. While nothing is turned, both do nothing.
- Parts that share a player each keep their own volume. The cuts are the player's, for all of them.
- The high cut and the low cut reach only as far as the instrument does with that part's notes (`t/reach.c`).

- A player that takes a part over in the middle of a note goes on with what that part holds: the pad's chord, a long note (`goOn` in `core.js`). Room tone's pad gets one chord at the start and never another, so without this a new pad there stayed silent.
- A part that rests plays its last note once more when it is changed (`hear` in `core.js`, `lt_hear()` in `lt_ms.h`).
- The page shows only dials that are heard. `t/ctx.js` turns each one in the harbor's full mix at x1, for slim copies and for new players (`measured/heard*.json`). Under 0.7 dB in every band it is left out, unless it is set already, or the part is soloed, turned up by 6 dB, or stands out more at another tempo.
- Shuffle, the stand-ins and Make it fit are weighed as a job of their own (`job()` in `page.js`), so a slider moved just before no longer cancels them.

Built in, none of this is needed: the levels are then simply the harbor's.

## Make it fit

It leaves out what is heard the least, one thing at a time, until the harbor is under 66 points on average and 86 at its busiest over the whole piece, at x1. It tries the small room before it drops a main part. The order: an echo that is not heard, parts 18 dB or more under the loudest, notes beyond the first (two for a chord), v23's smaller effects, then the other parts. Whatever turns out not to have been in the way comes back. If the last two parts are still too much, the main parts stay and the page says so. After Cheap stand-ins, 13 of the 16 harbors fit this way. Fog, lamplight and submerged don't, and want lighter players first.

A part that is left out costs nothing in the estimate, unless another part shares its player. The busiest moment of the slim copies is drawn straight between the two that were measured, with all of them playing and with none.

## The code: one line per harbor

    QC1|0110C|arp=Vibes,match+11,-2dB|comp=Ribbon,match+11.5|off=pad|cpu=55/63

- `QC1`, then the harbor's faders and the side.
- Then the parts that differ from v23: `pad low arp mel ans bass comp more kit hats wind siren hammer`, and in `0001` Glag's channels `ch0` (kit), `ch1` (bass), `ch2` (trumpet), `ch3` (sax).
- `off=`: v23's parts that are left out.
- `cpu`: the page's estimate at x1, the average and the busiest moment, in points of the cycle model. The limits are 66 and 86. The heavy part of a harbor that still has any of v23's own is v23's effects.

| Item | Meaning |
| --- | --- |
| a name | Who plays it: a voice of Glag's, a light pad of `airs.c`, or a kit |
| `with arp` | It shares that part's player |
| `slim` | The slim copy of v23's part. For wind, siren and hammer with nothing else of v23's left it is a copy in the player engine (`lq.c`). Older codes say `light copy` |
| `match-6.2` | The lift in dB that made it as loud as v23's part on the same notes, 14 at most. It is in the sound already |
| `-3dB` | The volume on top of that |
| `off` | Silent |
| `lp1340`, `hp120` | High cut and low cut in Hz |
| `oct-1` | Octaves up or down |
| `tone`, `len`, `echo`, `room`, each `+0.10` | Added to that player's own |
| `chr0.40` | The voice's character |
| `rot1`, `rot2` | The drums trade places |
| `notes2` | At most that many notes at once; the oldest gives way |
| `world=echo+0.2,room-0.1` | Echo and room as a whole |

`fx=` lists the effects that are not v23's own, as `fx=echo:glag,room:chamber,drive:fuzz*3,time:1/8.`:

| Effect | Choices besides v23's |
| --- | --- |
| `echo` | `slim`, `glag` (its tape echo), `none` |
| `room` | `slim`, `none`, Glag's rooms `chamber`, `hall`, `shimmer`, `bloom`, and `small` |
| `size`, `tail` | Of Glag's room or the small one: `size:80` in %, `tail:1.74` times as long. Left out where they are as made |
| `chorus` | `slim`, `juno`, `none` |
| `tape`, `glue` | `slim`, `none` |
| `drive` | `slim`, `chebyshev`, `overdrive`, `fuzz`, `xor`, `none`; `*1` to `*4` is how much, 2 when it is not said |
| `time` | How long Glag's echo is: `1/8` to `1/2` with or without a dot, `1bar`, `2bars`, or `string` |

## Where the numbers come from

- **v23's own parts:** the whole page build on the cycle model (`cpu/`), 20 s of each harbor at x1 and 8 s at x1/8 and x8. v23's `DEVICE_BUDGET.md` found 332 to 746 points for its smaller device build.
- **The new players:** `tune_cost.h`, as on side A, plus 36 for Glag's echo, room and output. The copies of wind, siren and hammer in the player engine (2.2, 0.7 and 0.7) are estimates.
- **Slim copies and effects:** `cpu/slim.sh`, a few seconds of each harbor. `x*.cyc` is v23 with its effects told apart, `z*.cyc` all of it slim, `g*.cyc` Glag's echo and rooms. The totals above have not been run on an SP-1, where Glag took about 1.45 times what the model says.
- **v23's note engine:** 13 to 14 points when nothing else of v23 is left, measured. Side C's rules do the same work in 3.2. `0001` needs none of it, because Glag plays its own piece.
- **Loudness and nearness:** `t/match.c` plays 30 s of each part's own notes on every player. Loudness is LUFS. Nearness compares twenty bands and the shape of the level.
- Weigh a line on the model before building it in.
