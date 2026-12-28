# RAM first, then side C that keeps changing

Decided on 2026-12-28: side C's pieces make up their notes as they play, as in the tuner, and no longer loop recordings. That needs about 7 KB of RAM for the harbor that plays, the same again for the next one, and 3 are free, so the RAM comes first. What each piece is made of: `RECIPES.md`. Nothing here has run on an SP-1.

## 1. RAM

Sizes from the source of test bin `6dcdec0`; what is touched, from 518 runs on a computer (every harbor on both sides, every stop, punch-ins, open water, trips). In this order:

| Step | Frees, bytes | What | Mind |
| --- | --- | --- | --- |
| Never touched | 10,876 | `qd_glag`: the chord oscillator's `buf.3` and `sy_tab`, both choruses `shc_ring` and `kit_cho`, the kit table `KMP` | nothing used them in any run |
| Tour and log | 5,932 | the tour's results 2,860, the boot log from 4 KB to 1 | in a bin with the tour both stay |
| Sine table | 16,388 | `SIN` as a table made at build time, in flash | about 1 point on average, 2 at most, umbrella the most: estimated from its reads, and the model doesn't know the flash's wait. If the SP-1 shows more than 2, back to RAM |
| Strings and Kits | 14,624 | two string blocks and two Kits for Glag's four voices, handed out and given back | the riskiest. On 5 of 258 trips two string blocks were in use at once |
| Sound thread's stack | 1,024 | 5 KB to 4 | the user's log shows 1.9 KB never used. Last |

The echo tape, the room and the textures' block stay as they are: shrinking those is heard. Of what is freed the note rules take about 14 KB (two sets of their state, below), and at least 8 KB stay free on purpose.

## 2. The note rules

**Where the join is.** `sidec.c` reads records from flash (`record()`: `R_NOTE`, `R_HIT`, `R_CHORD`, `R_KNOCK`, `R_MOVE`, `R_SET`, `R_MARK`). Let v23's rules write the same records into a small ring, a little ahead of time. Players, `rows.h` and everything after them stay as they are, and `notes.bin` leaves the firmware (203 KB of flash). `notes.json.gz` stays here for comparing.

**What to bring over.** The composer `living_lfo.c` whole (62.7 KB at -O2, 52.8 at -Os, 16 of it one table). From `ll_synth.c` only what decides: `step()` (22 KB), `ls_event()`, `comp_chord()`, `fill()`, `berlin()`, `song_control()`, `pad_targets()`, and the few movements in the tuner's `lt_ms.h` (pad swell, gust, siren, group levels, opening filter), at the rate `R_MOVE` has now. In the tuner every note, drum, chord and movement passes through `lt_event()` and `lt_ctl`, so those calls mark all the places.

**What to leave behind.** `control()`, `timbres()`, `load_update()`, envelopes, filters, effects: v23's sound, which side C doesn't use.

**Load.** Measured on the cycle model with every one of v23's parts let go (Geiger, fog, tide and full bloom at x1, 15 seconds):

- Everything together 21 points. Nearly all of it is the sound left behind.
- Deciding happens in the tick of 10 ms, 4.3 to 4.6 points together with `timbres()` and the like. The rules alone are not measured; do that first. Aim for 4 points at most.
- **It comes in lumps.** An ordinary tick is 27 to 28 thousand cycles in one go, the largest 44 thousand: a third of a block of 2 ms. Fog and full bloom already reached 88 and 86 % in their worst blocks on the SP-1. So the rules never run in the sound thread. They run below it, a step or more ahead, and the sound thread only takes what is due from the ring. A late step waits; it is not made up for in a burst.

**Spread over the crossing.** Arriving is the other lump: the new deal, its first bars, and every instrument set up at once. Turning over already took one block of up to 128 % on the SP-1, with stored notes. The way there is the time to do it in:

1. Two sets of the rules' state, 7 KB each: the harbor that plays, and the one the sliders are heading for. The harbor that plays goes on composing and always comes first; turning back costs nothing.
2. As soon as the first player changes hands (38 % of the way), the other harbor is dealt and its first two bars are composed into a ring of its own, in the gaps the sound thread leaves. Two bars should take under a second (worked out from the tick's cost, not measured). If the sliders head elsewhere, start over.
3. Setting up goes in turns, one instrument or effect a block, while the old harbor is only still heard in its echo, room or glue. `take()` does it all in one block today.
4. If a pull is so quick that the two bars aren't there at the bar line, the old harbor's echo or held room carries one bar more and the new one comes in on the next. It never starts half-made.

Turning over with the rocker has no way there: the deal starts at the press, and the wait for the bar line is its time. The same rule 4 holds.

**Which notes.** The tuner starts each harbor from seed 7 + harbor number (`settings.json`: `seed`, `k`, `at`). That one deal is what was tuned, so turning over always begins with it. After that v23's rounds as they are: 4 minutes each, bolder three times, home at minute 16.

**Speeds.** The rocker's stops as now, but the rules run at that speed instead of a stored loop for each.

**Thirteen pieces.** `1010` tide is new (`codes.txt`, `settings.json`): turned over like the others, its level that of side A's harbor. Its chords are written by hand and stay exactly as they are: same order, same lengths, changes an eighth early.

**The fix.** `lt_tick()` in `../../living_lfo/tuner/lt_in.h` used to lose a note begun in a tick's last millisecond. Take the version on this branch. The stored loops lack those notes, so compare with the tuner, not with the loops.

**Levels.** `trims.json` softens single stored notes, which no longer exist. In its place one ceiling on velocity for each part, worked out beforehand from the tuned deal and three others, and where that isn't enough the piece a little lower. Monolith, dripping and full bloom need it. Nothing that measures loudness runs on the chip.

**Off-world's arpeggio** is silent in the tuned deal and comes in after minute 4. It has no voice in the tuner, so it stays out until one is chosen.

## What must hold

- All thirteen at x1, first 2 minutes: the same notes at the same moments (within 10 ms) as `recipes/host.c` gives for the tuned deal. One more comparison across minute 4 for tide, fog and umbrella.
- Side A sounds as before.
- Turning over and arriving: no block over 100 % on the SP-1, where it was 128. No more notes at once than either harbor has.
- On paper under 66 points on average and 86 in the worst block; on the SP-1 no late block.
- No click or stuck note where a round begins or a harbor turns over.
- The flashing rules as before: nothing below 0x20000, page 0xFF untouched, the power gestures kept.

## How much to test, and what to hand over

Only what changed. Two commits, the RAM and the rules, but one test bin for both, so that the user flashes once. Its tour: side C's thirteen at x1 first, then x4 and 1/8, then the five trips with two string blocks, with the sine table's cost readable by comparing side A's umbrella and Everything with the last log. Under 30 minutes, the table printed after each part.

If the rules turn out to need more than 10 KB a set or 4 points, stop there, hand over the RAM savings with the loops as they are, and say what is in the way.

## Not in this

Geiger's six steps, a new meaning for the rocker's stops, other deals on the rocker, recordings in flash. None of these is decided.
