# Geiger's addendum: six rocker steps at one tempo

A try-out on the Side C tuner page, not in any firmware. Geiger (side C, 0011) keeps its notes, its code and its rocker until these are chosen.

Up is another way to play the piece, down is a drone; the tempo stays at 120 BPM. No step has notes of its own: each is a rule on the
loop the SP-1 already stores for x1 (`../notes.json.gz`), and for three of them an eight-bar beat.

| Step | Drums | Tune | Also |
|---|---|---|---|
| Up 2 | eight bars of their own: broken beats, the kit turned round, the ticks speeding up into a stop | the arpeggio rests in four bars of eight | the bass plays its last note on the kicks |
| Up 1 | eight bars of their own: moved kicks, ghosts, a fill in bar 4, a pause in bar 8 | as stored | |
| Home | as stored | as stored | |
| Down 1 | one kick a bar, a snare every other bar | every other arpeggio note, the bass once in two bars | echo +0.08 |
| Down 2 | none | the low line, one arpeggio note in two bars | v23's two pad chords on Low bows, echo +0.14, room +0.12 |
| Down 3 | none | none | one chord held (G, D, B flat), echo and room moving over 23 and 17 seconds |

A step is taken on the next beat, and its eight bars begin on the next bar line. The drone comes in over 3 seconds and leaves over 1.5.
The Tiny 1-bit kit has one voice for kick, snare and ghost, so `geiger.py` refuses a beat in which two of them meet.

Load by the tuner's own count (points, average / busiest): Home 45 / 59, Up 1 45 / 57, Up 2 44 / 56, Down 1 41 / 57, Down 2 48 / 58, Down 3 46 / 49.
Not weighed on the processor model or on an SP-1 yet. In firmware it would take the x1 loop, two beats of about 200 bytes each and the rules, in
place of the other five stored loops (30 KB).

- `geiger.py notes.json.gz geiger.json`: the loop, the beats and the rules as data
- `tuner-addendum.patch`: what the tuner page gained (`core.js` plays the steps, `page.js` has the card), on top of the page of 27 December
- `play.js out.wav "0:9,1:17"`: renders steps by their number and seconds, with `SET=` the path of `../settings.json`. It runs from an `addendum/` folder in the
  tuner, beside the built `t/core.js`, with `geiger.json` next to it
