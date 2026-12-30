# Quadrants

An instrument of arps, breaks, pads and textures for the SP-1, on Glag's voices. "Quadrants" is a working
name. Version 0.22, in the firmware file and on the page; the plan it grew from is [HARBORS.md](HARBORS.md).

With all four sliders at an end, up or down, you are in one of **sixteen harbors**. Each has its own key,
scale, chords, tempo and instruments. The harbor you are in is **home**, and it stays home while you move some of the
sliders: they remix it. Only when all four are at another harbor does that one come in, over four bars.

Notes are made, bent and played inside the instrument. No MIDI comes in or goes out over USB.

Every harbor has an arp and a pad that no other has, on a voice that no other has.

0.21's harbors have run on an SP-1, which measured its own load ([the tour](#the-tour)). 0.22 hasn't yet: its numbers come from the cycle model.

**New in 0.22.**

- **The SP-1's speaker plays both sides.** It has one, and until now half of the image was missing from it: Rotating kit's right side is at times 8 dB
  louder than its left. By itself it now plays the middle of the two. With headphones in, the sound is stereo, sample for sample as before; if the
  jack can't be asked, it is stereo too. Going over takes 20 ms and makes no click. One channel is also cheaper: 2.2 points on side A, 1.3 on side C.
- **More sound in hand.** Five blocks wait, not one: a slow moment has 12 ms before the sound breaks up, not 4. A slider or a button is heard after 16 ms,
  for 8.
- **The busiest code runs from RAM** (`device/app/hot.ld`), where the CPU doesn't wait for the flash: about 4 points on the model.
- **Less sits out.** [The limit](#the-cpu) is 66 points, for 57.5, as it was with side C. At Lush arps at 1/4, x2 and x4, and at City pop and Everything at x2 and x4,
  what used to sit out now plays, on the page as well. Everywhere else, with the sliders home, the samples are 0.21's.
- The four voices share their strings and Kits, as with side C: 29 KB of RAM back, of which the code in RAM takes 20 and the sound in hand 1.5. 17 KB is free.
- [Side C](SIDE_C.md)'s chords begin all at once.

**The firmware file was 0.12 until 0.21**, so everything below that says "in the source" came with that: Bouncing and Doom strums are one
harbor, and the pads fade when PLAY stops. What is on the page only stays there: x8, the ducking, keeping what was heard, Last Ferry Home and Glass
Tower. At 0111 and 0110 the SP-1 plays Heavy dub and Dub. Beside it is [a test file that tours the harbors by itself](#the-tour) and logs the load.
0.12 is in the history, at `e8f4474`.

**New in 0.21, on the page and in the source.** Side B, a second set of sixteen harbors that was on trial on the page from 0.15, is out, and so is
the "••" double tap that turned to it. The sixteen harbors here sound as in 0.20.1, sample for sample. Side B is in the history, up to `f2bf5d6`.

**0.20.1, on the page and in the source.** When PLAY stops it, [the pads fade](#controls), where they used to stay until the next start: a held
note's end is counted in the beat's time, which stands still then.

**0.20, on the page only.** The page [keeps what was just heard](#keep-that-and-clips), as two minutes or as loops with stems; the rocker has
a seventh stop, [x8](#x8), which is not faster but has no drums; and there is [a ducking to try](#a-ducking-to-try). None of it is in the
firmware, and at every other stop, with that ducking off, the page sounds as 0.19 did, sample for sample.

**0.19, one harbor of two, in the source and on the page.** Bouncing (1001) and Doom strums (1011) are [one harbor](#doom-strums-bouncing), and the rocker goes from the one to the other.

**0.17, on the page only.** [Two harbors are played by a second Glag](SECOND_GLAG.md), which only the page has: Last Ferry Home at 0111 in place of Heavy dub, and Glass Tower, Lamp Lit at 0110 in place of Dub, each in two versions: in full, and [one light enough for the SP-1](SECOND_GLAG.md#the-sp-1-versions). The firmware file is 0.12, with Heavy dub and Dub.

**On trial, page only: 0.14 A/B/C.** In Room tone that page (the later ones play A alone) has A, 0.12 as it is; B, with [the octaves on the move](#room-tones-chords), as in 0.13; or C, the same but up an octave, a 5th or a 7th. The source and
the firmware play A, and have B and C switched off (`qd_evolve`).

**New in 0.12,** in Room tone (0000): the hum's [two piano rolls](#room-tones-chords) play at once, as two voices, each with its own loop, envelope and wandering filter. The first swells and
the second is struck.

**New in 0.11.2,** also in Room tone: the hum has two wandering filters and no longer hisses. Its warble
slows down, speeds up and sputters, and so do the rain's drops.

**New in 0.11.1,** also in Room tone: its tempo is 90 BPM, the piano rolls', and the chords change where they do there. The rain's drops are smooth, with no noise in them,
and drops and wash are at 60 % of the volume they had.

**New in 0.11,** all in Room tone (0000): the hum plays [thirty chords](#room-tones-chords) given as two piano rolls, note for note, and the rain is
heard from inside the house. The other fifteen harbors play the same samples as in 0.10.

## Keep that, and clips

On the page only. Every 20 seconds it copies the whole instrument, and it writes down every move. The same instrument given the same moves makes
the same sound, so the last two minutes can be played again, faster than they were, in a worker: `QDAgain` in web/page.html. What comes out
is what was heard, sample for sample, before the volume.

- **Keep the last 2 minutes** gives one take.
- **1, 2, 4 or 8 bars** gives a loop, from bar line to bar line. A drop cuts a bar short; then it is the bars before it. What still rings at the
  end is added to the start, and what rang over from before the first bar is taken away, so it goes round with no gap.
- **Stems** are the arp, the drums, the texture with the bass, and the pads: the clip played four times more, each time with one part. The way out
  bends loud sounds a little, so the difference is shared out among those that sound. They add up to the clip exactly.

They are 16-bit WAVs at 48 kHz in a zip, named after the harbor, the key, the tempo and the bars. Until one is saved it is only in the open page.

### A ducking to try

Off, everything is as it was: Glag's dip, on Glag's clock, with F2 and F4 up, on Glag's own channels. On, the arp and all the pads dip with
Quadrants' own kick, or with the beat where there is none: 3 dB, and up to 5 with F2 and F4 up. Not in Last Ferry Home, Glass
Tower or noir. `duck()` in `beyond.c`.

## The harbors

F1 is notes, F2 breaks, F3 pads, F4 drama. A harbor's code is F1 F2 F3 F4.

| Code | Harbor | Key | BPM | Arp | Kit | Pad | Texture |
|---|---|---|---|---|---|---|---|
| 0000 | Room tone | D Dorian | 90 | | the hammer | Hum | Tuned rain |
| 0001 | Hammer room | E Phrygian | 52 | | the hammer | Bowed iron | |
| 0010 | Off-world | B Lydian | 60 | | | Off-world's saws | Music box |
| 0011 | Doom | E Aeolian | 48 | | | Choir, low | Frozen chords |
| 0100 | Rotating kit | G Dorian | 92 | | Rotating kit | | |
| 0101 | Cut-up kit | D Phrygian | 96 | | Ratchets and zaps | | |
| 0110 | Dub | A minor pentatonic | 74 | | Hands on skins | Dub chords | Tape haze |
| 0111 | Heavy dub | D Aeolian | 70 | | Shaped noise, a one-drop | Melodica | Tape haze |
| 1000 | Clashing loops | A Dorian | 96 | Clashing loops | | | |
| 1001 | Doom strums, bouncing: at x4 | E harmonic minor | 88 | Bouncing | | Drone | |
| 1010 | Lush arps | D Ionian | 76 | Two players | | Strings | Frozen chords |
| 1011 | the same harbor: at 1/4 | B Aeolian | 54 | Slow strums | | Low bows | |
| 1100 | Bells and skins | E Aeolian | 96 | Thumb pianos | Skins between bells | | |
| 1101 | Parts taking turns | A Aeolian | 104 | Handed on | Rungler | Pad in turns | |
| 1110 | City pop | G Ionian | 108 | Guitar | Clean machine | Rhodes | |
| 1111 | Everything | C Ionian | 100 | Adding up | Cells | Overtones | Grains |

What each harbor does, what inspired it and where it came from is on the page, under the map, and in
[web/notes.js](web/notes.js).

**As built, one harbor falls short of this table.** In Room tone only the gusts and the drops of Tuned rain play. The
tuned drips need more F3 than the 0.35 it has there.

Three rows of the character table have a gate nothing plays through at home: 0101 and 1100 have a pad only when F3 comes up, and the
Rhodes of 1110 is struck, not held. In 1111 the gate takes the place of the breath.

A chord lasts two bars or four; Off-world has both. Room tone's keep [times of their own](#room-tones-chords). Tissue and clank,
Sparse gongs and Chaotic clicks are in the build for later: the page can hold a part to any instrument.

Between harbors each slider drifts by itself, most of all near its middle.

## Room tone's chords

| | Chords |
|---|---|
| First voice | Em F Dm F Am F |
| | Dm Em C Em G Em |
| | G Am F Am C Am |
| | F G Em G Bdim G |
| Second voice | G Am F Am C Am |

Two piano rolls, at once and each at its own length. Their shortest chord is 8/7 of a bar in the first and 5/14 in the second, at 90 BPM: 3.05 and 0.95 seconds. In every
row the six chords last four, two, one, one, four and four times that, so they are off the bar lines, as they are there. Each starts on the nearest sixteenth to its place on
the rolls' rulers (`drawn_steps`, `second_steps`), at most 0.13 s away. The first voice's loop is 3:15 and the second's 15.2 seconds: 5 of the one are 64 of the other, 16 minutes.
In the first voice the fifth is at the bottom, then the third, then the root, a sixth between each. Halfway through its time a chord falls an octave, and the
second of each row closes up as it falls. The second voice's chords stand on their roots and stay. It plays **an octave higher than drawn**: where it was drawn, the two had notes under
131 Hz less than 25 Hz apart 95 % of the time, and an octave up 58 %. The first goes from 24.5 Hz to 262, the second from 87 to 330. `chord_drawn` in `quadrants.c` places the notes.

Not the rolls': the notes' shapes (`own` in `pads.c`). They go by the note's length, and each chord decides anew how far a voice leans from struck to swelling: the first voice is loudest after 10 to 58 % of
a note and sinks to 0.5 to 0.7 of that, the second after 1 to 10 % and to 0.3 to 0.45. The first lets go a moment before the next chord; the second's notes run into each other.

**On trial, B.** After two to four loops of the second voice, by its own dice, the two swap octaves for one loop: the second plays as it was drawn and the first an octave higher. The
first's chords don't begin where that loop does, so one is up if a third of it or more lies in the swap, for all of its time. Both voices are then low together for about a second a swap.
And one chord in six is lifted an octave by itself, never the same one twice running: another in each loop of the second voice, and in each row of the first's outside a swap. The highest note becomes 659 Hz;
from 330 up a note's overtones are shut off by degrees, or they would alias. Two runs of ten minutes had notes less than 25 Hz apart under 131 Hz for 49 and 53 % of the time, and A for 59. B costs 49.8 / 56.1,
at 1/8 56.7 / 60.0 and at x4 51.5 / 59.4.

**On trial, C.** B, but whatever goes up, the lifted chords and the first voice's in a swap, goes up an octave, a 5th or a 7th: by the dice, and never what that voice went up by the last time.
A chord moves whole, in steps of D Dorian, so a 5th or a 7th is as the scale has it there (B's 5th is a diminished one). In a swap the second voice still drops an octave.
Two runs of ten minutes: no interval and no lifted chord twice running in either voice, and notes less than 25 Hz apart under 131 Hz for 57 and 54 % of the time. It costs what B does.

At 1/4 and 1/8 a chord lasts two and four times as long. The hammer and the slow visitor take their notes from these chords too.

## Home

Until all four sliders are at another harbor, its key, chords, tempo, instruments, steps, echo and rests stay. What the sliders do
in the meantime is made of three things (`harbor.c`, `where()`):

- **Its own parts.** Where a harbor leaves a part out, the slider brings up a version made for it: the table below. Nothing is
  borrowed from the harbor the slider points to.
- **Which way it bends.** Each slider points to a neighbour. The nearer the sliders are to percussive ones, the harder everything
  gets: shorter and brighter notes, more hits, a chopped pad. Nearer to calm ones it softens: darker, longer, slower to start,
  fewer hits. The light pads slide from chord to chord. How percussive each harbor counts as is `HARD` in `harbor.c`.
- **The middle is a remix.** Around the middle of a slider the notes' and the drums' bar is cut into eighths that play out of order,
  dealt again every two bars. At both ends they are in order again.

| Code | F1 brings | F2 brings | F3 brings | F4 brings |
|---|---|---|---|---|
| 0000 | Music box drops | Drops of water | more of its own | the pauses and the arc |
| 0001 | Upright bass | Iron | Grains | |
| 0010 | Tenor | Breath | | the pauses and the arc |
| 0011 | Far trumpet | One low drum | | |
| 0100 | Even notes | | Turning wind, Grains | the pauses and the arc |
| 0101 | Plucked ratchets | | Wandering wave, Grains | |
| 0110 | Organ off the beat | | | the pauses and the arc |
| 0111 | Dub bass | | | |
| 1000 | | Ticks | Tape flutes, Tape haze | the pauses and the arc |
| 1001 | | Landings, from x1 | more of its own | |
| 1010 | | Bells and tambourine | | the pauses and the arc |
| 1011, the same | | Raked strings, to 1/2 | | |
| 1100 | | | Rubbed glass, Tape haze | the pauses and the arc |
| 1101 | | | more of its own, Tape haze | |
| 1110 | | | | the pauses and the arc |

A slider that is up at home and comes down thins its part out. It never takes it away.

## Another harbor, over four bars

It starts on the next bar line once all four sliders are there. No bar of silence, no jump.

| Bar | What happens |
|---|---|
| 1 | the old drums leave |
| 2 | the new drums come in |
| 3 | the new key and chords, on its first beat, with the new texture and pad; the old notes leave |
| 4 | the new notes come in |

The tempo glides the whole way. In the first bar, moving a slider back cancels it. A T glide or a mix goes through the same four
bars, but once a mix has touched a harbor it comes in, even if the mix has moved on.

## Glues

Each harbor has a **glue** of one bar: Wash, Stop, Hits, Kit alone, Root alone, Filter, Slowing, Stutter, Throw, Vamp or Fill. It is the seventh
bar of the arc, where F4 is past 30%. A glue whose part is not sounding becomes a Wash. The table is at the top of `char.c`, with each harbor's
steps a line, swing, envelope, filter, gate, echo length and rests.

- Lines keep their first notes when their length changes. In 0100 the kit's hits are spread evenly over its steps; the kick takes a
  little under half as many as the others, or it would play on nearly every step.
- The gate and the breath act on held pads. The dub chords, the Rhodes and the pad of 1101 are played, not held.

## The rocker is time

| Stop | What happens |
|---|---|
| 1/8, the drone | arp and kit stop; the pad holds, or home's own comes in where it has none up; chords last four times as long |
| 1/4 | half the arp's notes, long ones; the kit keeps the downbeat; chords last twice as long |
| 1/2 | half time |
| x1 | |
| x2 | shorter notes, loops that repeat exactly |
| x4, the rush | shorter still; the arp goes round its last four steps. The kit keeps its whole loop |

A stop divides the parts' own steps and never the beat, so bars, chords, glides and mixes go on as they were. Textures and the
hammer keep the beat's time. The stop stays from harbor to harbor.

At 1/4, 1/8 and x4 every harbor has a **visitor**, heard nowhere else in it: first one or two bars after the stop is reached, for one to
six bars, then again after one to six. At x2 it is only hinted at. It goes when the rocker or the character moves on.

| Code | Slow | Fast |
|---|---|---|
| 0000 | the room hums a tune of chord tones | a distant hammer, three against four |
| 0001 | a gong under every blow | the blows close up until they blur, then one alone |
| 0010 | the tenor at its own pace; the music box may follow a note of its | the chord is chopped, 5 in 16, turning every bar |
| 0011 | a bass walks down in half steps through an echo tuned to the root | the chord trembles faster and faster, then holds |
| 0100 | single drums ring as gongs | lines of 13, 11 and 7 steps, turning every bar |
| 0101 | the last beat comes back backwards | the last eighth repeats, shorter each time |
| 0110 | one hit a bar into an echo that holds itself | steppers, and twice the stabs |
| 0111 | the melodica sinks an octave; one far snare a bar | hats in twos, threes and fours over half time |
| 1000 | long notes in loops of 16, 13 and 11 | the loops shrink to 7, 5 and 3, then 5, 3 and 3 |
| 1001, 1011 | one strum spread over a bar | every ball runs backwards |
| 1010 | the two players at full speed, quiet and far off | a third player, a chord tone above |
| 1100 | 3 in 8, 5 in 13 and 4 in 11, weaving | the skins leave their steps and play along with the thumb pianos |
| 1101 | two-bar solos | turns of a sixteenth |
| 1110 | none: [down to noir](#down-to-noir) | day: home moves to C Lydian, the arp an octave up |
| 1111 | the parts leave one at a time, and return | every part on the same five steps |

### x8

On the page only (`beyond.c`). It is not faster: the parts step as at x1. The drums go, over a beat, and the rest is heard through one of four
things. Each harbor has its own; the page can change it.

| | What is heard | Harbors |
|---|---|---|
| Ambience | what the echo and the reverb give back, and the textures | 0000, 0001, 0011, 0111 |
| Frozen echo | four to sixteen sixteenths of the parts and their echo, caught at each chord, round and round with no seam | 0010, 1100, 1101, 1110 |
| Grain delay | pieces of the last 2.7 s on the sixteenths: at pitch, an octave down or up, or backwards | 0101, 0110, 1010, 1111 |
| Note clicks | no instruments: one dark pulse a note, 1.2 to 5.5 ms, longer the lower, most of it into the echo | 0100, 1000, 1001, 1011 |

Rotating kit and Cut-up kit have only drums at home, so there their own arp and pad come in, as their sliders bring them. At 1001 and 1011 it is Bouncing that is heard. There are no visitors. Each is made a little softer than x1 is
there (`TRIM`): about 4 dB, the clicks about 7.

## Down to noir

At City pop (1110) the rocker's slow stops divide nothing. They lead to Glag's City to Noir: City Pop II's D+, with the first of its shift
presets. Glag's own song form, chords, players, envelopes and levels play it; `noir.c` starts them on a bar line and gives them each sixteenth.

| Stop | What plays |
|---|---|
| x1 and up | City pop |
| 1/2 | the way down, then noir: brushes, the upright in two, an open Rhodes, a trumpet |
| 1/4 | the same without the trumpet |
| 1/8 | the drift alone: the Prophet and the upright |

1. **The dub, four bars.** Em9 for two, B7(b9) for two. The kick on every other downbeat, what is left of the drums in the echo, the echo a half
   note long. The tempo comes halfway down.
2. **The drift, twelve bars, in E minor.** The brushes take over, fade, are silent in bars 7 to 9 and rise again. The Rhodes comps for three bars, then the
   Prophet has the chords. The upright enters. The tempo settles at 72%, about 78.
3. **Noir,** eight bars, over and over. The Rhodes is back, and the trumpet may play.

Back at x1: Cmaj9 for two bars, D13 for two, then City pop. A rocker turned back on the way turns at the next bar line. Leaving for another harbor
is the usual four bars, from whichever key is sounding. F2 is the brushes, F3 the chords and F1 the trumpet. Under a held punch-in the trumpet
rests, and under the frozen reverb the chords too: that pays for it. A fifth up or down waits until City pop is back.

**What differs from Glag's:**

- The dub has City pop's own machine and Rhodes, where Glag's has its Kit and a guitar, and no bass, where Glag's has about a note a bar. The harbor's
  guitar goes out over the first bar.
- The trumpet waits until the Prophet has gone. In Glag's it enters in the drift's second bar. The three together are over the CPU limit.
- Glag's song goes on to a build after the drift. This goes straight to the noir band and stays.
- City pop is at 108 in G here, 96 in A there. On the way up the tempo climbs over the four bars, and City pop goes on with its own third chord.
- Everything is 8.5 dB louder, as City pop is here. Noir is about 1 dB lower against City pop than in Glag's, which has a compressor over all of it.
- A chord may sit an inversion away, as it leads on from other chords. The brushes' noise comes from a quicker generator.

## Controls

| Control | What it does |
|---|---|
| T1-T4 tapped | the sound glides to that saved place over two bars; tapped again, back to the sliders |
| T1-T4 held 1.5 s | saves where the sound is. At power-on: Off-world, Dub, Doom, City pop |
| PLAY held, T's pressed | records a mix, a move for each T; let go of PLAY and it loops |
| a slider moved during a mix or at a place | takes over that slider only |
| PLAY tapped | start / stop. After a stop the pads and held basses fade in two seconds, and the echo and the reverb ring out. The next tap brings the same chord back, in 0.4 s |
| PLAY held 0.6 s | the last mix off or on |
| RWD / FFWD tapped | time a stop slower or faster; for a second the side lights show it, one for the drone, all four for the rush |
| RWD held | the record drags, pitch and all |
| FFWD held, let go | a build, then about a beat of silence, then everything lands on the root |
| •• + T held | T1 the echo repeats, T2 the tape stops, T3 the echo runs backwards, T4 the reverb freezes |
| •• + RWD / FFWD | the key a fifth down or up, on the next bar line |
| •• + PLAY | new lines; the key, the places and the mix stay |
| T1 + T2 held | the average audio load, as a number on the lights |
| T3 + T4 held | the worst 2 ms block of the last five seconds |
| VOL | output level |
| •• held 3 s | power (the shell's gesture) |

Places and mixes last until power-off. The sliders cannot be read while a T or PLAY is down: they hold still
then.

**The lights.** Above T1-T4: dim, a place is saved; bright, you are there; pulsing, on the way. All four flash
as a harbor is entered. On the side, from the •• end: where the four sliders of the sound are, with a dip on
each beat; all pulsing while a mix is recorded.

**Reading the number.** The lights above T1-T4 are the tens, worth 8, 4, 2 and 1 from the left. The side
lights are the ones: 8 at the •• end, 1 next to PLAY. 0110 above and 0011 on the side is 63%. The page has
a decoder.

**PLAY with T2 or T3** has never been measured on an SP-1, only modelled. If a light does not answer there,
recording a mix needs another press.

## Breaks and drama

- **Dropouts** follow F2, and F4 doubles them: from an eighth missing now and then to the parts taking turns.
  A pattern lasts two bars, and two times in three it is the harbor's own.
- **The arc** follows F4: six bars growing, a bar of the harbor's glue, then a pause of a beat, two beats or a bar, then
  the return on the root, with a kick, or the hammer where F2 is down.
- All of it is muting, so it costs nothing.

## The arps

Sixteen, one for each harbor, each on a Glag voice no other uses. (The Bass plays in one harbor now, not two; so do the Seq and the
Marimba.) Every preset is three lines on one channel, walking the same chords. F1 brings the lines in
one after another, then makes them wilder. A slow wave on each line moves its loudness and, by
preset, how many notes it plays, how high it goes or how slowly it strums. Changing instrument keeps
the key and the chords, and brings new lines.

| | Preset | Voice | What it does |
|---|---|---|---|
| 1 | Clashing loops | Seq | loops of 16, 7 and 5 steps, below |
| 2 | Two players | Marimba | one pattern of twelve steps, or as many as the harbor gives it, twice. The second player pulls ahead over 2 to 8 rounds, locks one step further on, waits, and moves again. A third line sounds an octave up where both land on the same note. The pattern only changes when they are together |
| 3 | Bouncing | Koto | balls dropped every 16, 14 and 20 sixteenths (half as often below F1 0.35). Each gap is 0.72 to 0.85 of the last until it buzzes and stops. Near the top of F1, some run backwards |
| 4 | Slow strums | Harp | a chord rolled over 5 to 8 notes, a second hand answering halfway, often the other way, and a loop of five high dotted eighths over them |
| 5 | Thumb pianos | Kalimba | twelve steps a bar. Two hands, one low and one high, share seven of them and leave five to the skins of 1100. Every other bar backwards; every eight bars one of the seven moves |
| 6 | Music box drops | Music box | 0000: a few notes in loops of 13, 22 and 21 steps |
| 7 | Upright bass | Upright | 0001: a note every half bar, then two lines over it |
| 8 | Tenor | Sax | 0010: phrases of one to five notes, below |
| 9 | Far trumpet | Trumpet | 0011: long notes and long gaps, a second one under the first |
| 10 | Even notes | Vibes | 0100: hits spread evenly over 16, 7 and 12 steps, more of them with F1 |
| 11 | Plucked ratchets | Pizz | 0101: each note plays 4 to 6 times, every gap 0.8 of the last |
| 12 | Organ off the beat | Organ | 0110: short notes on the off-beats |
| 13 | Dub bass | Bass | 0111: nothing on the first beat, the root on the third |
| 14 | Handed on | EP | 1101: a tune of eight tones, handed from line to line, below |
| 15 | Guitar | Guitar | 1110: a low line under the palm, and chops of two strings between the beats, on the same two for half a bar |
| 16 | Adding up | Piano | 1111: a figure that takes in one more tone each time it has been played twice, below |

### The tenor

The Living LFO's phrase writer (`offworld.c`). A motif comes to rest on the chord's third, seventh, fifth or a colour, seldom at home; it comes
again on the chord there is by then, changed a little; sometimes an answer; then whole bars of breath. How full it is comes and goes over four
minutes, and rises with F1. Three times in four at most, a low sine gives the phrase's last notes back, fitted to the chord sounding when they play.

### Clashing loops

Three loops run on one clock, here at their own lengths; a harbor or a visitor may give them others:

| Loop | Steps | Register | Lines up with the bar |
|---|---|---|---|
| 1 | 16 sixteenths | low, its first step the chord's root | every bar |
| 2 | 7 sixteenths | middle | every 7 bars |
| 3 | 5 eighths | high | every 5 bars |

- All three start together again only every 35 bars.
- Each loop walks the same chord, which changes every four bars. The tones stay in one register,
  so notes two chords share hold still.
- Each loop has its own slow wave, a whole number of its loops long. The wave moves how loud the
  loop is, how many of its steps play and, at its top, its octave.
- When a loop turns over, one of its steps sometimes moves, so it slowly changes.
- At most two loops start a note on the same sixteenth; the quietest of three waits.
- Glag's Seq plays all three, into its dotted-eighth echo and Chamber reverb.

### Handed on

In each eighth one line has the tune, for two notes. The next line begins on the tone it stopped at, an octave higher or two octaves
lower. At 1101 the parts take turns by the eighth, so there it comes to one line a bar. When the eight tones have gone round, one of
them may change, for all three lines. F1 brings in the second and third line, then notes that hit twice.

### Adding up

The figure starts as three tones and grows to four, or with F1 up to twelve, then gives them back one by one. Where it begins therefore
moves against the bar. The second line plays it half as fast, an octave up; the third marks each new beginning. A new chord
begins the figure again, as long as it is by then.

## The breaks

Three lines each, tuned to the chords the arps play. F2 at the bottom is silence, then the lines come in one
after another, and the upper half makes them stranger. The percussion has its own dice.

| | Preset | Voice | What it does |
|---|---|---|---|
| 1 | Ratchets and zaps | Kit | a low thump on the chord's root; bursts of 3 to 11 hits on a tuned string drum or the snare's wires, each gap shorter than the last; synced saws sweeping down. High up, some bursts slow down instead and some zaps break up into noise |
| 2 | Tissue and clank | Kit | a struck pipe in seven eighths; tissue paper stroked over a microphone for 1 to 6 sixteenths; a soft tuned skin in five. High up, a shaker between the strokes and one-bit pipes |
| 3 | Sparse gongs | Gong | a low gong at most once a bar, a higher one at most every dotted half; the pair repeats every 60 bars. High up, mallet rolls that swell into the low one |
| 4 | Chaotic clicks | Perc | the rhythm is x = r x (1 - x), once a sixteenth, and F2 is r: two values low down, chaos past two fifths. Wood follows one number, a tabla a second, and glass rings where they come close |
| 5 | Rotating kit | Kit | 0100 only: kick on the chord's root, snare with ghosts, hats. High up they trade places for a bar: the kick's rhythm on the snare, the snare's on the hat. F1 and F3 slide the kit between Glag's four |

### Light drums

`drums.c` makes the rest itself, at 24 kHz, mixed in before Glag's echo and reverb: no samples and no square waves. The kinds of drum are
those of TINY for Lich that suited: shakers, struck skins, bars and bells, a drum made of a string, a rungler, a wandering wave, and filtered noise.
The code was written here. `kits.c` holds the sounds and which plays when.

| | Preset | Harbor | What it does |
|---|---|---|---|
| 6 | Skins between bells | 1100 | two tuned skins on the five steps of twelve the thumb pianos leave, and a little bell |
| 7 | Rungler | 1101 | two oscillators and a shift register deciding for each other, a hard kick under them, a sizzle over them |
| 8 | Shaped noise | 0111 | filtered noise alone: a thump and a gated snare on beat 3, hats, some backwards. Every three bars at most, a snare goes into the echo |
| 9 | Cells | 1111 | sixteen cells, a new generation a bar by rule 30, 90, 110 or 150. A cell and its neighbours pick one of five drums, or a rest |
| 10 | Hands on skins | 0110 | a heartbeat on 1 and 3, each with a soft beat before it, a hand drum, maracas |
| 11 | Clean machine | 1110 | kick, a gated snare on 2 and 4, hats in sixteenths, a tambourine off the beat |
| 12-19 | Drops of water, Iron, Breath, One low drum, Ticks, Landings, Bells and tambourine, Raked strings | 0000, 0001, 0010, 0011, 1000, 1001, 1010, 1011 | what F2 brings where home has no drums |

Hits wait their turn, one every 2 ms, because setting several up in one block would make it a long one.

**The hammer** (`room.c`) plays where F1 and F2 are both down, except in Off-world: soft knocks tuned to the chord's root, in groups of
three, four or six, almost all of it in the reverb.

## Doom strums, bouncing

One harbor at two places, 1001 and 1011: F3 is at home at either end, and going from one end to the other is no crossing. The rocker decides
what it is. At 1/8 and 1/4 it is Doom strums and at x4 Bouncing, both as in 0.12, sample for sample when it starts there. Between them:

| | 1/4 | 1/2 | x1 | x2 | x4 |
|---|---|---|---|---|---|
| Notes | the strum and its answer, on a harp | the last string of each goes on falling like a ball | the whole strum falls, each time with two strings fewer | three balls, each landing first as a strum of three | three balls, on a koto |
| Chords, in B | i9, ♭vi9, iv9, v11 | i9, ♭vi9, iv9, *I7sus♭9* | i9, *♭vii9*, iv9, *I7sus♭9* | i9, *♭vii9*, *♭IImaj7♯11*, *I7sus♭9* | *iv(maj9), ♭vii9, ♭IImaj7♯11, I7sus♭9* |
| BPM | 54 | 61 | 69 | 78 | 88 |
| Pad | low bows | low bows | the bows, on the drone's root and fifth | the drone | the drone |
| Echo | dotted half | half | dotted quarter | quarter | quarter |
| With F2 | Raked strings | Raked strings | Landings | Landings | Landings |

The chords in italics are Bouncing's (at x4 its own i, iv, ♭VI and V in E). Each lasts as long as where it is from: two bars or four.
From stop to stop the harp is plucked harder and rings shorter, until it is a koto (`GL_HOST_NAIL`), and the pads' loudness, 5 dB apart,
is evened out. A move of the rocker changes the tempo over a few bars, chords and key on the next bar line, and one instrument a bar.
F3 halfway pulls each end where it did before: the bows sink at 1/4, the drone and a texture rise at x4. The rows are in `harbor.c`
(`row_at`), the notes in `arps.c` (17). 1/2, x1 and x2 were measured, and heard by nobody yet.

## The pads

Sixteen, one for each harbor. Most hold: a note two chords share stays, the others go to the nearest, and a note that has to go is let go
before the chord changes. Three are struck: the dub chords off the beat, one in four into the echo; the Rhodes, which comps; and the
pad of 1101, in its own two eighths of a bar.

**Four on Glag's voices:** Drone (1001), Strings (1010), Pad (1101, struck) and Rhodes (1110). Super, five saws a note, is left for the
page's test menu. A held Pad also stands in when the
processor is full, and for the Rhodes at 1/8.

**Off-world's saws** (0010), in `offworld.c`, at 24 kHz: the chord's root, fifth, third and seventh, five saws each, 11 and 21 cents apart, over a
sine, all through the Living LFO's chorus. A held bass goes down to A0, 27.5 Hz. On a new chord it dips, its notes slide over, and it swells for 2.5 seconds. Its filter goes from low-pass
to band-pass to notch and back in 59 seconds. A saw is the slope of a parabola, so each phase is squared, all twenty are added with their loudness, and only
the sums are differenced, once a side: about 10 points, sine, bass and filters included, where one of Glag's five-saw pads took 15.6. The chorus adds about 2. When the processor is full it plays twelve.
At 1/4 and 1/8, where the filter all but stands still, it is 2.5 dB down. Against the original it is within about 1 dB from 125 Hz up at x1, 1 to 2 dB narrower at x1 to 1/4 and 3 dB
wider at 1/8. The reverb is the light one, with a longer tail in this harbor. At the slow stops the bass comes more often, as chords here last half as long.

**Eleven made in `airs.c`,** at 24 kHz, for about half of what the Super costs. They follow each harbor's envelope, filter, gate and dropouts;
Glag's own Choir and Cello keep to envelopes of their own, which is why those two are not used.

| Pad | Code | How it is made |
|---|---|---|
| Hum | 0000 | two voices of three notes, each one tone and a few overtones; two oscillators 0.15 to 0.8 Hz apart, wandering; each voice with a slow filter whose speed wanders, and now and then three to seven soft dips in a row; an envelope of each note's own, which the filter follows. Its table is read on a line between its points: in steps, notes this low hiss. The six notes are worked out at 6 kHz and brought up together |
| Bowed iron | 0001 | an iron bar's partials, 1, 1.51, 2.42 and 3.76, each with a loudness that wanders |
| Choir | 0011 | overtones shaped as oo and as ah, a vibrato that comes in late |
| Turning wind | 0100 | white noise through resonances on the chord, each loudest in turn, once a bar |
| Wandering wave | 0101 | a wave through twelve points that each take a small step five times a second |
| Dub chords | 0110 | a saw, and one that rings at its fifth and sixth overtone; the filter goes from the second to the first |
| Melodica | 0111 | a reed's overtones, two reeds 0.9 Hz apart, a shallow vibrato, a little breath |
| Tape flutes | 1000 | a flute's overtones, breath, and a pitch that wavers as a tape's does |
| Low bows | 1011 | a bowed string's overtones, a late vibrato, a bow that leans in and eases off |
| Rubbed glass | 1100 | nearly sines, 1.1 Hz apart, high up |
| Overtones | 1111 | twelve overtones less two, each swelling and going in its own time |

- **One wave, two columns.** An oscillator reads its wave from a table with the filter shut in one column and open in the other. How far
  it reads between them is the filter, so a filter costs nothing. The table is drawn from the overtones in 64 ms, while the part is silent.
- **Two that never repeat.** The wandering wave and the overtones draw one column while the other plays, then cross over.
- **Two sides.** Each voice's two oscillators are apart, one more to the left, one more to the right.
- **Gliding.** When a remix is soft, their notes slide from the last chord's.

## The textures

Three lines each, with their own dice, but for the music box, which has one. The first, second and fourth are made from what the other parts play.

| | Preset | Made from | What it does |
|---|---|---|---|
| 1 | Grains | the last 1.37 s of the mix | a loop of sixteen, each step a piece from 2 to 7 sixteenths ago; bursts an octave up; pieces backwards. High up, fifths, fourths and stutters |
| 2 | Tape haze | the echo's own tape, 4.1 s | read at half speed, backwards, and at a quarter speed, with wow. High up the haze goes back onto the tape. Four minutes of that at full does not build up |
| 3 | Tuned rain | noise and sines | rain on the roof, heard from inside the house: two low bands of noise in gusts, through a low-pass at 1.26 kHz (60 % of the way from 20 Hz to 20 kHz); soft drops, most of them faint, at a pace that wanders between about 2 and 40 a second, with some ten sputters of three to nine a minute; each is one blow on a resonance at 160 to 380 Hz, with a low-pass of 24 dB an octave at 500 Hz over them all; and drips that each rise into a note of the chord. High up, a downpour |
| 4 | Frozen chords | a second of the reverb | caught early in each chord and held as a drone, with an octave below and bright pieces above. High up it is chopped by its row |
| 5 | Music box | its own voice, after Glag's | 0010: one of four phrases of six to eight of the chord's notes, a note every 0.36 s at every rocker stop, then 6 to 14 s of nothing |

- **Out-of-tune catches.** A zap mid-sweep in the reverb would drone for a whole chord, so Frozen chords
  listens on 24 notes while it catches, and tries again when too little of it is on the chord. A drone can
  then come in late, and on about one chord in 25 not at all. Without this, 6 to 15 of 88 chords were
  mostly off the chord; with it, 2 or 3.
- **Pieces** (`grain_run` in `texs.c`): up to nine at once, in whole numbers at 12 kHz.
- **A ceiling** turns the textures down for a moment when several pieces catch the same loud hit.
- **Their step** comes 5 ms after the others', so that no 2 ms block has to start everything.
- **Their memory** is the 32 KB Glag keeps for a reverse reverb, which this instrument does not use.

**The music box** (`offworld.c`) is the Living LFO's (`tw_start` and `note_on` in its `ll_synth.c`): the same phrases, pace, range and
rests. At 1/4 and 1/8 another phrase may follow: 0.6 s after a new chord (30 in 100), during a note of the tenor's (15 in 100), or now and then of
itself. The notes come in over 4 ms, 0.17 s at 1/2, 0.67 s at 1/4 and 1.5 s at 1/8, die away in 1.57 s, and each has its own place between the
sides. Against the pad, between 354 and 1414 Hz, it is 11 to 12 dB down at every stop, and the Living LFO's 11.5 to 12.6. At 1/4 and 1/8 it stays
narrower than there (the sides 4 dB under the middle, there level). A note is three resonators for its first quarter of a second, then one: 4.7
points while a phrase plays, where Glag's voice cost 5.2. Off-world's reverb is long at every stop, so the slow ones no longer add to it.

## Flashing

1. Open <https://solderless.engineering> in Chrome or Edge.
2. Hold **T1 + T4** while you plug in USB-C.
3. Choose `device/release/quadrants-sp1.bin` and flash it.

The image never writes to the bootloader (`check_image.py` checks this), so the same steps put
Glag or Wakes back. Never run any eMMC format script.

### The tour

`device/release/test/quadrants-sp1-tour-78b021b.bin` is 0.21, and plays itself from the moment it is on: sixteen harbors, each
one slider from the last. In each it measures x1 (16 s), x4 (10 s) and 1/8 (12 s) with their visitors, and then the next slider resting at 50%
(10 s); City pop has the noir band at 1/2 too. Last, all four at 50% (20 s). 1001 and 1011 are one harbor, measured at 1011. A round takes about 24
minutes, and then it goes round again.

It moves the sliders and taps RWD and FFWD, and nothing else. Touch a slider or a button (VOL aside) and it is yours at once; the tour goes on
30 seconds after the last touch, with the place it was at. While PLAY has it stopped, it waits.

Each place gives one line on the USB serial port, over that place alone:

`QUAD 1110 City pop  F2 50% to Lush arps  x1  plan 49.2  avg 70.3%  max 86.1%  late 0, behind 0.0 ms  lean 0`

`plan` is the points of the model, `avg` and `max` the share of its 2 ms a block took, `late` the blocks that took more than all of it, `behind` (from 0.22) how
far the sound fell behind at most, of the 12 ms it has, and `lean` the most that sat out. The whole table comes again at the end of a round, and whenever a terminal opens the port, so it can be opened at any time.

The code is `device/app/src/qd_tour.h`, built only with `-DQD_TOUR=1`. `host/tour.c` runs it on a computer.

### The tour with side C

`device/release/test/quadrants-sp1-sidec-<commit>.bin` also has [side C](SIDE_C.md). Its tour has three parts, 32 minutes in all, and then goes round again:

1. 7 minutes: what is hardest to play. Umbrella, full bloom, fog and monolith at x1 and x4; Room tone at 1/8, City pop, Everything and Lush arps at x4.
2. 12 minutes: side C's pieces, each turned over to, at x1, x4, 1/8 and frozen, and back.
3. 12 minutes: side A's harbors at x1 and frozen, the way from Lush arps to Doom strums, and all four sliders at 50%.

A line has the side after the harbor's number, `A` or `C`. T4 marks the place that is playing, and the tour goes on. Each part's table comes when it is over, and
the whole one whenever a terminal opens the port.

### The tour with the crossings

`device/release/test/quadrants-sp1-open-<commit>.bin` also has [what happens between two harbors](OPEN_WATER.md), on both sides. Its tour is another one: open water, with
several sliders partway, all of it at x1. It has five parts, 29 minutes in all, and goes round again:

1. 12 minutes: 40 places, 20 a side: the 8 heaviest, the 4 loudest, the 4 quietest and the 4 furthest from home of 960 played on a computer.
2. 7 minutes: 8 harbors, where all four sliders drift through the middle, each on a slow wave of its own.
3. 4 minutes: rough hands. A slider thrown from end to end in 60 ms; back and forth over a part's change four times a second; all four thrown at once; out again
   on the way into a harbor; the side turned over, frozen, and the punch-ins, all in mid-water.
4. 4 minutes: the twelve pairs of glues, on Everything and on umbrella, whatever they cost.
5. 2 minutes: the ladder, on Lush arps and full bloom. Empty work on top of every block, 12 points and 3 more every four seconds, until the sound is 6 ms behind of the 12 ms it
   has, or the load is 92%. The one part that looks for the limit on purpose; the empty work stops at once.

In this firmware three buttons, tapped alone, do something else (with "••", or two at once, they are what they always are):

- **T4 keeps the place that plays**, the tour's or a hand's. Its light flashes. Up to 16; after that the oldest goes. They are lost when the power goes, but their codes are in the log.
- **T3 is for a hiccup you hear.** The last five seconds go into the log: loads, sliders, what changed.
- **T1 plays the kept ones**, a tap each. The way there is the usual one, so it can take four bars and a few seconds. 60 s after the last touch the tour goes on.

A slider or any other button has the instrument at once, and 30 s after the last touch the tour goes on.

The log:

`QUAD 0111 A Heavy dub             place          41  24  69  33  plan 57.4  avg 52.2%  max 54.2%  way max 51.2%  late 0, behind 0.0 ms  lev -24 dB (home -3)  glue haze,echo`

- After the name: what it is, the four sliders, and the numbers as in the other tours. `way max` is the worst block on the way there, `lev` how loud it was, and how much over home.
- `QZ1|...` is a place's code, for every place, every 10 s of drift, and every place kept. `host/zone.c` plays one on a computer: the same players, key, sliders and waves. The notes
  go on being made up, so it is not the same recording.
- `QUAD hiccup` comes at once when a block took more than its 2 ms or the sound fell more than 4 ms behind: where, the glues, the eight blocks before, and what changed in the last bar.
  There is one a second at most, and then how many were not written.
- `QUAD ladder` is one step of the ladder, with how late side C's notes were.

The table comes after each part, and whenever a terminal opens the port. (The numbers here are made up, by `host/water.c`: an SP-1 has not run this yet.)

The code is `device/app/src/qd_water.h`. Nothing in it presses the real buttons, so never a power gesture or a save.

## The CPU

A point is 1% of the 64 MHz CPU on the cycle model. An SP-1 takes 1.10 times that on average and 1.16 times in its worst blocks (0.21's tour, 63 places).
**The limits are 66 on average and 86 for the worst 2 ms block**: about 73% and 100% on the device. Until 0.22 they were 57.5 and 67, set when it seemed to take
1.42 to 1.46 times. The model counts instructions, not waiting for the flash. With the busiest code in RAM there is less of that, so an SP-1 should now
take less than 1.10 times; only the tour can tell.

`harbor.c` adds up what is about to play from a measured table. Over 66 the texture sits out (not the music box), then the pad's third
note (eight of Off-world's twenty saws) and the knocks a percussive remix puts on the arps' notes, then the pad's own voice. It never looks at the live load, so the page and the SP-1 make the same choices.
The open-water test firmware has 75 in place of 66: there an SP-1 took what the model says ([Open water](OPEN_WATER.md#what-it-takes)).

`sh host/measure.sh` measures the instrument itself and fails when a place goes over. Each is one run of a few
seconds, on one seed (0.21's, in stereo. On the speaker, take 2.2 off):

Average / worst block:

| Place | x1 | 1/8, with its visitor | x4, with its visitor |
|---|---|---|---|
| Room tone | 49.7 / 56.1 | 56.7 / 60.0 | 51.5 / 59.3 |
| Hammer room | 42.5 / 47.1 | 47.2 / 51.2 | 43.3 / 47.9 |
| Off-world | 49.5 / 55.2 | 52.9 / 59.3 | 48.5 / 55.3 |
| Doom | 49.1 / 55.0 | 52.0 / 58.5 | 49.3 / 55.4 |
| Rotating kit | 42.5 / 49.0 | 46.2 / 49.6 | 44.9 / 52.1 |
| Cut-up kit | 39.4 / 45.9 | 44.7 / 53.8 | 39.5 / 49.3 |
| Dub | 47.6 / 59.4 | 43.1 / 54.5 | 50.6 / 61.0 |
| Heavy dub | 50.8 / 58.9 | 48.6 / 54.7 | 49.5 / 57.6 |
| Clashing loops | 41.3 / 49.6 | 52.0 / 56.0 | 42.3 / 47.5 |
| Lush arps | 57.4 / 61.1 | 55.7 / 60.4 | 53.0 / 58.4 |
| Doom strums, bouncing | 54.8 / 61.6 | 48.9 / 55.7 | 44.7 / 56.6 |
| the same at 1/4, 1/2, x2 | 53.8 / 57.5 | 55.1 / 61.9 | 52.0 / 61.2 |
| Bells and skins | 41.0 / 49.7 | 46.9 / 52.7 | 44.4 / 53.1 |
| Taking turns | 47.3 / 60.3 | 44.6 / 57.5 | 46.1 / 62.2 |
| City pop | 51.4 / 60.7 | 54.4 / 60.4, the drift | 55.1 / 64.7 |
| Everything | 53.6 / 62.8 | 51.2 / 61.1 | 49.5 / 61.9 |
| The middle | 47.7 / 57.0 | 47.7 / 56.6 | 46.8 / 61.3 |
| Eight places at sea | 46.3 to 53.0 / 53.9 to 65.5 | | |
| Fourteen homes, a slider or two pushed | 45.6 to 56.1 / 56.8 to 66.2 | | |
| Four ways into another harbor, over its four bars | 44.7 to 55.9 / 60.3 to 66.2 | | |
| FFWD's build | 53.1 to 53.4 / 60.2 to 65.1 | | |
| The punch-ins | 49.4 to 52.9 / 54.5 to 58.5 | | |

Down to noir:

| Place | Average / worst block |
|---|---|
| the dub | 49.5 / 65.6 |
| the drift, first and second half | 54.0 / 64.7, 55.4 / 63.0 |
| noir at 1/2 | 55.9 / 64.9 |
| noir at 1/4 | 53.1 / 61.8 |
| the drift at 1/8 | 54.4 / 60.4 |
| back up, from noir and from the drift | 50.1 / 60.5, 49.6 / 60.6 |
| from noir into another harbor | 52.4 / 63.5 |
| noir with a punch-in | 51.7 to 55.3 / 58.1 to 62.3 |

Off-world, Clashing loops, City pop, Everything and noir were measured for 0.10, Room tone for 0.12. The rest is 0.9.1's, and a little lower now: Glag clears its buffers faster.

To keep the worst block down, the parts take each sixteenth one after another, 2 ms apart, and the sums for the next
chord, the kit's map, the sea and the patch are spread over the blocks between. A part that changes is dealt its new lines over
five ms, while it is hushed. At most five light drums ring at once, and three plucked strings. At x2 and x4 only two notes of the loops ring at once.

### The work done in whole numbers

Three pieces of Glag spent much of their time turning 16-bit memory into floats and back. Here they
run in integers, with the Cortex-M4's two-at-once multiplies:

| Option | What | Before | After |
|---|---|---|---|
| `GL_KS_FIXED` | the harp's and koto's ringing strings | 16.0 (Slow strums) | 13.5, then 11.1 with six strings (`KS_N`) |
| `GL_RV_FIXED` | the Chamber reverb: the same network and filters | 39.5 at rest, | |
| `GL_OUT_FIXED` | the DC blocker, up to 48 kHz, the soft clip; the busiest loops unrolled | with both | 31.6 |

Against Glag's own, the finished mix differs by about -84 dB, and switching while it plays moves no
sample by more than 9 steps of 32,768. `qd_light(0)` puts Glag's own back: •• + T4, or the page's switch.
Glag's float path still runs the other reverbs, a frozen Chamber, the DJ filter, the glue and
distortion after the effects.

### Percussion hits

`GL_HOST_HITS` lets the instrument strike Glag's Kit, Perc and Gong itself, each hit with its own
note, tone, length and character (`gl_kit_hit`, `gl_perc_hit`, `gl_gong_hit`). The Kit then leaves out
the resonators, envelopes and chorus Glag puts after it, and plays in mono: a hit costs 2.5 to 5.9
points where it cost 5.5 to 8.5, and a silent Kit 0.3 where it cost 4.4. So these drums are drier than
the same ones in Glag.

### Textures

`GL_HOST_TEX` lets the instrument read the echo's tape (`gl_tape_now`) and the reverb's output
(`gl_ext_tail`). `GL_NO_REVERSE_RAM` leaves out the reverse reverb's memory.

All of it is off unless the options are defined, and the Living LFO's Glag compiles to the same
machine code as before.

### Glag's options

`GL_HOST_HITS` lets the instrument strike Glag's Kit, Perc and Gong itself, each hit with its own note, tone, length
and character. The Kit then leaves out the resonators, envelopes and chorus Glag puts after it, and plays in mono,
so these drums are drier than Glag's and a hit costs 2.5 to 5.9 points where it cost 5.5 to 8.5. It also lets the kit
move about Glag's map of four a little at a time (`gl_kit_map`).

`GL_HOST_PADS` gives the held voices an envelope and a filter move of the instrument's choosing (`gl_held`, `gl_held_tone`),
limits how many notes the Rhodes, the Seq and the EP may ring at once, gives each channel a level the breaks can move
(`gl_ch_gain`), and unrolls three busy loops. It lets the Guitar be played note by note, low ones under the palm, where Glag only
has it chop; its two saws are worked out in whole numbers, and a string struck again stops first.

`GL_HOST_TEX` lets the instrument read the echo's tape and the reverb's output, and repeat a slice of any length, shorter
each time (`gl_head_len`). `GL_NO_REVERSE_RAM` leaves out the reverse reverb's memory.

`GL_HOST_CROSS` lets a host start City to Noir from its own city pop, keep its clock, say which band is wanted, and take the channels back.

All of it is off unless the options are defined, and the Living LFO's Glag compiles to the same machine code as
before.

Firmware: 504 KB of flash (57%), 249,708 of 262,144 B of RAM (95%); the tour's, 508 KB and 250,860 B. With side C, the crossings and
the tour of open water: 698 KB (78%) and 257,132 B (98%).

## Files

| File | What it is |
|---|---|
| `quadrants.c`, `.h` | the core: the clock, chords, waves, notes on and off |
| `harbor.c` | the harbors, home and what the sliders do to it, the four bars into another, the CPU sum |
| `char.c` | each harbor's character, and the glues |
| `rocker.c` | the rocker's stops, and the 32 visitors |
| `panel.c` | every gesture and light. The page, the checks and the firmware all go through it |
| `drama.c` | dropouts, the arc, punch-ins, the build and the drop |
| `arps.c`, `percs.c`, `pads.c`, `texs.c`, `room.c` | the instruments, and the hammer |
| `drums.c`, `kits.c` | the light drums: how each is made, and which plays when |
| `airs.c` | the light pads |
| `offworld.c` | Off-world: its saws, bass and chorus, its music box, its tenor |
| `noir.c` | City pop's way down to noir: Glag's City to Noir on this clock |
| `sidec.c`, `sidec_*.h`, `cuts.h` | [side C](SIDE_C.md), in test firmware only |
| `sidec_rules.c`, `.h`, `sidec/`, `host/rules.*` | [its rules](RULES.md): the notes, made up as it plays |
| `open.c`, `sidec_open.h`, `sidec/ways.h`, `loud.h`, `lift.h` | [the way from one harbor to the next](OPEN_WATER.md), on side A and from side C, in test firmware only |
| `side.c`, `descents.c`, `.h`, `descent.h` | the page's own: [Last Ferry Home and Glass Tower](SECOND_GLAG.md), on a second Glag. Nothing in the firmware |
| `qd_core.h` | what the files give each other |
| `beyond.c`, `.h` | the page's own: x8, the ducking to try, one part alone. Nothing in the firmware |
| `qd_glag.c` | Glag, with this instrument's options. The page, the cycle count and the firmware all compile this file |
| `web/` | the page: `sh web/build.sh` |
| `web/notes.js` | what the page says about each harbor: what it does, what inspired it, where its parts came from |
| `web/quotes.py` | finds every quote in `notes.js` in its source, word for word. The requests are not in this repository, so it says how many it could not check unless it is given them |
| `host/check.c` | the checks: every harbor entered, all 32 ways between neighbours, home staying home at 64 slider positions, loudness, every gesture, pauses and drops, mixes at three stops, every visitor coming and going, City pop down to noir and back from every part of it, both ends of the rocker in every harbor, the same moves giving the same samples |
| `host/measure.sh` | the cycle count against the limits, about twenty minutes on 4 cores; `measure.sh OUT ends` for the rocker's ends alone, `parts` for the table's figures |
| `host/tour.c` | the test firmware's tour on a computer: `cc -std=gnu99 -O2 -I. -I../living_lfo/glag host/tour.c *.c -lm`, without `beyond.c` and `descents.c`; with side C, `-DQD_SIDEC` too |
| `host/water.c`, `zone.c` | the tour of open water on a computer, and a place played from its code: the same line, with `-DQD_SIDEC -DQD_OPEN` |
| `sidec/water/` | open water measured: random places (`sweep.c`), one place (`place.c`), the tour's forty (`pick.py`), and how loud the ways are (`loud.py`, `lift.py`) |
| `host/ways.c`, `ways.sh` | make `sidec/ways.h`: how much softer each new player on side C's crossings is |
| `host/sail.c` | a voyage as a WAV file, with what it did each second |
| `device/app/` | the firmware's reading of the controls, and [the tour](#the-tour). The board, power, USB and audio come from `../living_lfo/device`, used in place |

## Building the firmware

Set up the west workspace as `../living_lfo/device/README.md` says, then:

```
west build -p always -b stem_player <this repo>/firmware/quadrants/device/app -- -DBOARD_ROOT=<this repo>/firmware/living_lfo/device
python3 <this repo>/firmware/living_lfo/device/tools/ci/check_image.py build --name quadrants-sp1
```

For the tour, add `-DQD_TOUR=1` to the first line.
