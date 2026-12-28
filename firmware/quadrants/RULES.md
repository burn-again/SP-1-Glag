# Side C's rules

Side C makes up its notes as it plays. The rules that decide them are The Living LFO's (v23), taken over as they are; what they decide goes to the players
as each piece was tuned. Nothing is stored but the rules and the settings. The plan this follows is `sidec/KEEP-CHANGING.md` on the branch side C was tuned on.

## What you hear

- Each piece begins with the notes it was tuned with: the deal of seed 7 plus the harbor's number. Then it goes on as v23 does, in rounds of 4 minutes,
  each bolder than the one before, and at minute 16 it is home again, with new notes.
- Every time a piece is gone to, it begins again.
- The rocker's stops are v23's: the rules run at that speed, and a new stop is taken at their next bar line.
- Tide (1010) is new. Its chords are the ones it was tuned with, in their order and lengths, each change an eighth early.
- Off-world's arpeggio is left out: it has no sound of its own yet.

## How it works

| File | What it is |
|---|---|
| `sidec/rules.py` | takes out of `../living_lfo` every function and table that decides a note, and nothing that makes a sound: `sidec/rules_v23.h` |
| `sidec/rules_hand.h` | what had to be written by hand: the clock, and what calls what |
| `sidec/shed.h` | how many of its parts v23 rests, and when, by harbor and stop (made by the tuner) |
| `sidec/settings.json` | the tuner's settings |
| `sidec/tops.json` | how hard a part may play at most, and how much softer a piece is |
| `sidec/pack.py` | makes `rows.h` (the players) and `parts.h` (which part each one plays, its key, how hard, how long) of the last two |
| `sidec_rules.c` | the composer: runs the rules 40 ms at a time and writes who plays what, and when, into a ring of 1 KB |
| `sidec.c` | the player: reads the ring, a ms at a time |
| `host/rules.c`, `rules.py` | what the players are given, against what v23 played |

There are two sets of rules, 6 KB each. One is for the piece that plays. The other makes up the beginning of the piece that comes next: from the moment the rocker
is pressed, or a slider heads for another harbor. A piece begins when two bars of it are there; until then the old one plays on for another bar.

In the firmware the composer has a thread of its own, below the sound and the controls, and works 400 ms ahead. If it were ever late, the music would
wait and not catch up in a rush. `sidec_late()` counts those ms, and the tour prints them.

## Against v23

All thirteen from the tuned seed at x1 for 8 minutes, note by note: the same number of notes, none missing, each within 2 ms. In full bloom 44 of 9,347 are 5 to 7 of
127 harder or softer than the recording says; which of the two is right was not found out.

As played, over the first two minutes: every note is there and none is extra, except in wind, where three notes of one chord are skipped because the next chord comes
1 ms later. Notes that fall on the same moment begin 1 ms after one another, so the last of a pile is up to 15 ms late in umbrella and full bloom, 11 in dripping and less than 10
elsewhere.

The recordings the loops were made of lacked the notes that began in the last ms of a 10 ms step: most of tide's bass, 13% of glass's notes, 2 to 5% in monolith,
dripping, aurora, full bloom, fog and lamplight. Those play now.

## Levels

No note is measured on the chip. How loud each part may get was worked out beforehand, from the tuned deal and three others, 46 minutes a piece. What passed full
scale was a few loud notes at once, so their parts have a ceiling; where that would have flattened a part, the piece is a little softer instead.

| | ceiling, of 127 (drums of 255) | softer by |
|---|---|---|
| Geiger | kick 185 | |
| dripping | kick 156, snare 153 | 2.3 dB |
| glass | the lines 78 and 80 | 0.7 dB |
| aurora | one line 78 | 2.8 dB |
| monolith | the line 112 | 2.3 dB |
| fog | both low parts 112 | |
| tide | the pad 76 | 2 dB |
| off-world | pad and line 80 | |
| full bloom | bass 102, kick 166 | 1.4 dB |

Room tone, wind, umbrella and lamplight have none. Tide's chords overlap when they are slow, so it is 0.9 dB softer at 1/2, 1.6 at 1/4 and 2.7 at 1/8. What is left is
one to three places in eight minutes that pass full scale, by 1.3 dB at most.

Against the loops, at x1 over two minutes: aurora 2.1 dB quieter, dripping 2.0, monolith 1.7, full bloom 1.0, glass 0.9, room tone and off-world 0.8, fog 0.5, wind 0.9
louder, the others within 0.2.

## What it takes

The rules: 3.2 points on average on the cycle model, 0.9 KB of stack.
