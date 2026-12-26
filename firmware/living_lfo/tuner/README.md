# Side C tuner

A page with the sixteen harbors of the Living LFO v23 in their full sound, `0000` to `1111`. Each part can be handed to a cheap player from Glag or Quadrants, while the page counts what the SP-1's processor would have to do. The notes, chords and tempo stay v23's. It gives a line of code per harbor to build in.

It is built on top of Quadrants 0.19 (`f2431af`) with side A's `firmware/quadrants/tuner/tuner.patch`. That tree still has v23's own engine and page unchanged. With this folder copied into it:

    git apply firmware/quadrants/tuner/tuner.patch
    cp -r firmware/living_lfo/tuner/measured firmware/living_lfo/tuner/build
    sh firmware/living_lfo/tuner/build_c.sh       # -> firmware/living_lfo/tuner/build/side-c.html

The page is put together from the measurements in `measured/`. What takes them again: `t/reach.c`, `t/survey.c`, `t/poly.js`, `t/shed.c`, `t/dials.c`, `t/match.sh`, `cpu/all.sh`, `cpu/after.sh`, `cpu/extra.sh`. The checks: `t/same.c` and `t/wsame.js` (untouched it is v23), `t/swap.js` and `t/click.js` (no clicks), `t/hang.js` (nothing keeps sounding), `t/stand.js`, `t/use.js` and `t/look.js` (the page itself).

## Two engines in one page

- **L** is v23, all of it, with hooks (`hook.py` puts them into a copy of `ll_synth.c`; `lt_*.h`, `lt_page.c`, `lt_glag.c`). Untouched it is v23 sample for sample. A part that is let go is no longer worked out, and its notes and swells come out as events instead.
- **Q** plays them: Quadrants' Glag with four channels, one light pad and one light kit (`lq.c`). It sits idle until something is swapped.
- `core.js` runs both in an AudioWorklet and adds them.

When the last part of v23's own goes, its chorus, delay, reverb and tape stop, and so does the work that only served them.

v23 has a governor that drops layers by its own estimate of the load. With parts let go it would count too few and bring layers back, so it then follows what it did in that harbor with everything there (`lt_shed.h`).

## Dials are heard at once

A volume is there in 20 to 30 ms, and the echo and the room of the part with it (`t/quick.js`), without a click (`t/click.js`).

- The page sends a slider's change first and draws after. The estimate works in slices of 7 ms (`t/drag.js` drags every slider on a slowed-down processor).
- What already rings follows the dials: `quadrants/tune_glag2.h` for the new players, in five bands, and `lt_tail()` in `lt_ms.h` for the volumes of v23's own parts. While nothing is turned, both do nothing.
- Parts that share a player each keep their own volume. The cuts are the player's, for all of them.
- The high cut and the low cut reach only as far as the instrument does with that part's notes (`t/reach.c`).

Built in, none of this is needed: the levels are then simply the harbor's.

## The code: one line per harbor

    QC1|0110C|arp=Vibes,match+11,-2dB|comp=Ribbon,match+11.5|off=pad|cpu=55/63

- `QC1`, then the harbor's faders and the side.
- Then the parts that differ from v23: `pad low arp mel ans bass comp more kit hats wind siren hammer`, and in `0001` Glag's channels `ch0` (kit), `ch1` (bass), `ch2` (trumpet), `ch3` (sax).
- `off=`: v23's parts that are left out.
- `cpu`: the page's estimate at x1, the average and the busiest moment, in points of the cycle model. The limits are 57.5 and 67. The heavy part of a harbor that still has any of v23's own is v23's effects.

| Item | Meaning |
| --- | --- |
| a name | Who plays it: a voice of Glag's, a light pad of `airs.c`, or a kit |
| `with arp` | It shares that part's player |
| `light copy` | Wind, siren or hammer, made cheaply (`lq.c`) |
| `match-6.2` | The lift in dB that made it as loud as v23's part on the same notes, 14 at most. It is in the sound already |
| `-3dB` | The volume on top of that |
| `off` | Silent |
| `lp1340`, `hp120` | High cut and low cut in Hz |
| `oct-1` | Octaves up or down |
| `tone`, `len`, `echo`, `room`, each `+0.10` | Added to that player's own |
| `chr0.40` | The voice's character |
| `rot1`, `rot2` | The drums trade places |
| `notes2` | At most that many notes at once; the oldest gives way |
| `world=echo+0.2,room-0.1` | The new players' echo and room as a whole |

## Where the numbers come from

- **v23's own parts:** the whole page build on the cycle model (`cpu/`), 20 s of each harbor at x1 and 8 s at x1/8 and x8. v23's `DEVICE_BUDGET.md` found 332 to 746 points for its smaller device build.
- **The new players:** `tune_cost.h`, as on side A, plus 36 for Glag's echo, room and output. The light copies of wind, siren and hammer (2.2, 0.7 and 0.7) are estimates.
- **v23's note engine:** 13 to 14 points when nothing else of v23 is left, measured. It would be worth making lighter before a harbor is built in. `0001` needs none of it, because Glag plays its own piece.
- **Loudness and nearness:** `t/match.c` plays 30 s of each part's own notes on every player. Loudness is LUFS. Nearness compares twenty bands and the shape of the level.
- Weigh a line on the model before building it in.
