# Harbor composer: three engines on one page

A page that writes new pieces with the parts of Glag, Quadrants (side A) and the Sound bench playing together, and estimates what a piece would take on the SP-1. Ten lines, each with a sound and a trick. Nothing here is in a firmware, and the starting points were set by measuring levels and notes, not by ear.

## How it is put together

- `compose.c` is the sequencer and the bench's players. It counts in twelfths of a sixteenth, 192 to the bar, so triplets and dotted steps fall on the grid. Every line's notes are worked out as they play. No recordings, no malloc, no libm.
- `../bench/lab.c` gives its rhythm and tune makers to the composer through two hooks (`LAB_SING_TO`, `LAB_HIT_TO`). Without them the bench is unchanged.
- `../../living_lfo/tuner/lq.c` plays Glag's voices, the tiny voices, light pads, kits, echo and rooms, and counts their load.
- `cx_tex.c` brings side A's four textures.
- `own.h` has the composer's own players: 303s (up to six), three small kits, and four noises (a shove, water in a drum, a murmur, skate wheels). All of them but the kits' noise run at 12 kHz. `ownt.h` has their tricks, what circles the head, near and far, and the hand on the echo. `ownc.h` has what they cost, as `own/cost.sh` measured it on the cycle model.
- `meld.h` has six voices that go from one kind of synthesis to another inside a note, and two sounds that make nothing by themselves:
  - a sine that feeds itself (noise that clears into a sine), knocks that double until they are a note or a note that falls apart into knocks, a bent cosine, six sines that lock together, a folded sine, and noise that narrows to a note. Ten notes in all, at 12 kHz, 1.4 to 3.3 points each while they sound.
  - five strings tuned to the chord and a five-band vocoder that holds it. They hear the drums at their usual level, so they answer a kit that is turned down; `lq_drums` in `lq.c` is where the light drums are tapped. One of Glag's four-channel kits can't be told apart from the rest of Glag's output, so with those they hear that too, and with no kit they hear everything. 6.2 and 7.8 points.
- `tight.js` turns a "TIGHT PARTS" list, as the page Fifteen tight parts copies it, into pieces. It needs `tight.json` (the settings those parts were heard in), which is not in this repository; without it the page can't read a list, and everything else works.
- `cx.h` numbers the settings: 40 for the piece, then 24 for each line. The last four of the piece are the echo under a finger; they are never saved.

Limits: four of Glag's channels, two bench voices of different kinds and one bench kit, one light pad, one light kit, one texture, one bench noise, six 303s, ten notes of the voices in `meld.h`, one of the six new noises.

## The tricks

Four came with the twelve pieces where methods meet. Two of them belong to several lines at once, and take their settings from the first line that has them: one tune handed from line to line, and a bell tower where neighbors change places every round. The others are stairs that never land, and an echo that another line plays.

The new pieces brought: an acid line with loops of odd length, a waltz and a skating tune, notes that fill the pauses of the drums, clambering, a block in a drum, waltz drums, drums that leave room for the echo, a noise under the tune, and five of the bench's newer makers. A form (near and far), circling the head, a hand on the echo, the one-bit echo, the shift room and two effects.

Lines: arpeggio in seven orders over one to four octaves, Berlin loops that trade speeds, a phasing pair, broken chords, adding up, odd-length loops, falling strum, dungeon tune, an answer that waits, held root, liquid bass, sinking bass, dub stabs, the 102 BPM bass and flute, and eleven of the bench's tune makers. Drums: eleven patterns and eight of the bench's rhythms; a kit can change its drums every 1 to 8 bars. Soundscapes: held, one voice moving, swells, chopped. Noises: tide, gusts, room for the kick, only in the pauses, chopped. The piece: 17 chord plans, five tempo shifts, five forms.

A `phase` or a `berlin` loop never repeats a bar more than four times; `tricks.test.js` counts that, and notes outside the key (none, but for the chromatic sinking line and 2% in Returning hook).

## The load

Each part's cost is the one measured for its own engine, added up every 10 ms: `lq.c`'s table, `bcost.h` for the bench, 5 points for a texture, 4.1 for the bench's mixing when any of it plays, 1 for the sequencer. The page adds 6%: read on an SP-1, side A came out as estimated, side C about 5% above and the bench 7% above. All three in one firmware have not been tried. Averages to 66% ran without trouble there and notes begin to wait near 82%, so the page says "fits" up to 70% with no half second over 82.

In a firmware only the bench parts a piece uses would come along; the whole bench takes about 250 KB of program.

| 90 s of each | average | busiest half second | loudness |
| --- | --- | --- | --- |
| Singing skins | 43% | 49% | -22.4 LUFS |
| Knocks become notes | 53% | 65% | -22.5 |
| One tune on six machines | 54% | 64% | -23.9 |
| Every echo is someone else | 55% | 67% | -21.5 |
| Stairs that never land | 59% | 71% | -21.1 |
| Fireflies agree | 56% | 67% | -20.4 |
| Fog into glass | 63% | 74% | -21.9 |
| Folding paper | 54% | 59% | -22.1 |
| The break speaks chords | 49% | 52% | -20.6 |
| A tune inside a tune | 55% | 59% | -22.2 |
| Six odd bells | 58% | 64% | -21.0 |
| Moth-eaten music box | 55% | 68% | -22.2 |
| Liquid | 65% | 73% | -20.1 LUFS |
| Power violence | 62% | 68% | -19.8 |
| Dungeon | 62% | 70% | -20.2 |
| Berlin | 59% | 66% | -19.8 |
| Drowning | 58% | 68% | -19.9 |
| Phasing | 55% | 65% | -20.4 |
| Off kilter at 102 | 50% | 59% | -20.7 |
| Sandpile | 68% | 79% | -23.9 |
| Dusty attic | 46% | 54% | -23.4 |
| Washing machine | 40% | 51% | -23.4 |
| Murmuring flute | 52% | 55% | -19.5 |
| Echo kit | 36% | 40% | -21.2 |
| 303 forest | 44% | 48% | -21.0 |
| Roller rink | 56% | 59% | -18.9 |
| Rain on a chord | 45% | 47% | -21.7 |
| Two registers talking | 47% | 51% | -23.4 |
| Folding row, eight strings | 44% | 45% | -23.2 |
| A tune in the surf | 46% | 49% | -22.5 |
| One-bit dub | 45% | 48% | -24.6 |
| Shifted break | 42% | 45% | -24.9 |

(These with 5% added, as `presets.test.js` prints them.) No faulty samples in any. The twenty older pieces come out the same, sample for sample, as before the voices in `meld.h` were added.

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
| `presets.js` | the starting points: twelve where methods meet, six scenes, six mixes from Fifteen tight parts, eight styles |
| `engine.js` | runs the engines, in the audio thread and in the worker that weighs a piece |
| `measure.js`, `trims.js` | level and cost of each sound in each kind of place, to `trim.json` and `cost.json` |
| `tricks.test.js`, `presets.test.js`, `pt.sh`, `peak.js` | key, repeats, levels, load, faulty samples |
| `look.js`, `look2.js` | the page in a browser: sizes, playing, picking, dealing, Make it fit, saving |

A piece's code: `HC1|` the settings of the piece (22 or more) `|line:` its settings (19 or more), for each line with a sound `|cpu=average/busiest`. What is missing at the end of a list is as it always was, so older codes still load.
