# Open water

What happens between two harbors, when a slider is somewhere between its ends. In test firmware only, built with `-DQD_SIDEC=1 -DQD_OPEN=1`;
the released firmware and the page do not have it. With all four sliders at an end, everything is as it is without. The plan this follows is
`sidec/OPEN-WATER.md` on the branch side C was tuned on; for the middle, with several sliders partway, it is [the test's](sidec/OPEN-TEST.md).

## The rules

1. **Home keeps the song.** Its key, chords, tempo and notes stay until all four sliders are in another harbor.
2. **Every setting leans, all the way**: levels, filters, lengths, and how much goes into the echo and the room.
3. **The players change one at a time**, on a bar line. The pulled slider's part goes first, a little before halfway (38 %), and the part home is best known
   for last (86 %). Pulling back undoes it.
4. **Nothing just stops.** A player gets softer and sinks into the echo and the room for a bar; the one that takes over starts out of that, soft.
5. **The middle has a glue**, on from a quarter of the way to three quarters, strongest halfway. With several sliders partway there may be two.
6. **The middle does not overload, and does not empty out.** Everybody plays as long as the plan is no more than 71 points on side A and 62 on side C. Over that, the two
   heaviest parts have a bar off in turn.
7. **The middle is about as loud as home.** What is missing on a way is lifted, what is too much is let down, by tables; nothing listens to the sound.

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

Two at once: the first is that of the slider nearest its middle, the second that of the next one, at 60 % of its strength and only while the plan stays under that (71 and 62). There is one
of each kind at most: a texture (grains, tape haze, frozen chord) and a room or an echo (echo swell, remix, echo slice, held reverb). That makes twelve pairs.

## How loud

- Side A (`lift()` in `open.c`): `sidec/loud.h` has how loud each part is in its harbor. From that and where the parts are comes how loud a place should be. More than
  4 dB under home it is lifted to that, by 10 dB at most; more than 2 dB over home it is let down to that.
- Side C (`lift_c()` in `sidec_open.h`): `sidec/lift.h` has, for every way and five points on it, how much it is short or over against home at the same time. Tide goes a
  little lower the more sliders are partway, and no longer clips on its way to wind.
- The drums on the way from Bells and skins, its own and City pop's, play up to 9 dB louder there than in their harbors. They come down by up to 7.5 dB (`skins()`), the
  more the lower F2 is; the bells stay as they are. The middle is then mostly within 3 dB of home.
- From Cut-up kit the drums get up to 8 dB louder on the way, with F3 up and F2 down, and the notes F1 brings (Parts taking turns') get as loud as they are. Both come down
  by up to 9 dB, in the same function. Of 277 places on the way from it, 156 were more than 3 dB over home and the loudest 10; now they are between 4 dB under and
  3.4 dB over. The next harbor's light drums are not too loud by themselves: without notes they stay as they are.
- On arrival both let go over the four bars. Before, the drums from Bells and skins stepped up by 2 to 3 dB at the bar line.
- Room tone on side C is its hammer. On F2's way to umbrella that is now the last to go; before, it went first and the place sank 13 to 17 dB under home after a minute.
- Room tone's hum holds its notes for a chord when it plays with another harbor's chords. Before, they were struck and died away.
- On side C, home's loudest part stays until arrival when the next harbor is one of side A's.

`sidec/water/loud.py` and `lift.py` make the two tables, half a minute and a minute.

Random places, 480 a side, before (0.22's crossings) and now, by `sidec/water/sweep.c`; aurora is left out, its home is silent at first:

| | side A | side C |
|---|---|---|
| more than 9 dB under home | 18, now 2 (-9.1 and -9.8) | 103, now 0 |
| more than 6 dB over home | 6, now 13 (8.6 at most) | 1, now 3 (8.5 at most; from wind and Geiger, quiet homes) |
| the plan at most, points | 66.0, now 73.7 | 53.8, now 58.8 |
| with four sliders partway, points on average | 46, now 61 | 44, now 47 |
| places where a part sits out | 0, now 0 | 280, now 6 |
| places that clip | 0, now 0 | 1, now 0 |

## Four slow waves

One for each slider, 47, 13, 89 and 31 seconds long, each changing the others a little. They are nothing in a harbor and strongest halfway. A pull stirs them, and over
eight bars at rest they settle to a third. F1's moves the notes by octaves and the filter; F2's turns the kit a step at a time, or drops it to half its speed;
F3's makes notes longer and darker; F4's opens pauses, with a repeat, a swell or a frozen tail in them.

After two minutes in a place, against home at the same time, one gets more than 9 dB away from it: from tide, 9 dB softer.

## Frozen in the middle

The rocker all the way down strikes nothing new, and partway only a pad was left, or nothing: 23 dB under home at Everything on a computer. Now what rings in the room at that
moment is caught, a second of it, and held as the frozen chord does it (`tex_ice()` in `texs.c`), about as loud as home. After a chord change the held chord goes down 9 dB until
what rings of the new one is caught; if there is too little of that, the old one goes on. Nothing changes hands. The rocker up again lets go of it.

- Two places in each of 28 harbors, a minute each: from 5 dB under home to 5 dB over it on average.
- A pause in the piece stays a pause, until something rings (aurora, glass).
- City pop frozen goes on to noir, as it does at home.
- A freeze at home, with all the sliders at their ends, is as it was.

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
- The test's plan wants a kept place in 64 bytes; it takes 40. Its chord is written in the code but not set again when it is played.
- Settings go on sliding during the four bars into a harbor.
- Full bloom's ways to aurora and off-world take 15 to 19 points more than was reckoned: there one part more has a bar off, and at x4 two.

## What it takes

On the cycle model, points as in [the CPU](README.md#the-cpu), average / worst 2 ms block, a slider at 50 or 75 %. The limits are 66 and 86; in this test firmware side A's is 75 on average.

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

These are the heaviest of those measured, before there were two glues and before the middle was filled up. How it is now has not been counted on the cycle model: by the
plan it is 74 points at most on side A and 59 on side C in the 960 places.

An SP-1 played the tour of `d74948f`, with side A's limit at 66 (87 places and 40 of them again): 53 % on average, 66 % at the most in a place (Doom strums), 93 % in the worst
block, nothing late and nothing behind but once at start-up. Side A took what the plan says, side C about 1.05 times that, and fog, full bloom and umbrella 1.2 to 1.3 times.
With empty work on top, Lush arps kept time up to 89 % on average. So side A's limit went from 66 to 75; side C's stays.
