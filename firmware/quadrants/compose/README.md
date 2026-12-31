# Harbor composer: three engines on one page

A page that writes new pieces with the parts of Glag, Quadrants (side A) and the Sound bench playing together, and estimates what a piece would take on the SP-1. Ten lines, each with a sound and a trick. Nothing here is in a firmware, and nobody has heard the eight starting points yet: levels and notes were measured.

## How it is put together

- `compose.c` is the sequencer and the bench's players. It counts in twelfths of a sixteenth, 192 to the bar, so triplets and dotted steps fall on the grid. Every line's notes are worked out as they play. No recordings, no malloc, no libm.
- `../bench/lab.c` gives its rhythm and tune makers to the composer through two hooks (`LAB_SING_TO`, `LAB_HIT_TO`). Without them the bench is unchanged.
- `../../living_lfo/tuner/lq.c` plays Glag's voices, the tiny voices, light pads, kits, echo and rooms, and counts their load.
- `cx_tex.c` brings side A's four textures.
- `cx.h` numbers the settings: 40 for the piece, then 24 for each line.

Limits: four of Glag's channels, two bench voices of different kinds and one bench kit, one light pad, one light kit, one texture, one bench noise.

## The tricks

Lines: arpeggio in seven orders over one to four octaves, Berlin loops that trade speeds, a phasing pair, broken chords, adding up, odd-length loops, falling strum, dungeon tune, an answer that waits, held root, liquid bass, sinking bass, dub stabs, the 102 BPM bass and flute, and eleven of the bench's tune makers. Drums: eleven patterns and eight of the bench's rhythms; a kit can change its drums every 1 to 8 bars. Soundscapes: held, one voice moving, swells, chopped. Noises: tide, gusts, room for the kick, only in the pauses, chopped. The piece: 17 chord plans, five tempo shifts, five forms.

A `phase` or a `berlin` loop never repeats a bar more than four times; `tricks.test.js` counts that, and notes outside the key (none, but for the chromatic sinking line and 2% in Returning hook).

## The load

Each part's cost is the one measured for its own engine, added up every 10 ms: `lq.c`'s table, `bcost.h` for the bench, 5 points for a texture, 4.1 for the bench's mixing when any of it plays, 1 for the sequencer. The page adds 6%: read on an SP-1, side A came out as estimated, side C about 5% above and the bench 7% above. All three in one firmware have not been tried. Averages to 66% ran without trouble there and notes begin to wait near 82%, so the page says "fits" up to 70% with no half second over 82.

In a firmware only the bench parts a piece uses would come along; the whole bench takes about 250 KB of program.

| 90 s of each | average | busiest half second | loudness |
| --- | --- | --- | --- |
| Liquid | 65% | 73% | -20.1 LUFS |
| Power violence | 62% | 68% | -19.8 |
| Dungeon | 62% | 70% | -20.2 |
| Berlin | 59% | 66% | -19.8 |
| Drowning | 58% | 68% | -19.9 |
| Phasing | 55% | 65% | -20.4 |
| Off kilter at 102 | 50% | 59% | -20.7 |
| Sandpile | 68% | 79% | -23.9 |

(These with 5% added, as `presets.test.js` prints them.) No faulty samples in any.

## Building

Like the tuners it is built on Quadrants 0.19 (`f2431af`) with side A's patch. In that tree, with this branch's `firmware/living_lfo/tuner/`, `firmware/quadrants/bench/`, `playlist/` and `compose/` copied in:

```bash
git apply firmware/quadrants/tuner/tuner.patch
cd firmware/quadrants/compose && sh build.sh && node page.js
```

`page.js` writes `site/`: the page and `data.js` with the engines, costs and levels.

| | |
| --- | --- |
| `sounds.js` | every sound, and the tracks it comes from |
| `tricks.js` | names, dials and their stops |
| `presets.js` | the eight starting points |
| `engine.js` | runs the engines, in the audio thread and in the worker that weighs a piece |
| `measure.js`, `trims.js` | level and cost of each sound in each kind of place, to `trim.json` and `cost.json` |
| `tricks.test.js`, `presets.test.js`, `pt.sh`, `peak.js` | key, repeats, levels, load, faulty samples |
| `look.js`, `look2.js` | the page in a browser: sizes, playing, picking, dealing, Make it fit, saving |

A piece's code: `HC1|` the 22 settings of the piece `|line:` its 19 settings, for each line with a sound `|cpu=average/busiest`.
