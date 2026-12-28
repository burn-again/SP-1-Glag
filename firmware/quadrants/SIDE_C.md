# Side C

Twelve pieces, one to a harbor, behind Quadrants' own sixteen (side A). In test firmware only, built with `-DQD_SIDEC=1`; the released firmware
and the page do not have it. The pieces were tuned in the Living LFO's side C tuner; the plan this follows is `sidec/` on the branch it was
tuned on.

| | | | |
|---|---|---|---|
| 0000 room tone | 0010 wind | 0011 Geiger | 0100 umbrella |
| 0101 dripping | 0110 glass | 0111 aurora | 1000 monolith |
| 1001 fog | 1011 off-world | 1100 lamplight | 1111 full bloom |

0001, 1010, 1101 and 1110 have none, and stay on side A.

## The rocker

- **FFWD once past x4** turns the harbor over: the same sliders, side C's piece, from the next bar line, at x1, in its own key and tempo. Side A's
  echo and room ring out over it, and side C's room comes in behind them in 40 ms. All four stop lights blink until it is there. Past x4 again: side A, whose parts come back in over two seconds.
  Where there is no side C, the stop past x4 does nothing.
- **RWD once past 1/8** freezes, on both sides: no drums, no knocks, no hammer, and only what the other parts leave in the room and the echo. After two
  bars the echo holds what it has, and lets it go at each chord. The first stop light blinks. FFWD once leaves it.
- 1/8 to x4 on side C are a loop of its own each.
- The sliders on side C lead to the next harbor's side C at the next bar line, and to side A where there is none.
- PLAY, the punch-ins and holding RWD work on side C as on side A. FFWD's build and changing key do not.

## How it is played

`sidec.c`. The Living LFO's note engine is not in the firmware: `sidec/pack.py` has it all worked out beforehand, one loop for each piece at each of the six
speeds, and `sidec/notes.bin` (203 KB, in flash) is who plays what, when, how loud and for how long, the chords, the drums and the movements. The parts
play it on Glag's voices, on the light pads and drums that side A has, and on tiny players for single notes (`sidec_hits.h`).

| File | What it is |
|---|---|
| `sidec.c` | the player: the notes read, the parts, the space on its way from one side to the other, the turning over |
| `sidec_hits.h`, `cuts.h` | the tiny players; the filters |
| `sidec_glag.h` | what Glag's channels need more for it |
| `sidec/settings.json`, `notes.json.gz` | the tuner's settings and notes |
| `sidec/pack.py` | makes `notes.bin` and `rows.h` of them, with `trims.json`: the notes made softer |
| `device/app/src/qd_tour.h` | the tour, which goes to both sides |

**One fixed level a piece**, that of side A's harbor at the same sliders, and no soft clip on side C. What would still have passed -1 dBFS is a few loud
notes at once: those are softer in the stored notes, 775 of 29,185, by 3.6 dB on average and 11 at most. Most are in monolith (147 of its 516 notes),
dripping (217 of 2,646) and full bloom (277 of 5,020), which is also set 1.7 dB under its harbor on side A, or three times as many drums would have
needed it. Room tone, wind and lamplight needed none. What is left is a few milliseconds a minute over -1 dBFS, and in dripping and full bloom now and
then a sample at full scale. Side A has its soft clip as before.

The small room's drift begins at the same place with each loop, as it does in the tuner's recordings: one long note at the room's own pitch came out up to
13 dB louder or softer by where the drift stood.

## Against the tuner

The twelve at x1, x4 and 1/8, 30 seconds each, against recordings from the tuner:

- The level is within 0.5 dB, but for wind (0.9 dB louder at x1, 1.0 at 1/8; its pad runs by chance) and full bloom (0.8 dB softer at x1, 0.9 at x4).
- In six bands (to 150, 400, 1000, 2500, 6000 and 12000 Hz) most is within 1 dB. More than that:
  - Geiger: 1.6 dB down in the lows at x4; at 1/8 1.2 dB up at 1 to 2.5 kHz and 2.5 up at 2.5 to 6 kHz
  - umbrella: 3 dB down above 6 kHz at x1 and x4, 1.1 at 1/8
  - dripping: 1.7 dB down at 150 to 400 Hz and 1.1 at 400 to 1000 at x1; 1.4 down at 400 to 1000 at x4 and at 150 to 400 at 1/8
  - monolith: 2.1 dB down at 150 to 400 Hz and 1.4 at 1 to 2.5 kHz at x1; 1.7 down at 1 to 2.5 kHz at x4, 1.5 down at 150 to 400 at 1/8
  - fog: 1.4 dB down at 400 to 1000 Hz at x1, 1.5 at x4
  - full bloom: 1.8 dB down at 1 to 2.5 kHz and 2.1 at 2.5 to 6 kHz at x1; 2.0 down at 2.5 to 6 kHz at x4
  - wind: 1.2 dB up in the lows at x1; 1.1 down at 400 to 1000 Hz at x4; 1.2 up in the lows and from 2.5 kHz at 1/8
  - off-world: 1.2 dB up above 6 kHz at x1
- Not the same by nature: where the drums' noise and the pads' waves begin.
- Full bloom strikes one of its drums twice in the same moment now and then, and Geiger a soft snare and the kick. In the tuner the second cuts the first off,
  with a click, six times in full bloom's 53 seconds and twice in Geiger's 52. Here full bloom's goes on from the first, and Geiger's snare fades in a few
  milliseconds beside the kick.
- It repeats: a loop is 26 to 173 seconds, where the tuner went on.
- As in the tuner, glass and aurora are nearly silent for a while soon after they begin: 6 seconds at x1 in glass, 12 in aurora.

## What it takes

On the cycle model, points as in [the CPU](README.md#the-cpu), average / worst 2 ms block over 20 seconds at x1:

| room tone | wind | Geiger | umbrella | dripping | glass |
|---|---|---|---|---|---|
| 42 / 58 | 39 / 55 | 36 / 57 | 48 / 64 | 35 / 56 | 37 / 55 |

| aurora | monolith | fog | off-world | lamplight | full bloom |
|---|---|---|---|---|---|
| 38 / 51 | 38 / 56 | 41 / 66 | 43 / 56 | 37 / 56 | 48 / 66 |

At x4 the heaviest are fog (44 / 70) and full bloom (47 / 68). Over 40 seconds and more fog's worst block is 78 and full bloom's 69.

With side C, side A may take 66 points on average before something sits out, for 57.5: the SP-1 takes 1.10 times the model on average and 1.16 in its worst
blocks. So at Lush arps, City pop, Everything
and Doom strums nothing sits out now, nor with all four sliders at 50%.

RAM 247 KB of 256 (the released firmware 244), flash 738 KB of 892.
