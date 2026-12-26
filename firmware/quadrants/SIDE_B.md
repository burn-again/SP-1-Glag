# Side B

A second harbor at each slider position. Side A is 0.12, sample for sample, but for [two harbors](#two-of-them-on-side-a) and, since 0.19, [Doom strums and Bouncing](README.md#doom-strums-bouncing), which are one. **On trial, page only: 0.20.1.** All of it is a
first draft; nobody has listened to it, and none of it has run on an SP-1. The released firmware is still 0.12, without side B.

"••" tapped twice turns the harbor over (the page has a button too); one tap still shows the battery. It takes four bars from
the next bar line, over two pivot chords: the first shares its notes with both keys, the second belongs to the new one, and the
echo and the reverb are wide open on the way. The side then stays as the sliders go from harbor to harbor, a place saved on
T1 to T4 keeps its side, and so a recorded mix can move between the two. For a second T1 and T2 light for side A, T3 and T4 for
side B. "••" and PLAY gives new lines.

| Code | Side A | Side B | Key | BPM | What plays |
|---|---|---|---|---|---|
| 0000 | Room tone | Long Notes | F Lydian | 60 | seven single notes, each alone on a loop of 17 to 32 s |
| 0001 | Hammer room | Two Hits and a Room | C Aeolian | 58 | a bass note every 11 beats, a muted snare every 17, an echo tuned to the root |
| 0010 | Off-world | Tide | E♭ Aeolian | 56 | two loops of chords that are all swell, 46 and 29 s, over a sub |
| 0011 | Doom | Murk | F♯ Hungarian minor | 50 | a call and a lower answer, 7 and 9 bars |
| 0100 | Rotating kit | Brush Hands | B♭ minor | 62 | a circle, taps and a soft kick, in 16, 13 and 21 beats |
| 0101 | Cut-up kit | Geiger | B Phrygian | 100 | the kit by chance, in 5, 7 and 11 |
| 0111 | Heavy dub | Black Hour | G Aeolian | 44 | brushes in circles, a chord with no root, whole bars of nothing |
| 1000 | Clashing loops | Glass, Lower | E Hirajōshi | 72 | vibes in 11 and 17 eighths, a ribbon that answers two octaves down |
| 1001 | Bouncing, with stops | Upright, Alone | C♯ minor | 48 | a bass that walks into each chord, 8⅓ bars; a far trumpet, 11 |
| 1101 | Parts taking turns | Off-Kilter City | A Aeolian | 102 | a given groove: bass 129⅓ sixteenths, drums 80, flute 160 |

The other six are the descents. Each starts bright, and at 1/4 it is let go and falls into a dark room, in another key (Last Ferry Home stays in its own):

| Code | Side A | Side B | Begins as Glag's | Bright | Dark | Lands on |
|---|---|---|---|---|---|---|
| 0110 | Dub | Canvas Room at Closing | Canvas Room | D Dorian, 84 | A Dorian, 62 | brushes, upright, Prophet, trumpet |
| 1010 | Lush arps | Glass Tower, Lamp Lit | Glass Tower | D major, 112 | B minor, 69 | vibes, upright, Rhodes, pad |
| 1011 | Doom strums | The Sequencer Sleeps | Rubycon | E Phrygian, 104 | A minor, 73 | vibes, pad, cello, bass |
| 1100 | Bells and skins | Rain Comes In | Repetae | F Dorian, 96 | C minor, 69 | brushes, upright, sax, Prophet |
| 1110 | City pop | Dub Goes Under | Smoke Blues, on two dub chords | A minor, 74 | F minor, 56 | brushes, upright, sax, Prophet |
| 1111 | Everything | Last Ferry Home | Lesnoto Brass, seed 4258188276 | G minor, 75, in 7/8 | G minor, 54, in 4/4 | brushes, upright, Prophet, trumpet |

## Two of them on side A

New in 0.17: Last Ferry Home plays on side A at 0111 (number 10), where Heavy dub was, and Glass Tower, Lamp Lit at 0110
(number 14), where Dub was. Both are also still on side B, at 1111 and 1010. With the sliders at the new positions and the
rocker at x1 they play the same notes as there. What the sliders do is laid out again, as others are up at home:

| Slider | Last Ferry Home, 0111 | Glass Tower, 0110 |
|---|---|---|
| F1 | down; up, the trumpet is louder, and in the dark its phrases are fuller | down; up, the two Glows are louder; in the dark the vibes, with fuller phrases |
| F2 | up; down, the drums are quieter | up; down, the harp is quieter; in the dark the Rhodes |
| F3 | up; down, the saxophone is quieter; in the dark the Prophet | up; down, the strings are quieter; in the dark the pad |
| F4 | up; down, closer and drier | down; up, more echo and room |

Glass Tower's far brush, which its F2 brings in on side B, is not at 0110: F2 is up at home there. They arrive and leave
over four bars and two pivot chords, as a turn to side B does. Heavy dub and Dub are still in the source and in the firmware
file (0.12): the two need the second Glag, so only the page has them (`AT_A` in `sides.h`, under `QD_DESCENTS`).

New in 0.19: Glass Tower's low arp, Glag's sequencer until then, is on Glag's harp, at both of its places. The notes, their steps and the
other three lines are the same. The harp is plucked as softly as it goes, on one side as the sequencer was, at the same loudness. It has less
under 90 Hz and more above 1.4 kHz than the sequencer had. Four strings may ring at a time (`SEQ_STRINGS`), and in the SP-1 version two.

### The SP-1 versions

New in 0.18: at these two places on side A the page has a switch between the SP-1 version and the full one, which works while
the piece plays. Both play the same notes, with the same dice, the same players and the same room; the switch takes 25 ms. The
SP-1 version is the same sums done in fewer steps (`gl_lean` in `glag_engine.c`). What differs in the sound, against the full
version, over 40 s of the bright part:

- Last Ferry Home: nothing over -54 dB under the music.
- Glass Tower: its two Glows are worked out at 12 kHz and come 0.1 to 0.2 ms later; each octave band of the whole is within
  0.2 dB. When a chord cannot be foreseen, the strings take up to 12 ms to find their notes, and start that much later.

What it costs, on the model of the processor. 1 is 1 % of 64 MHz; the heaviest harbors of 0.12 were kept to 57.5 on average
and 67 in the worst 2 ms, and a real SP-1 reads about 1.45 times the model. These are the pieces by themselves plus 2.2 for the
rest of the instrument, as if the SP-1's one Glag played them. (Glass Tower with the sequencer, weighed over the same seconds as here with the
harp: 58.0 and 65.9 at x1, 57.8 and 63.1 at x4.)

| | average | worst 2 ms |
|---|---|---|
| Glass Tower, bright, x1 | 58.1 | 64.7 |
| Glass Tower, bright, x4 | 56.4 | 61.6 |
| Glass Tower, let go | 54.6 | 59.7 |
| Last Ferry Home, bright, x1 | 51.9 | 62.8 |
| Last Ferry Home, let go | 58.4 | 65.0 |

Not in the firmware, and not run on an SP-1. There the one Glag would have to play them, as it plays City to Noir (`noir.c`).

The groove's notes are in `groove.h`: a bass, a drum and a flute part at 102 BPM, as they were played.

## The descents

They are Glag's pieces, played by a second Glag, whole, beside the instrument's own (`descents.c`, built only with
`QD_DESCENTS`, which only the page sets). The SP-1 has room for one. `descent.h` is their conductor: who plays, how loud, in
which key and how fast, on the curves of Glag's City to Noir. `descents_names.h` gives the second Glag's functions other names.

- **Against the sketches they come from.** On its own clock each is the same, sample for sample, through its bright half, the
  pivot and the way down, and to within 5 steps of 32,768 where the Prophet plays (Quadrants' quicker Prophet). One thing is
  left out on purpose: the wood click in the Pulse, in Rain Comes In.
- **In Quadrants** it follows the instrument's clock. The part is the same, but the arrival changes the tempo for the first
  bars, and that can make its dice fall another way.
- **Bright until let go.** The sketches let go by themselves after 10 to 16 bars and end. Here it waits for the rocker, and the
  dark room goes on. Back above 1/4 it crosses, over four bars, to a fresh bright start.
- **The rocker.** 1/2 loosens it: sticks turn to brushes, lines go dark, steps go, notes scatter, a filter closes, the brass
  gets farther away. 1/4 lets it go. 1/8 is the dark room with its last voices, slower. x2 and x4 are a move of each one's own
  (web/notes.js has them all). The sketches had none of this but the letting go. [x8](README.md#x8) is the same four things as on side A.
- **The sliders** change how loud the parts are, F4 the echo and the room. Down does not silence a part: it goes to 0.3. A slider
  that is down at home can bring one thing the sketch lacks: F1 a far trumpet at 0110, F2 a far brush at 1010 and the hammer at 1011.

## How it works

`side.c` is the player and the way over, `sides.h` the harbors: a row each, and a table of lines. A line is one thing that goes
round on a loop of its own length: a note, chords, a phrase, a table of hits, hits by chance, an answer to another line, a
walking bass, or something another line sets off. Lengths are in 1/60 of a sixteenth, and nothing is snapped to the bar.

- **Leaning.** In a loop of two bars or less something changes every time round. One chord at a time goes up an octave, a fifth
  or a seventh in the harbor's scale, never the same twice running, and comes back.
- **Shapes and filters.** Each chord gets an envelope of its own, by its length, between struck and swelling. Each voice has a
  filter that wanders at a pace that itself wanders, and now and then sputters.
- **Range.** Nothing goes over D5 (74), except the groove's flute, which stays as it was played. When two voices are too low
  together, one goes up an octave.
- **Meetings.** With F4 up, when two loops are about to end together, the rest drops out before it and returns on it. The
  groove is left alone.
- **The rocker.** Every stop has a move of its own (`.at` in the harbor's row) besides the pace. x1 undoes it. Chords change
  no slower than at 1/4 and no faster than at x1.
