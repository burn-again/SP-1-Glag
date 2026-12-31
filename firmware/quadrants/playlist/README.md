# Playlist: 43 tracks, one after the other

The source of the page "Harbor playlist". It plays the 13 tuned pieces of side C, the harbors of side A as the Harbor tuner has them, and ten settings of the sound bench in any order, 1 to 3 minutes each. Between two pieces four virtual sliders move from one harbor to the next, and one of eight glues carries the sound across.

Nothing here is firmware. It runs the same C code as the tuner pages, built as WebAssembly.

| File | What it is |
|---|---|
| `mkcore.js` | takes the page engines of the Harbor tuner and the side C tuner and makes `cores.js`; the only changes are that the modules come in ready compiled, side C's sliders can move, and side C's limiter can be switched off |
| `engine.js` | the player: two voices, the glue between them, a limiter that looks 3 ms ahead. Runs as an audio worklet and in node |
| `data.js` | the 43 tracks, written to `raw.json` |
| `level.js`, `pieces.js` | loudness of each piece over 90 to 100 s, and the gain that brings it to about -19 LUFS; writes `pieces.json` |
| `cross.js` | renders random crossings and prints level, peak, clicks and time per block |
| `index.html`, `app.js` | the page |
| `build.js` | puts the page together in `site/` |
| `act.js`, `acts.js` | the page in a browser: `node act.js look`, `play`, `list`, `auto`, `twice`, `db` |

The scripts read the built tuners from the folder in `WORK` and this repository from `REPO`. `raw.json` and `pieces.json` are not here: they hold the page's saved settings.

## Two tracks from one harbor

| Harbor | Rocker below | Rocker above |
|---|---|---|
| 1001 and 1011 | Doom strums, from 1/4 | Bouncing, from x4 |
| 0110 | Glass Tower, dark half, from 1/4 | Glass Tower |
| 0111 | Last Ferry Home, dark half, from 1/4 | Last Ferry Home |
| 1110 | City pop, noir half, from 1/2: E minor, about 78 BPM, 50 s on the way | City pop |
| 1111, side C | Full bloom, noir half, from 1/4: B♭ minor, 70 BPM in eighths, 11 s on the way | Full bloom |

The list has a line for each, marked `*`, and each starts at its own stop. A noir half starts with its way down already done.

## The glues

| Glue | What it does |
|---|---|
| Echo swell | the old piece runs into an echo that feeds itself, longer and darker |
| Frozen room | eight delay lines catch a few seconds and hold them |
| Grains | up to 14 grains of the old piece; after halfway they move to the new key |
| Half speed | the old piece an octave down and four times as slow, then in the new key |
| Echo slice | its loudest moment, repeated later and darker each time |
| Backward swells | three swells of it played backward |
| Dropouts | it loses more and more steps, an echo fills the holes |
| Taking turns | old and new swap places every couple of seconds |

All of them use one echo, one room and one set of grains, and follow the loudness of the old piece. An arriving piece from side A or C keeps its sliders at home during the crossing, because leaving a harbor and coming back deals its notes anew.

Checked over 43 crossings at 16 s, and 41 of them at 8 s: no bad samples, peak at most 0.86. A few crossings dip by 8 dB or more for a second or two. Not measured on the SP-1.
