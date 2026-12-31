# Harbor chart: a song and an ambience in every harbor

A page that places the tracks of the Harbor playlist in the sixteen harbors and plays the way from one to the next. It uses the playlist's engines (`../playlist/`). Nothing here is in a firmware, and the pairs were matched by measurement, not by ear.

## The system

1. A piece stays on its own four sliders. Where two songs have the same number, one goes a single slider over: Fog 1001 to 0001, Lamplight 1100 to 1000.
2. The rocker goes from ambience to song: x8 the song, x1 its dark half where there is one, 1/8 the ambience. What x1 plays in the other twelve is open.
3. The ambience takes the song's key. `chroma.js` measures how much of each of the twelve notes sounds in 60 s of a piece. An ambience moves to where most of its sound falls into the song's scale and the two profiles agree best, with a small penalty for every half step (`fit()` in `app.js`).
4. Travel goes by the next harbor's ambience: it comes in first and brings the key, stays alone for 5 s, then the song comes up. Two songs never sound together.
5. Four songs move so that neighbors share more notes: Fog and Full bloom -1, Lamplight -3, Off-world +1. Two harbors one slider apart then share 5.8 of 7 notes on average (4.3 before); the fewest is 3, between Glass Tower and Last Ferry Home.

| | x8, song | x1, dark half | 1/8, ambience |
| --- | --- | --- | --- |
| 0000 | A Room tone | | C Room tone |
| 0001 | C Fog -1 | | noise 9, Moored -1 |
| 0010 | A Off-world +1 | | C Wind +1 |
| 0011 | C Geiger | | noise 5, Neurons -2 |
| 0100 | A Rotating kit | | C Umbrella -2 |
| 0101 | open (A Cut-up kit) | | open (C Dripping +3) |
| 0110 | A Glass Tower | yes | C Glass +1 |
| 0111 | A Last Ferry Home | yes | C Aurora -1 |
| 1000 | C Lamplight -3 | | open (C Monolith -2) |
| 1001 | A Bouncing | | noise 2, Sandpile |
| 1010 | open (A Lush arps) | | C Tide |
| 1011 | A Doom strums | | C Off-world -4 |
| 1100 | A Bells and skins | | noise 4, Slow clock -5 |
| 1101 | A Parts taking turns | | noise 10, Number tune |
| 1110 | A City pop | yes | noise 8, Falling in step +2 |
| 1111 | C Full bloom -1 | yes | open (noise 1, Staircase +2) |

In brackets: what stands in for now. Tide is a score of its own and never moves. Sandpile's notes don't follow its root, so it sits where they fit.

## Moving a key

- Side A: the harbor's `key` in the table in `harbor.c`. The two descents have none there.
- Side C: the piece's entry in `LL_HARBOR_KEY` (`living_lfo.c`). `ll_key_midi()` keeps a key between A and G sharp, so a move past either end changes the octave; the page gives it back through the parts' octave setting.
- Sound bench: setting 113.

## Room

Loads are each track's own, read on an SP-1: 37 to 77 % for the ambiences, 38 to 61 % for the songs. All three engines have not been in one firmware. The whole Sound bench takes about 250 KB of program, more than side C's build leaves free in its 892 KB, so only the parts its six or seven settings use can come along.

## Files

`build.js` makes the page's `site/` (needs `pieces.json` from `../playlist/pieces.js`, the results of `chroma.js` and `gain.js`, and `rate.json`, a list of ratings that is not here), `gain.js` measures how loud a piece is after its move, `act.js` runs the page in a browser (`look`, `travel`, `turn`, `keep`, `db`). `../playlist/cross.js` with `FILE` and `PAIRS` checks crossings: all 32 here, at 8 s, have no faulty sample and peak at 0.86 or less.
