# Open water

What happens between two harbors, when a slider is somewhere between its ends. In test firmware only, built with `-DQD_SIDEC=1 -DQD_OPEN=1`;
the released firmware and the page do not have it. With all four sliders at an end, everything is as it is without. The plan this follows is
`sidec/OPEN-WATER.md` on the branch side C was tuned on.

## The rules

1. **Home keeps the song.** Its key, chords, tempo and notes stay until all four sliders are in another harbor.
2. **Every setting leans, all the way**: levels, filters, lengths, and how much goes into the echo and the room.
3. **The players change one at a time**, on a bar line. The pulled slider's part goes first, a little before halfway (38 %), and the part home is best known
   for last (86 %). Pulling back undoes it.
4. **Nothing just stops.** A player gets softer and sinks into the echo and the room for a bar; the one that takes over starts out of that, soft.
5. **The middle has a glue**, on from a quarter of the way to three quarters, strongest halfway.
6. **The middle does not overload.** With one slider partway everybody may play. With two, three and four partway it is three parts, two and one, in turn. Where it
   would still be too much, one or two of them have a bar off.

The echo swells up to a ceiling (0.88 of its feedback) and never runs away. A held chord is struck again when its chord changes. A new player is no louder than the
one it takes over from.

## The glues

By the slider, and whichever harbor it starts from; both ways the same.

| Glue | What it does |
|---|---|
| echo swell | what plays goes into the echo, more and less over two bars |
| remix | the bar cut into eighths and put in another order |
| echo slice | the last beat of a bar round and round, in slices of 4, 2, 3 and 1 sixteenths |
| frozen chord | chords held out of what has just played |
| held reverb | the room holds a chord, and lets it go for the next |
| grains | small pieces of what has just played |
| tape haze | the same at half its speed, an octave down |

| Slider | the harbors it joins, and the glue |
|---|---|
| F1 | 0000–1000 echo slice, 0001–1001 echo slice, 0010–1010 echo swell, 0011–1011 held reverb, 0100–1100 remix, 0101–1101 grains, 0110–1110 echo swell, 0111–1111 tape haze |
| F2 | 0000–0100 echo swell, 0001–0101 echo slice, 0010–0110 echo swell, 0011–0111 tape haze, 1000–1100 remix, 1001–1101 echo slice, 1010–1110 frozen chord, 1011–1111 grains |
| F3 | 0000–0010 held reverb, 0001–0011 held reverb, 0100–0110 tape haze, 0101–0111 tape haze, 1000–1010 frozen chord, 1100–1110 frozen chord, 1101–1111 grains |
| F4 | 0000–0001 held reverb, 0010–0011 held reverb, 0100–0101 echo slice, 0110–0111 echo swell, 1000–1001 echo slice, 1010–1011 held reverb, 1100–1101 remix, 1110–1111 grains |

On side C, fog, lamplight and full bloom have no echo: on the ways from and to them an echo swell is a held reverb, and an echo slice a remix. Fog and off-world, one harbor on
side A, have a held reverb between them.

## Four slow waves

One for each slider, 47, 13, 89 and 31 seconds long, each changing the others a little. They are nothing in a harbor and strongest halfway. A pull stirs them, and over
eight bars at rest they settle to a third. F1's moves the notes by octaves and the filter; F2's turns the kit a step at a time, or drops it to half its speed;
F3's makes notes longer and darker; F4's opens pauses, with a repeat, a swell or a frozen tail in them.

## Side A (`open.c`)

31 ways between two harbors; 1001 and 1011 are one. Each part is an instrument of its own there, so any part can be the next harbor's while home's sequencer plays it.
Where a part is new to home, the groove, the echo or the room gets there before it.

## Side C (`sidec_open.h`)

20 ways from piece to piece, and 12 to a harbor of side A that has no piece. Side C is remembered: from such a harbor the next one that has a piece plays it.

The notes are made up by [rules](RULES.md) that know nothing of the way, so less can be done to them than on side A:

- A part both pieces have changes its instrument and goes on with home's notes.
- A part only the next piece has plays that piece's own notes, made up along with home's at home's tempo and moved to home's chord. A new pad has three notes of home's chord.
- One slider leads at a time. Another one's harbor waits until the first is back, or there.
- The waves are the filter, the echo and notes an octave down. The kit is not turned, nothing goes to half speed, and lines keep their lengths.
- The size of the room and the length of the echo stay home's. From tide and monolith, whose pads never let go, the room and the echo lean late: their chords would pile up.
- The next piece begins when the first player changes, and on arrival it goes on from where it is.
- On the way to side A, its hammer and its textures only come on arrival.

`sidec/ways.h` says how much softer each new player is, so that it is no louder than what it replaces. `host/ways.c` measures it: each player alone, on home's notes, against
the one before, and one that is new against all of home, 2 dB under it. `sh host/ways.sh DIR` makes it again.

## What differs from the plan

- The plan has a sentence for the sound of every way. Those come out of the rules above, the glue and the slider; there is nothing made by hand for one way.
- A chord does not turn over into its inversions.
- Settings go on sliding during the four bars into a harbor.
- Full bloom's ways to aurora and off-world take 15 to 19 points more than was reckoned: there one part more has a bar off, and at x4 two.

## What it takes

On the cycle model, points as in [the CPU](README.md#the-cpu), average / worst 2 ms block, a slider at 50 or 75 %. The limits are 66 and 86.

| on side A | x1 |
|---|---|
| 0011 to 1011 | 56 / 66 |
| 1010 to 1011 | 57 / 65 |
| 1010 to 1110 | 52 / 68 |

| from side C | x1 | x4 |
|---|---|---|
| full bloom to aurora | 58 / 76 | 52 / 74 |
| full bloom to off-world | 56 / 82 | 55 / 75 |
| off-world to full bloom | 49 / 73 | |
| umbrella to lamplight | 53 / 65 | |
| fog to off-world | | 51 / 69 |
| tide to off-world | 45 / 54 | |

These are the heaviest of those measured.

With the tour: RAM 226 KB of 256, flash 692 KB of 892.
