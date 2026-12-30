# The bench on the SP-1

A test firmware that plays settings starred on the sound bench (`../`), ten of them for now, with the bench's own engine: `../lab.c`, nothing rewritten. It has their sliders and rocker, and a tour that measures how hard each is to play. It stores nothing and never touches what the shell does with VOL and the power gesture.

- `app/` the firmware. The shell (`firmware/living_lfo/device`) and a few of Quadrants' files (`firmware/quadrants/device/app`: the start-up copy of the busiest code to RAM, a fast `memset`) are used where they are.
- `ten.py` makes `app/src/ten.h`, the settings, from codes copied from the page.
- `host/play.c` the same player and tour on a computer; `host/cost.sh` the cycle count.

## Playing it

| | |
|---|---|
| T1 to T4 | the settings, in four columns: T1 has 1, 5, 9; T2 has 2, 6, 10; T3 has 3, 7; T4 has 4, 8. Pressed again, the next one down. The light above says which column, the side lights from the •• end which row |
| the sliders | the setting's four big sliders. Each stays as saved until you move it |
| FFWD, RWD | the rocker, three stops up and three down. For a second the side lights show how far |
| PLAY | stop and start. Held for 0.6 s: the setting from the start, as saved, with new notes |
| •• and T1 to T4 | the voice, the answer, the drums, the air: off and on |
| •• and PLAY | the tour off, or on from the start |

## The tour

It starts by itself and takes a quarter of an hour: each setting as saved for 40 s, then each at the other stops of the rocker and with all sliders up and all down, 5 s a place. The side's last light blinks while it measures. A slider or a button (not VOL) has the instrument at once, and the tour goes on two minutes after the last touch. At the end the lights run round for six seconds and the log says `the end`; from then on it is only an instrument.

Every place has a line with the average load, the longest block, blocks over their 2 ms, how far the sound fell behind (it breaks up at 12 ms), the level and the peak. The whole table prints again whenever a serial page connects. While a hand is on it, a line every ten seconds says `by hand`.

`EASED` on a line: the chip had no time left there, so the filter and distortion of the whole sound went to one channel, or away. `TOO MUCH`: that wasn't enough, and blocks were left out so that the buttons still work.

## Building it

With the shell and Quadrants' app beside it (they are on the branch the SP-1 builds come from):

```
west build -p always -b stem_player firmware/quadrants/bench/device/app -- -DBOARD_ROOT=$PWD/firmware/living_lfo/device
python3 firmware/living_lfo/device/tools/ci/check_image.py build --name bench-sp1
```

The parts Bit flips, Walkaway echo and Wavesets are in none of these settings, and their 41 KB of buffers are left out (`TB`, `WS` in `CMakeLists.txt`). A setting with one of them needs its buffer back.

## What it should cost

In % of a 2 ms block, on the cycle model, average / longest, as saved, on the speaker and on headphones. The SP-1 has come to between 0.9 and 1.25 times this model with other engines; this one hasn't been measured.

| | setting | speaker | headphones |
|---|---|---|---|
| 1 | Staircase, felt piano, shimmer | 48 / 53 | 52 / 53 |
| 2 | Sandpile, glow, rungler answers | 48 / 55 | 53 / 55 |
| 3 | Sandpile, glow, pluck answers | 50 / 54 | 50 / 50 |
| 4 | Slow clock, nylon, scatter | 54 / 58 | 59 / 60 |
| 5 | Neurons, nylon, sand | 35 / 39 | 40 / 43 |
| 6 | Falling in step, slow clock | 72 / 80 | 81 / 89 |
| 7 | Falling in step, 41 changes | 72 / 77 | 84 / 85 |
| 8 | Falling in step, 27 changes | 63 / 68 | 70 / 71 |
| 9 | Moored, two sines, undertow | 48 / 56 | 52 / 58 |
| 10 | Number tune | 38 / 40 | 43 / 45 |

The dearest place is setting 7 with the rocker up: 84 on the speaker.
