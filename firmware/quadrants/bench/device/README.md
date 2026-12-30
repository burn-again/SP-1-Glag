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

The parts XOR tape, Walkaway echo and Wavesets are in none of these settings, and their 41 KB of buffers are left out (`TB`, `WS` in `CMakeLists.txt`). A setting with one of them needs its buffer back.

## What it costs

In % of a 2 ms block, average / longest, each setting as saved. The SP-1's figures are the first log, of 2026-12-30: 40 s each, on the speaker (`bench-sp1-494bd8f.bin`). The cycle model's are 10 s of other notes, so a setting that improvises can differ.

| | setting | SP-1 | model, speaker | model, headphones |
|---|---|---|---|---|
| 1 | Staircase, felt piano, shimmer | 53 / 65 | 50 / 55 | |
| 2 | Sandpile, glow, rungler answers | 57 / 77 | 60 / 75 | |
| 3 | Sandpile, glow, pluck answers | 70 / 90 | 61 / 70 | 62 / 71 |
| 4 | Slow clock, nylon, scatter | 61 / 77 | 54 / 66 | |
| 5 | Neurons, nylon, sand | 37 / 50 | 37 / 47 | |
| 6 | Falling in step, slow clock | 77 / 96 | 76 / 90 | 83 / 94 |
| 7 | Falling in step, 41 changes | 89 / 97 | 80 / 84 | 88 / 92 |
| 8 | Falling in step, 27 changes | 77 / 87 | 71 / 75 | 73 / 77 |
| 9 | Moored, two sines, undertow | 55 / 71 | 50 / 59 | |
| 10 | Number tune | 44 / 54 | 40 / 42 | |

- Since that log the engine does less for the same sound: a place with nothing in it, or that has been silent for 1.4 s, is no longer mixed, the electric piano stops working out its bell once that has died away, and `LAB_NOTAP` leaves out the copies of the four sounds that only the page's picture needs. On the model, on the speaker, 3 goes to 57 / 66, 6 to 76 / 90, 7 to 76 / 80 and 8 to 67 / 71. Every starting point sounds as before (the difference is 55 dB down or more, 16 s of each). No SP-1 has played this version yet.
- `-DLAB_RAIN` adds a proposal, soft rain, as air part 6: dark pink noise in slow waves with a few pats, and no notes. With its strip it takes about 6 points on the model.
- The SP-1 takes 1.07 times the model on average (0.95 to 1.15), and 1.16 times in the longest blocks (1.03 to 1.29).
- Weigh a setting for 10 s at least. The first table here came from 3 s, before the echoes and answers were all in, and was up to 12 points too low.
- All 90 places played without a break: 6 blocks took longer than their 2 ms, all in setting 7, and the sound was never behind.
- Setting 7 is too heavy. It averaged 85 to 92 at every stop, went to `EASED` at three, and left so little time that the 5 s log lines came up to 7.6 s apart, so the lights and buttons must have lagged too. It has not been tried on headphones, which cost more.
- With the rocker down, Sandpile is quiet for long: on a computer the first grain comes after about 7 s at -2 and 20 s at -3, and two to four fifths of the time is silent. That is why the log has 2 and 3 at -72 dB and below.
