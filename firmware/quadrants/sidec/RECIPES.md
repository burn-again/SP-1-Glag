# Side C's recipes

What makes each tuned harbor sound the way it does, so that side C can keep changing as it plays and not loop recordings. Read from v23's source (`living_lfo.c`, `web/ll_synth.c`) and measured on its note writer: every note of each harbor at x1 from the deal it was tuned with and from eleven others (`recipes/run.sh`, `recipes/an.py`). Nothing here has run on an SP-1.

## The same four steps everywhere

1. **Written**: key, tempo, chords, which parts there are and each part's rules.
2. **Dealt on arrival**: the note source (sine, riemann, zeta; logistic only later), the modulator's shape, the gaps, who plays with whom, the loop's length (5, 6, 7, 8, 12 or 16), and in the melodic harbors the arc, register and rests. This decides how busy a line is, or whether it plays at all.
3. **Rolled per note**, from the chord that sounds. A note comes back at the same place two bars later in 0 to 5 cases of 100, basses and comping aside.
4. **The voices of the tuning**: octaves and how many notes at once decide what of it is heard.

After 4 minutes a harbor leaves its deal in three bolder rounds of 4 minutes and is home at minute 16, with the same character and new notes.

**The tuner always starts from seed 7 + harbor number.** That one deal is what was tuned, so it has to be each harbor's home.

## Per harbor

"In most deals": the same note at the same moment in at least 6 of 11 others, over the first pass. Busyness is notes a minute, the tuned deal first, the others in brackets.

| | Written | Dealt and rolled | The tuned deal |
| --- | --- | --- | --- |
| 0000 room tone | D minor held, no beat; the room comes and goes in 26 s | crackle 59/min (45-59); knocks 1.33 s apart in groups of 3, 4 or 6 | minutes 12 to 16 on G |
| 0010 wind | Emaj7 F#7 C#m7 F#7 G#m7 F#7, 12 s each; A# becomes A every second pass; one gust per two chords | nothing | - |
| 0011 Geiger | F#dim, Gm, 16 s each; kick on steps 1, 4, mostly 9; snare 5, mostly 11 | plucks; the bass's chord note; every 4th bar a turn in 7 of 10 | low 55 (0-29, silent in 10 of 11), high 165 (86-230) |
| 0100 umbrella | sequencers of 5, 7 and 16 notes; a held root a bar; filters open from mid-bar; no drums | which of three progressions; the notes; the divisions change hands every 4 bars; at a chord one step changes in 35 of 100 | Em C D Em, 10 s each |
| 0101 dripping | Am, Dsus4, 3 bars each, 74 BPM; one drop; off-beat chords (90 % in most deals) | bass: one of four two-bar riffs every 4 bars; held breaths; turns; dub throws | low 14 (0-7), high 46 (22-68) |
| 0110 glass | F C Gb F, 12 s each; hirajoshi, in, insen, in, a pass each, F and C stay | every note; the ribbon repeats the last 3 or 4, two octaves down, as they were or inverted, 1 to 3 times as long | the busiest: 127 (32-125) |
| 0111 aurora | Ab Gb Dbm Ab, 20 s each; no part plays the chords | every note; the ribbon in contrary motion | sparse: 14 (0-58) and 41 (20-174) |
| 1000 monolith | C# D F#m D C# A Bm D, 16 s each; the bass on each new root | the bass's steps between, from four falling lines; drums about 6 in 10 at each place | line 15 (0-23, silent in 7 of 11) |
| 1001 fog | Bbm with a line falling Bb A Ab G, Ebm7 F7b9, Bbm11, Gbmaj7, Ebm7 F, 128 s; kick 1, snare 3 | melody by motif, answer and rest; approach notes; ghosts | two lines at 7 (0-8, both silent in 4 of 11) |
| 1010 tide | C#m9 Bm D A/C# C#m/E Bm11 F#m9 A, 60.5 s, changes an eighth early; a bass note a bar (83 % in most deals) | a fourth below the root in half of every second bar | key +2 from minute 8, +5 from 12 |
| 1011 off-world | a bass note a bar; music box phrases of 7 or 8, 8 to 15 s apart | which progression; the phrases' notes; the melody | B G#m E F#sus F# (7 of 11 others too); no arpeggio (0-43) |
| 1100 lamplight | Gm Cm D7, 10, 5 and 5 s; kick 1 and brush | upright: one of five two-bar lines, approach notes; melody and its flute echo | - |
| 1111 full bloom | the song form, 144 s; the drums (96 % in most deals) | verse and chorus progressions; everything pitched | verse I VII7 iii VI7 ii V7; sequence 279 (0-282) |

What a tuning leaves out by its note limit, from the player's code: a pad with `notes2` plays the chord's lowest two notes, so tide and monolith are root and fifth (tide's two inversions a sixth). Fog's falling line is in the pad's fourth note and in the comping; at `notes2` the comping plays its A and Ab and drops the G.

Off-world's arpeggio has no part in the tuner, because the tuned deal starts without it. It appears in minutes 4 to 8 and needs a voice or has to stay out.

## The tuner lost notes until 2026-12-28

`lt_tick()` in `../../living_lfo/tuner/lt_in.h` threw away a note that began in the last millisecond of a 10 ms tick. Lost over 20 minutes at x1: tide 95 % (its bass stopped after 56 s), glass 13, monolith 5, dripping, aurora and full bloom 4, fog 3, lamplight 2, the others none. Drums and chords were not affected. v23 itself has no such fault. `notes.json.gz` was recorded before the fix and lacks these notes, and so does the test bin made from it.
