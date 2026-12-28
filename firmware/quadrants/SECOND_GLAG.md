# The two harbors a second Glag plays

Last Ferry Home at 0111 (number 10), where the SP-1 has Heavy dub, and Glass Tower, Lamp Lit at 0110 (number 14), where it has Dub. **On the
page only, since 0.17.** They need a second Glag beside the instrument's own, and the SP-1 has room for one; Heavy dub and Dub are still in
the source and in the firmware file. Nobody has listened to either here, and neither has run on an SP-1.

They came from side B, a second set of sixteen harbors that the page had from 0.15 to 0.20.1. 0.21 took it out, with the "••" double tap that
turned to it. It is in this repository's history, up to `f2bf5d6`.

| Code | | Begins as Glag's | Bright | Dark | Lands on |
|---|---|---|---|---|---|
| 0110 | Glass Tower, Lamp Lit | Glass Tower | D major, 112 | B minor, 69 | vibes, upright, Rhodes, pad |
| 0111 | Last Ferry Home | Lesnoto Brass, seed 4258188276 | G minor, 75, in 7/8 | G minor, 54, in 4/4 | brushes, upright, Prophet, trumpet |

Each starts bright, and at 1/4 it is let go and falls into a dark room. The way into one, and out of it, is four bars over two pivot chords:
the first shares its notes with both keys, the second belongs to the new one, and the echo and the reverb are wide open.

| Slider | Last Ferry Home, 0111 | Glass Tower, 0110 |
|---|---|---|
| F1 | down; up, the trumpet is louder, and in the dark its phrases are fuller | down; up, the two Glows are louder; in the dark the vibes, with fuller phrases |
| F2 | up; down, the drums are quieter | up; down, the harp is quieter; in the dark the Rhodes |
| F3 | up; down, the saxophone is quieter; in the dark the Prophet | up; down, the strings are quieter; in the dark the pad |
| F4 | up; down, closer and drier | down; up, more echo and room |

Down does not silence a part: it goes to 0.3.

**The rocker.** 1/4 lets them go. 1/8 is the dark room with its last voices, slower. At 1/2 the Ferry's brass gets farther away, and the Tower's
lines go dark one by one. At x2 and x4 the Ferry's brass and bass are chopped, and the Tower's lines slip a step apart and weave. Back above 1/4
it crosses, over four bars, to a fresh bright start. [x8](README.md#x8) is as in the other harbors. The sketches had none of this but the letting go.

**Glass Tower's low arp**, Glag's sequencer until 0.19, is on Glag's harp. The notes, their steps and the other three lines are the same. The harp
is plucked as softly as it goes, on one side as the sequencer was, at the same loudness. It has less under 90 Hz and more above 1.4 kHz than the
sequencer had. Four strings may ring at a time (`SEQ_STRINGS`), and in the SP-1 version two.

## The SP-1 versions

New in 0.18: the page has a switch between the SP-1 version and the full one, which works while the piece plays. Both play the same notes, with
the same dice, the same players and the same room; the switch takes 25 ms. The SP-1 version is the same sums done in fewer steps (`gl_lean` in
`glag_engine.c`). What differs in the sound, against the full version, over 40 s of the bright part:

- Last Ferry Home: nothing over -54 dB under the music.
- Glass Tower: its two Glows are worked out at 12 kHz and come 0.1 to 0.2 ms later; each octave band of the whole is within
  0.2 dB. When a chord cannot be foreseen, the strings take up to 12 ms to find their notes, and start that much later.

What it costs, on the model of the processor. 1 is 1 % of 64 MHz; the heaviest harbors of 0.12 were kept to 57.5 on average
and 67 in the worst 2 ms, and a real SP-1 reads about 1.45 times the model. These are the pieces by themselves plus 2.2 for the
rest of the instrument, as if the SP-1's one Glag played them. (Glass Tower with the sequencer, weighed over the same seconds as here with the
harp: 58.0 and 65.9 at x1, 57.8 and 63.1 at x4.)

| | average | worst 2 ms |
|---|---|---|
| Glass Tower, bright, x1 | 58.1 | 64.7 |
| Glass Tower, bright, x4 | 56.4 | 61.6 |
| Glass Tower, let go | 54.6 | 59.7 |
| Last Ferry Home, bright, x1 | 51.9 | 62.8 |
| Last Ferry Home, let go | 58.4 | 65.0 |

Not in the firmware, and not run on an SP-1. There the one Glag would have to play them, as it plays City to Noir (`noir.c`).

## How it works

`side.c` is the way over and the clock. While one of the two plays, none of the sequencer runs, and the first Glag plays nothing but the pivots.
`descents.c` is the second Glag, whole, built only with `QD_DESCENTS`, which only the page sets. `descent.h` is its conductor: who plays, how
loud, in which key and how fast, on the curves of Glag's City to Noir. `descents_names.h` gives the second Glag's functions other names.

- **Against the sketches they come from.** On its own clock each was the same, sample for sample, through its bright half, the pivot and the way
  down, and to within 5 steps of 32,768 where the Prophet plays (Quadrants' quicker Prophet). That was before the harp in 0.19.
- **In Quadrants** it follows the instrument's clock. The part is the same, but the arrival changes the tempo for the first bars, and that can
  make its dice fall another way.
- **Bright until let go.** The sketches let go by themselves after 16 bars and end. Here it waits for the rocker, and the dark room goes on.
