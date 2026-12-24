# Descents

Six of Glag's pieces, each let go of the way its City to Noir crossing (D+) lets go of a city pop song: two pivot chords in dub space, a three-part drift into a new key, and a dark band that is left to ring.

Everything that sounds is Glag's: its voices, its players and its phrases. `descent.h` only decides who plays, how loud, in which key and how fast. Its curves are taken from `f2_d_shape()`, `f2_c_join()` and `F2_GAIN`.

This is a sketch to listen to. It is not in Quadrants' build, and nobody has run it on an SP-1.

| | Starts as | Key | Tempo | Seed |
|---|---|---|---|---|
| 0 Last Ferry Home | Lesnoto Brass (185) | G minor to C minor | 75 to 54 | 4258188276 |
| 1 The Sequencer Sleeps | Rubycon (38) | E Phrygian to A minor | 104 to 73 | 1985 |
| 2 Dub Goes Under | Smoke Blues (115), on two dub chords | A minor to F minor | 74 to 56 | 303 |
| 3 Glass Tower, Lamp Lit | Glass Tower (49) | D major to B minor | 112 to 69 | 303 |
| 4 Canvas Room at Closing | Canvas Room (62) | D Dorian to A Dorian | 84 to 62 | 303 |
| 5 Rain Comes In | Repetae (39) | F Dorian to C minor | 96 to 69 | 5150 |

## Files

- `descent.h`: the conductor. Call `ds_start(n, seed)` once, then `ds_tick()` before every 2 ms block.
- `ds_progs.h`: seven chord progressions, 79 to 85, added after Glag's own 78.
- `engine.patch`: changes to `glag_new2.h` and `glag_engine.c`. Three let the descents run: the progressions, which channel leads and which answers, and how full the phrases are. Three make Glag cheaper, and are worth having on their own (see below).
- `render.c`: renders one descent to a WAV file on the computer.

## Rendering

From the root of a checkout that has Quadrants 0.9.1's `firmware/`:

```bash
patch -p1 < firmware/quadrants/descents/engine.patch
```

```bash
cd firmware/quadrants/descents && gcc -O2 -std=gnu99 -w -o render render.c -lm
```

```bash
./render 0 4258188276 ferry
```

## What it costs

Every 2 ms block of each piece, on the cycle model. Quadrants' limits are 57.5 on average and 67 in the worst block.

| | Average | Worst block | Blocks over 67 | Bright part, average | Dark part, average |
|---|---|---|---|---|---|
| 0 Last Ferry Home | 54.5 | 70.6 | 8 of 75176 | 52.9 | 56.5 |
| 1 The Sequencer Sleeps | 56.5 | 76.8 | 1121 of 64516 | 64.5 | 52.1 |
| 2 Dub Goes Under | 50.7 | 73.4 | 30 of 62219 | 45.9 | 56.1 |
| 3 Glass Tower, Lamp Lit | 58.8 | 82.8 | 4185 of 66951 | 64.9 | 56.3 |
| 4 Canvas Room at Closing | 53.7 | 68.8 | 4 of 64241 | 50.7 | 57.7 |
| 5 Rain Comes In | 54.6 | 79.2 | 826 of 56820 | 56.1 | 54.5 |

0, 2 and 4 go over only in single moments, where a chord, a kick and a hat land in the same block. The bright parts of 1 and 3 are over on average and need fewer voices before a port. The last ring-out, about 12 seconds of each, is not in these figures.

Three parts of Glag were made cheaper on the way:

| Part | What changed | Cost before | After | The sound |
|---|---|---|---|---|
| `lead_search()`, the voicing of strings and brass | each voice's way to each pitch class is worked out once; a voicing that has already lost is dropped early | 17 points, in one 2 ms block at a chord change | 7 | identical |
| `br_render()`, the brushes | one part at a time, with its state in registers | 5.4 points | 4.8 | identical |
| `prophet_render()`, four voices | the saws' corners are only rounded beside a wrap; level and side gains share one ramp | 7.6 points | 5.9 | within 5 steps of 32768 |

A point is 1 % of 64 MHz on the cycle model. A real SP-1 has read about 1.45 times that.

## Things to know before porting

- It uses Quadrants' light engine (`gl_rv_fixed(1)`, `gl_out_fixed(1)`) and the Chamber room.
- Glag ties the lead and the answering voice to fixed channels, by piece (`C_LEAD`, `C_RESP`). A band on other channels needs those changed, or its lead waits for a call that never comes.
- Four of the six land on Glag's Prophet as a held floor. A Rhodes alone dies away between chords at these tempos and leaves holes.
- `render.c` defines `GL_DEMO_PIECES` to reach the pieces by number. That build takes about 155 KB more memory than the SP-1 has free, so a port should copy the patches it needs into Quadrants' own table.
