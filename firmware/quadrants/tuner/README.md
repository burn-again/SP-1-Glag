# Harbor tuner

A page for choosing who plays each part of a Quadrants harbor on side A, with volume, cuts and drum kits. The notes, chords and tempo stay as they are. It gives a line of code per harbor to build in.

`tuner.patch` is its source, on top of Quadrants 0.19 (`f2431af`):

    git apply firmware/quadrants/tuner/tuner.patch
    sh firmware/quadrants/web/build_tuner.sh      # -> firmware/quadrants/web/buildt/tuner.html

Everything is behind `QD_TUNE` and `GL_HOST_TUNE`. Without them the firmware and the Quadrants page compile as before.

## The code: one line per harbor

    QT1|1110A|arp=Kalimba,-6dB,lp1340,oct-1,lv0.49|drums=Tiny 1-bit,rot3,turn4,lv0.82|pad=Melodica,lv0.31|cpu=50/65

- `QT1`, then the harbor's sliders and side. `1001A+1011A` is Doom strums, bouncing: one harbor in two places. `0110A-dark` and `0111A-dark` are the second halves of Glass Tower and Last Ferry Home.
- Then the parts that differ from 0.19: `arp`, `drums`, `pad`, `texture`. In the two descents they are Glag's channels, with their role for the reader: `ch2(Line)`.
- `cpu` is the page's estimate at the harbor's own corner at x1 (a dark half: at 1/4): the average and the worst 2 ms block, in points of the cycle model. The limits are 57.5 and 67.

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

## What the firmware needs for a line

- A name, `lv`, `oct`, `tone`, `len`, `echo`, `room`, `chr`: numbers in the harbor's and presets' tables. If two harbors share a preset, the harbor needs its own row.
- `rot` and `turn`: `tune_hit()`, `tune_strike()` and `tune_turn()` in `tune.c` show where.
- `lp` and `hp`: Glag has no such filter on a channel. `tune_filter.h` is one. It costs about 1.5 points for a high cut and 1.1 for a low cut, and twice that on a stereo voice. Turning `tone` down instead is free, but not the same.
- A tiny kit: its row in `TINY[]`.

## How far to trust the CPU figure

`tune_est.c` adds up what each instrument, note and hit was weighed at on the cycle model (`tune_cost.h`). Against 23 full runs of the model, most with swaps, it was out by 1.0 points on average and 4.8 at most; its worst block by 3.8 at most. The descents were not checked, because they only run on the page. Weigh a line on the model before building it in.
