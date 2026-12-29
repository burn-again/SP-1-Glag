# Harbor tuner

A page for choosing who plays each part of a Quadrants 0.22 harbor on side A, with volume, cuts and drum kits. The notes, chords and tempo stay as they are. It gives a line of code per harbor to build in.

`tuner.patch` is its source, on top of Quadrants 0.22 (`dd2b01e`):

    git apply firmware/quadrants/tuner/tuner.patch
    sh firmware/quadrants/web/build_tuner.sh      # -> firmware/quadrants/web/buildt/tuner.html

Everything is behind `QD_TUNE` and `GL_HOST_TUNE`. Without them the firmware and the Quadrants page compile as before; side C's own code then plays sample for sample as without the patch.

Untuned, the page's engine is the 0.22 page's, sample for sample: 15 seconds of all 16 harbors at x1, at x4, and at 1/4 with F2 halfway.

## Dub and Heavy dub

At `0110` and `0111` the SP-1 plays Dub and Heavy dub, and the Quadrants page Glass Tower and Last Ferry Home. The tuner has both. A harbor on the map opens on the SP-1's (`side_as_sp1()` in `side.c`), and three buttons go between it and the two halves of the page's. Each has settings of its own: sets 38 and 39 in `tune.c`, `0110A-sp1` and `0111A-sp1` in a code.

## The code: one line per harbor

    QT1|1110A|arp=Kalimba,-6dB,lp1340,oct-1,lv0.49|drums=Tiny 1-bit,rot3,turn4,lv0.82|pad=Melodica,lv0.31|cpu=50/65

- `QT1`, then the harbor's sliders and side. `1001A+1011A` is Doom strums, bouncing: one harbor in two places. `0110A-dark` and `0111A-dark` are the second halves of Glass Tower and Last Ferry Home, `0110A-sp1` and `0111A-sp1` are Dub and Heavy dub.
- Then the parts that differ from 0.22: `arp`, `drums`, `pad`, `texture`. In the two descents they are Glag's channels, with their role for the reader: `ch2(Line)`.
- `hammer=-6dB` or `hammer=off`: the blows far away in Room tone, Hammer room and Doom (`room.c`), against the original's.
- `room=small,size70,tail1.74,more+0.2`: the harbor's one room, all of it optional. Which (`small`, `hall`, `shimmer`, `bloom`, `none`; by itself Glag's Chamber), its size in %, how many times as long it rings, and more or less of it.
- A part that never sounds in that harbor, and a dial that does nothing for the chosen instrument, are left out of the line.
- `cpu` is the page's estimate at x1 (a dark half: at 1/4), with the sliders where the reader has them: the average and the worst 2 ms block, in points of the cycle model. The limits are 66 and 86.

What a part can say, all of it optional:

| Item | Meaning |
| --- | --- |
| a name | Who plays it: one of Glag's voices as in `GL_VOICE_NAME`; for a pad also a light pad of `airs.c`; for drums a kit; for a texture its kind. Without a name the instrument is the harbor's own |
| `off` | The part is silent |
| `-3dB` | Volume against the original's. An instrument that was changed is matched to the old one's loudness first |
| `lv0.49` | The level for its preset's table that does the same, match and volume together (loudness goes as the level's square). Not given for textures and descents. Use this one, not the dB as well |
| `lp1340`, `hp120` | High cut, 12 dB an octave, and low cut, 6 dB, in Hz |
| `oct-1` | Octaves up or down |
| `tone`, `len`, `echo`, `room`, each `+0.10` | Added to that channel's tone, length, echo send and reverb send |
| `chr0.40` | The voice's character, in place of its own |
| `rot1` to `rot5` | The drums trade places: 1, the kick's rhythm on the snare, the snare's on the hats, the hats' on the kick; 2, one place further; 3, moves on every bar; 4, every four bars; 5, thrown afresh every bar |
| `turn4` | The drums' rhythm begins that many sixteenths on |

Kits: Glag's Kit in its 15 tunings (Glag, Cumbia Bell, Brush Boom, Brush Comb, Brush Comb Wet, Drill Shimmer, Soggy, Chip Vespers, String Drum Mass, Rungler Rain, Bead Machine, 1-bit Funeral, Rule of Three, Lich Canvas, Brush Ring), Lite Kit, Brushes, Pulse, the 14 light kits of `kits.c`, and eight tiny ones that are new here (`TINY[]` in `kits.c`), made from sounds `kits.c` already has.

## Tiny hits with a pitch, and players made of what just played

`firmware/quadrants/tune_hits.h` (in side A's `tuner.patch`) gives Glag sixteen more voices, on both tuning pages only (`TN_HITS`, set in `qd_glag.c`). They go through its channels like any other voice.

| Voice | Points for one note at a time | |
| --- | --- | --- |
| Tiny skin, bar, low drum, triangle, chip, 1-bit | 1.5 to 2.2 | `kits.c`'s tiny sounds and TINY's ideas (the drum kits by Lich), played on a pitch |
| Tiny drop, iron, beads, rungler | 0.9 to 3.1 | The same, with a loose pitch |
| Tiny bell, string, breath, gendy | 3.6 to 5.0 | Breath and gendy are held as long as the note |
| Caught notes | 6.9 | A wave of the last 0.34 s heard, once per period of the note. 8 KB |
| Caught kit | 5.2 | Kick, snare and hats made of the same |
| Grains | 4.2 | Glag's own, reading the last 4 s. On the SP-1 it reads Glag's echo tape; the page has a tape of its own for it |

The points are the page's averages over the 44 parts of side C that all of them can play; Glag's Marimba takes 1.9 there and its Kalimba 1.5. The catchers never hear themselves (`hits_own()`), keep the last sound while nothing plays, and start with a breath of noise. None of it has run on an SP-1.

## The room, the graph and the sort switch

They are the same as on side C's page: see `firmware/living_lfo/tuner/README.md`.

- **Small room, Size, Tail**: `gl_rooms()` and `gl_rooms_kind()` in `glag_space.h`, behind `GL_ROOMS`. `rooms()` in `tune.c` sets them for both Glags. The small room takes about 6.4 points less than the Chamber; Size and Tail save nothing.
- **Load over the whole piece**: three minutes at the present stop, with the sliders where they are, by a third copy of the engine that makes no sound (`est_col()` in `tune_est.c`, `sweep()` in the page). "Hear it from" starts a fresh copy and plays it silently to that spot, so the notes fall where the graph shows them.
- **Sort: by cost**: the parts that take the most first, the players from the cheapest up.

## What the firmware needs for a line

- `room`: the small room is `sm_block()` in `glag_space.h`; build with `GL_ROOMS` and set `space[GL_SP_REVERB]` to 4. It needs no memory beyond the reverb's own.
- A name, `lv`, `oct`, `tone`, `len`, `echo`, `room`, `chr`: numbers in the harbor's and presets' tables. If two harbors share a preset, the harbor needs its own row.
- `rot` and `turn`: `tune_hit()`, `tune_strike()` and `tune_turn()` in `tune.c` show where.
- `lp` and `hp`: Glag has no such filter on a channel. `tune_filter.h` is one. It costs about 1.5 points for a high cut and 1.1 for a low cut, and twice that on a stereo voice. Turning `tone` down instead is free, but not the same.
- A tiny kit: its row in `TINY[]`.
- `hammer`: one factor on the blow's level in `room.c`.
- Room tone's pad has two loops, and Off-world's saws are a source of their own (`offworld.c`). A new instrument there takes over both loops, or the saws' four notes: `tune_second()` and `tune_chord()` in `tune.c`.
- `rot` in Last Ferry Home: Glag keeps that piece's written pattern whatever `rot_r` says. The page passes it by (`te_krot` in `glag_kit.h`).

## What the page does that the firmware need not

At a swap it fades the old sound out in 70 ms, stops Quadrants' own drums, pads and saws, and clears the echo, the reverb and the held textures of both Glags (`cuts()` and `forget()` in `tune.c`, `gl_tune_wipe()`). Built in, a harbor has only its new instrument, so there is nothing to stop.

## Dials are heard at once

- A slider's change goes to the engine first, and the page follows. The estimate works in slices of 7 ms, so that it never holds a slider up.
- What already rings follows too. `tune_glag2.h` keeps, in five bands, how much of the echo and the reverb came from which part and with which dials, and scales what comes back to the dials as they are now. While nothing is turned it does nothing, sample for sample. What a harbor does with its own sends does not count as a dial.
- The high cut and the low cut reach only as far as the instrument does (`web/reach.txt`, from side C's `t/reach.c`).

Built in, none of this is needed: the levels are then simply the harbor's.

## What each harbor has

`web/tuner_has.json` says which parts can be heard in each harbor, what a slider brings in, and which dials change each instrument or kit there. `web/tuner_has.js` measures it. A dial counts if it changes the part by 0.25 dB or more on average. The page shows no others.

## How far to trust the CPU figure

`tune_est.c` adds up what each instrument, note and hit was weighed at on the cycle model (`tune_cost.h`). Against 23 full runs of the model, most with swaps, it was out by 1.0 points on average and 4.8 at most; its worst block by 3.8 at most. With a slider raised, in four more runs, it was out by 1.8 at most, and its worst block by 3.1. That was 0.19. Against six full runs of 0.22 at x1 it is out by 2.9 on average and 5.6 at most, with Doom strums and City pop too high. The descents were not checked, because they only run on the page.

The page also says what the SP-1 should read. With 0.21 that was 1.10 times the points on average and 1.16 times in the worst block. For 0.22 the page takes 4 off, for the code that now runs from RAM, and on the SP-1's own speaker another 2.2. Both come from the model. Weigh a line on the model before building it in.
