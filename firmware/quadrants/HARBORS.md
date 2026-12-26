# Quadrants 0.5: the harbors

The build spec for one overnight run on top of Quadrants stage 4 (`df3d33e`). It turns four separate
faders into one instrument: sixteen harbors, a sea between them, saved places and recorded mixes.

The design is the user's. Points marked *(chosen)* were filled in here and are easy to change.
CPU figures are from the repo's own cycle model, run on 2026-12-23; section 9 says how.

**Second version, 2026-12-23.** New: section 3b (what sticks when you leave a harbor), section 6 (the rocker, different in every
harbor), and the stages, cuts and checks for them in section 11. The rest is as it was, but for the lines in section 3 that
3b takes over.

**0.7 replaces parts of this.** The harbor you are in now stays until all four sliders are at another, so section 3b's change at the
halfway mark, its change-over, section 3's swapping instruments and gliding tempo, and "Entering a harbor" are history, as are the kits of
0110, 0111, 1100, 1101, 1110 and 1111 in section 2. **0.8 gives every harbor an arp and a pad of its own**, so section 2's arps
of 1101, 1110 and 1111 and all its pads but Super, Bouncing's Drone, Lush arps' Strings and the Rhodes are history too. **0.11 gives Room tone chords of its own, and rain heard from indoors; 0.12 plays them as two voices at once.** **0.10 replaces City pop's night with Glag's own City to Noir** (README.md, Down to noir). **0.9 makes 0010 the Living LFO's off-world**, in its own key: read Lush synths below as what it was. **0.19 makes 1001 and 1011 one harbor** (README.md, Doom strums, bouncing). [README.md](README.md) says how it works now.

## 1. The idea

- **A harbor** is all four sliders at an end, up or down. There are 16. Each has its own key, scale,
  chords, tempo and set of instruments.
- **The sea** is everywhere else. Every slider pushes every part, so the sound mutates on the way from one
  harbor to the next, most of all in the middle.
- **Entering a harbor sets the key and scale. They stay until another harbor is fully entered**, however
  far the sliders wander in between.
- **A harbor's character sticks too, but only to the halfway mark.** There the nearest harbor's takes over (3b).
- **T1-T4** hold saved slider positions. **Mixes** are recorded moves between them.
- Not songs. Ambient synths, textures, breaks, pauses, swells.

F1 is notes, F2 breaks, F3 pads, F4 drama. Below, `a b c d` are their positions, 0 to 1, and a harbor's
code is F1 F2 F3 F4 (`1000` is F1 up alone).

## 2. The sixteen harbors

| Code | Harbor | Key and scale | Chords | BPM | Arp | Kit | Pad (notes) | Texture |
|---|---|---|---|---|---|---|---|---|
| 0000 | Room tone | D Dorian | vamp | 60 | - | - | Drone (2) | Tuned rain, low |
| 0001 | Hammer room | E Phrygian | phrygian | 52 | - | - | Drone (2) | - |
| 0010 | Lush synths | C Lydian | lydian | 60 | - | - | Super (3) | Tape haze |
| 0011 | Doom | E Aeolian | doom | 48 | - | - | Super (3), low and dark | Frozen chords |
| 0100 | Rotating kit | G Dorian | vamp | 92 | - | Rotating kit | - | - |
| 0101 | Cut-up kit | D Phrygian | phrygian | 96 | - | Ratchets and zaps | - | - |
| 0110 | Dub | A minor pentatonic | dub | 74 | - | Rotating kit, one-drop | Rhodes stabs (3) | Tape haze |
| 0111 | Heavy dub | D Aeolian | dark dub | 70 | - | Rotating kit, one-drop | Strings (3) | Tape haze |
| 1000 | Clashing loops | A Dorian | vamp | 96 | Clashing loops | - | - | - |
| 1001 | Bouncing, with stops | E harmonic minor | harmonic | 88 | Bouncing | - | Drone (2) | - |
| 1010 | Lush arps | D Ionian | ionian | 76 | Two players | - | Strings (3) | Frozen chords |
| 1011 | Doom strums | B Aeolian | doom | 54 | Slow strums | - | Strings (3) | - |
| 1100 | Two players and kit | E Aeolian | berlin | 96 | Two players | Rotating kit | - | - |
| 1101 | Parts taking turns | A Aeolian | aeolian | 104 | Clashing loops | Rotating kit | Pad (3) | - |
| 1110 | City pop | G Ionian | royal road | 108 | Clashing loops | Rotating kit | Rhodes (2) | - |
| 1111 | Everything | C Ionian | the fall | 100 | Two players | Rotating kit | Pad (2) | Grains |

Tissue and clank, Sparse gongs and Chaotic clicks stay in the build for the next version, reachable from the
page.

Harbors one slider apart share at least five notes (checked by script for all 32 pairs), so a key change
between neighbours never jars. (0.9's Off-world breaks this: it keeps the Living LFO's key, B Lydian, which
shares three notes with Lush arps, two with Doom and with Room tone, and none with Dub.)

### Chords

Pitch classes above the key, then the root. The first, the last and the one called harmonic below are already
in `PROG`, as is ionian.

| Name | Four chords |
|---|---|
| vamp | i11 `0 3 5 7 10`/0, IV9 `0 3 5 7 9`/5, i9 `0 2 3 7 10`/0, bVIImaj9 `0 2 5 9 10`/10 |
| phrygian | i11 `0 3 5 7 10`/0, bIImaj9 `0 1 3 5 8`/1, i11 `0 3 5 7 10`/0, bvii9 `0 1 5 8 10`/10 |
| lydian | Imaj7#11 `0 4 6 7 11`/0, II6/9 `2 4 6 9 11`/2, iii11 `2 4 7 9 11`/4, vi9 `0 4 7 9 11`/9 |
| doom | i9 `0 2 3 7 10`/0, bvi9 `3 6 8 10 11`/8, iv9 `0 3 5 7 8`/5, v11 `0 2 5 7 10`/7 |
| dub | i11 `0 3 5 7 10`/0 twice, IV9sus `0 3 5 7 10`/5 twice |
| dark dub | i9 `0 2 3 7 10`/0 twice, bVImaj9 `0 3 7 8 10`/8, v11 `0 2 5 7 10`/7 |
| harmonic | i(maj9) `0 2 3 7 11`/0, iv9 `0 3 5 7 8`/5, bVImaj7#11 `0 2 3 7 8`/8, V7susb9 `0 2 5 7 8`/7 |
| ionian | Imaj9 `0 2 4 7 11`/0, iii11 `2 4 7 9 11`/4, vi9 `0 4 7 9 11`/9, IVmaj9 `0 4 5 7 9`/5 |
| berlin | i9 `0 2 3 7 10`/0, bIIImaj9 `2 3 5 7 10`/3, bVII11 `0 3 5 8 10`/10, iv9 `0 3 5 7 8`/5 |
| royal road | IVmaj9 `0 4 5 7 9`/5, V9 `2 5 7 9 11`/7, iii11 `2 4 7 9 11`/4, vi9 `0 4 7 9 11`/9 |
| the fall | iii11 `2 4 7 9 11`/4, vi9 `0 4 7 9 11`/9, ii9 `0 2 4 5 9`/2, V9sus `0 2 5 7 9`/7 |
| aeolian | i9 `0 2 3 7 10`/0, bVImaj9 `0 3 7 8 10`/8, bIIImaj9 `2 3 5 7 10`/3, bVII11 `0 3 5 8 10`/10 |

Rules that carry over from the Living LFO:

- Everything pitched plays chord tones. The doom chords' bvi9 steps outside the scale on purpose.
- The lowest pitched part plays the root on each chord change.
- Pads move by the nearest notes and hold the notes two chords share.
- No bare major triads.

### Entering a harbor

1. A harbor is entered when all four *virtual* sliders (section 4) are within 3% of its ends.
2. Its key, scale and chords are taken on the next bar line, from its first chord. The loops go on: nothing
   restarts.
3. With `d` over 0.3, the beat before that bar line is silent and the tails ring into the new key.
4. All four lights above T1-T4 flash once.
5. Until then the last key holds. Entering the harbor already sounding changes nothing.

At power-on, the nearest harbor's key is used.

**Tempo is not held.** It glides with the position: the harbors' tempos weighted as in section 3, taken as
logarithms, smoothed over about a second. It needs a clock in fractions of a BPM; `vw.bpm` is a whole number now.

## 3. The sea

### Weights, drift and wildness

- A harbor's weight is the product over the sliders of `x` where it has that slider up and `1 - x` where it
  has it down.
- Each slider's wildness is `w = 4x(1 - x)`: 0 at both ends, 1 in the middle.
- Each slider has a slow wave (periods about 23, 31, 41 and 59 s). The other three bend its speed by up to
  60%, scaled by their wildness. It moves the slider's working position by up to `0.15 w`.

So a harbor holds still, and a place in the middle keeps changing by itself. Everything in this section uses the
working position. Entering a harbor uses the virtual sliders, without the drift.

### Coupling

Worked out 50 times a second, in `post()`. Values are Glag's 0 to 1 settings; "+" adds to the preset's own.
*(All amounts chosen: tune them by measuring levels and leave the shape alone.)*

| Setting | Follows |
|---|---|
| Arp lines and wildness | `a`, as now, but **silent below 0.04** (today one line plays with F1 down) |
| Arp note length | the character's (3b), + 0.30 c - 0.10 a |
| Arp tone | + 0.10 d - 0.20 c |
| Arp octave leaps | chance + 0.25 d |
| Kit lines and density | `b`, as now |
| Kit decay | + 0.35 c - 0.25 a |
| Kit tone, kit reverb send | - 0.30 c, + 0.30 c |
| Kit map (x, y) | (a, c), each drifting by 0.15 |
| Kit rotation | none with `b` under 0.55; then one bar in four; over 0.85, two in four |
| Pad level | in from c 0.04 to 0.30 |
| Pad attack, release | the character's (3b), times (1 - 0.95 b) and (1 - 0.5 b): shorter over breaks |
| Pad tone | 0.55 + 0.15 a - 0.25 d |
| Texture level | silent until c 0.60, all in at 0.90. In Room tone the rain plays at 0.35 |
| Reverb, echo amounts | 0.30 + 0.20 c + 0.20 d, 0.35 + 0.15 b + 0.25 d. The echo's length is the character's |
| Pump | 0.6 b d |
| Hammer | (1 - a)(1 - b)(0.35 + 0.65 d) |
| Dropouts D | b (0.5 + 0.5 d): how many. Which ones is the character's |
| The arc | `d`, below |

### Swapping instruments

- Each part takes the instrument of the nearest harbor. A slider counts as up past 0.54 and as down below 0.46.
- One part swaps at a time, on a bar line, at least a bar apart: whatever gets lighter first.
- A Glag channel fades its old voice out over 30 ms and starts the new one. Send the new notes 45 ms after.

### Staying under the CPU limit

**The middle is the heaviest place, not the harbors.** Four parts at half with the pump measured 60.3
points, over the line. So the instrument adds up what it is about to play, from the measured table in section 9,
and keeps the sum at **57.5** or less. When it would go over, in this order:

1. The texture sits out.
2. The pad plays two notes.
3. The pad uses the Pad voice.

They come back in reverse, after two bars with 2 points to spare. This is decided from the table, **never from the live
load**, so the page and the SP-1 make the same choices. Glag's own governor should never have to act.

## 3b. What sticks

The user's idea: like the key, more of a harbor should stay with the sound after leaving it, and change over at the halfway mark.
The settings and values in the tables are *(chosen)*.

| Changes | What |
|---|---|
| When a harbor is **entered** | key, scale, chords |
| At **halfway** to another harbor | its **character**: the table below |
| **All the time**, with the sliders | levels, density, tone, send amounts, tempo, drift (section 3) |

So between halfway and arrival the new harbor's behaviour plays in the old harbor's key. Stop there and it is a place of its own:
Dub's stabs and echo in Doom's key.

### The change-over

1. Halfway is the nearest harbor changing, as for the instruments: past 0.54, below 0.46.
2. On the next bar line comes **one bar of the new harbor's glue**. Under it the rhythm changes: steps, gate, swing, dropouts, the echo's
   length. Parts the glue silences swap their instruments there too.
3. The bar after, everything lands together on the one. Every line restarts there. (Entering a harbor still restarts nothing.)
4. Envelopes and filters move to the new values over two bars, from the glue on. Notes already sounding keep theirs.
5. For a T glide or a mix the middle is known beforehand: put the glue on the bar line nearest to it. If the key is due during the glue, it lands on
   the bar after, with everything else.
6. At most one change-over every eight bars, so that drifting in the middle does not become all glue.

A part whose slider is up while the nearest harbor has none takes its rows from the harbor with that slider up as well, as the instruments do.

### The character table

| Code | Arp steps | Kit steps: kick, hat, ghosts | Swing | Envelope | Filter | Pad gate | Echo length | Thrown into it | Own dropouts | Glue |
|---|---|---|---|---|---|---|---|---|---|---|
| 0000 | - | - | 50 | Swell | Opens | none | bar | nothing | none | Wash |
| 0001 | - | - | 50 | Swell | Closes | none | dotted half | a group's last knock | `* * * * - - - -` | Stop |
| 0010 | - | - | 50 | Swell | Wave | none | half | nothing | `* * * * * * * -` | Filter |
| 0011 | - | - | 50 | Backwards | Closes | none | half | the chord's lowest note | `* * * * * * - -` | Slowing |
| 0100 | - | 16, 12, 7 E | 54 | Hold | Still | none | dotted eighth | the last ghost | `* * * - * * - *` | Kit alone |
| 0101 | - | 16, 11, 7 | 50 | Stab | Snap | 3 3 2 | eighth | the zaps | `* - - * - - * -` | Stutter |
| 0110 | - | 16, 16, 6 | 56 | Stab | Snap | none | dotted quarter | one stab in four | `dp dp - - dp - - -` | Throw |
| 0111 | - | 16, 12, 5 | 52 | Hold | Closes | 3 3 2 | half | a snare every four bars | `p p - - d d dp -` | Root alone |
| 1000 | 16, 7, 5 | - | 50 | Hold | Snap | none | dotted eighth | nothing | `* * * * * * * -` | Wash |
| 1001 | every 16, 14, 20 | - | 50 | Hold | Opens | none | quarter | a ball's last bounce | `* - - * - - * -` | Stop |
| 1010 | 12 and 12 | - | 50 | Breath | Wave | none | dotted quarter | the top line | `ap ap a a ap ap p p` | Filter |
| 1011 | 8, 5, 5 | - | 50 | Backwards | Closes | none | dotted half | the strum's last note | `a a a a p p p p` | Slowing |
| 1100 | 10 and 10 | 16, 10, 5 E | 50 | Stab | Snap | eighths | dotted eighth | the third line | `ad a ad d ad a ad d` | Kit alone |
| 1101 | 16, 8, 4 | 16, 16, 8 | 50 | Stab | Snap | none | quarter | the end of a turn | `a d p a d p a d` | Hits |
| 1110 | 16, 16, 8 | 16, 16, 16 | 58 | Stab | Snap | off-beats | eighth | a phrase's last note | `* * * * * * - *` | Vamp |
| 1111 | 14 and 14 | 16, 7, 5 E | 50 | Breath | Wave | 5 in 16 | dotted quarter | one hit in eight | any of these | Fill |

- **Steps.** When a line's length changes, keep its first notes, so the tune is still known. **E is Euclidean:** the hits are worked out again as
  `round(density x steps)`, at least one, spread evenly: step `s` plays when `(s x hits) % steps < hits`. Without E the rolled steps stay, as now.
- **Swing** is where the off sixteenth falls in its pair, in percent. 50 is straight.
- **Pad gate** moves the pad's `gain[]` between 1 and 0.15, 10 ms down, 40 ms up.
- **Own dropouts** are drawn two times in three, the ones for D in section 7 the third time. Notation as there.

| Envelope | Attack | Decay | Sustain | Release |
|---|---|---|---|---|
| Swell | 2.5 s | - | 1 | 4 s |
| Hold | 0.3 s | 1 s | 0.8 | 1.5 s |
| Stab | 10 ms | 0.25 s | 0.35 | 0.25 s |
| Breath | 1 s, then falls to 0.4 and rises again every half bar | | | 2 s |
| Backwards | starts the next chord two beats early, rises into it | - | 0.7 | 0.2 s |

| Filter | What it does on each note |
|---|---|
| Still | nothing |
| Snap | open, shut in 0.15 s |
| Closes | open, shut over 3 s |
| Opens | shut, open over 4 s |
| Wave | opens and shuts once every two bars, notes or not |

**What Glag allows.** Pads: all of it, once `GL_HOST_PADS` (section 8) carries attack, decay, sustain, release, and the filter's start, end and time.
`menv` already moves the filter in Super and Strings and the brightness in the others, so this is a few sums per
control tick. **Arps: only length and tone.** The attack is fixed at a few ms, and `CP_LENGTH` sets the fall of the sound and
of its filter together. Swell and Backwards mean `CP_LENGTH` + 0.25 there, Stab - 0.20. The kit has only its decay.

### Glues, one bar each

Muting and one gesture, so none costs more than what it replaces.

| Glue | The bar |
|---|---|
| Wash | no new notes; the last one goes to the reverb, turned up |
| Stop | everything on the one, then nothing |
| Hits | everything together on sixteenths 0, 3 and 10 |
| Kit alone, Root alone | the kit; or the chord's root, low and long |
| Filter | every channel's tone sinks for three beats and opens on the fourth |
| Slowing | the tempo leans back 15% across the bar and is right again on the one |
| Stutter | the last beat over and over: `gl_perform(GF_HEAD, 1)` |
| Throw | one stab and one snare into the echo, turned up, over nothing |
| Vamp | the pad alone, short, on the last sixteenth of each beat |
| Fill | the kit alone, filling up to a roll |

A glue whose part is not sounding becomes a Wash. The arc (section 7) uses the harbor's glue as its seventh bar, in place of the kit rolls.

## 4. Sliders and T1-T4

There are two sets of sliders: the real ones, and the **virtual** ones the sound follows. Normally they
are the same.

| Press | What happens |
|---|---|
| T tapped (let go within 0.4 s) | the virtual sliders glide to its saved place over **two bars** |
| the same T tapped again | they glide back to the real sliders over two bars |
| the same T during its glide | it turns round |
| another T | off to that place, from wherever it is |
| T held 1.5 s | the current virtual position is saved there. Its light fills, then flashes |
| a real slider moved over 4% | that slider is the hand's: it catches up over a beat. The others stay |

- The glide is a smoothstep, measured in beats, so it follows the tempo.
- A place holds the four sliders and nothing else. Key and tempo follow the rules above. *(chosen)*
- At power-on: T1 Lush synths, T2 Dub, T3 Doom, T4 City pop, so the buttons do something at once. *(chosen)*
- Places last until power-off. Keeping them needs the eMMC: not tonight.
- `ll_scene_go`, `scene_start` and `scene_tick` in `living_lfo.c` do most of this already. Port them.

## 5. Mixes

A mix is a loop of moves between saved places.

| Press | What happens |
|---|---|
| PLAY held, T pressed, T pressed... | each press starts a glide there, heard at once, and is recorded |
| PLAY let go | with two or more moves, the mix loops |
| PLAY tapped (under 0.35 s, no T) | start / stop. A stop leaves the echo and reverb ringing |
| PLAY held 0.6 s or more with no T, let go | the last mix off or on |
| a T tapped during a mix | leaves the mix for that place |

- **Glides in the loop fill the gap between presses**: each one arrives just as the next begins. While
  recording, when the gap is not known yet, a glide takes two bars or until the next press.
- Presses snap to the nearest beat. The loop runs from the first press to the bar line nearest PLAY's
  release, and its last glide is timed to reach the first place there.
- **Moving a real slider during a mix takes over that slider only.** It stays where the hand puts it while the
  other three follow the mix. Turning the mix off and on gives it back.
- Up to 32 moves, 64 bars. Before anything is recorded there is a built-in mix, T1 T2 T4 T3, eight bars
  each. *(chosen)*
- If the instrument is stopped, pressing PLAY starts it on the press, so a mix can be recorded from silence.

**Reading the buttons.** `sp1_controls.c` reports a chord as nothing pressed, so `sp1_button_held(PLAY)` goes false as soon as
a T joins it. Use `sp1_chord_mask()` for T1-T4 and PLAY instead: `qd_dev.c` can call it with no change to
the shell. Accept PLAY alone, or PLAY with exactly one T, and ignore the rest: two T's with PLAY are as little as 26 counts
apart. PLAY with T1 or T4 has been measured on an SP-1. **PLAY with T2 or T3 is only modelled**, so
the morning test checks it.

The real sliders cannot be read while T1-T4 or PLAY is down. Hold their last value.

## 6. The rocker is time

The user wants the Living LFO's rocker: it slows things down to a drone, where unusual things come in, and each harbor has its own way.
The harbors' ways below are *(chosen)*, many of them after the Living LFO's own.

| Press | What happens |
|---|---|
| RWD tapped (under 0.35 s) | one stop slower: x1, 1/2, 1/4, **1/8, the drone** |
| FFWD tapped | one stop faster: x1, x2, **x4, the rush** |
| RWD held | **drag**: the record slows, pitch and all. Let go and it springs back |
| FFWD held | **build**: parts take turns faster, the arp climbs an octave a bar, the tempo leans up to 12%. **Let go: one beat of silence, then everything lands on the root** |
| •• + RWD / FFWD | the key a fifth down or up, on the next bar line. The next harbor entered sets it again |

This replaces the 4 BPM taps.

- **Time divides the parts' steps, not the beat.** Bars, chords, keys, glides, mixes and the arc stay on the beat as it was. Every stop is a power of two, so nothing
  drifts, and a mix loops the same at any stop. The echo keeps its length.
- A tap takes hold on the next beat. Densities and envelopes follow over a bar.
- **Time stays where it is put**, from harbor to harbor, until it is tapped back. Travel at 1/8 and every harbor shows its slow side; the way
  changes at halfway with the rest of the character.
- For a second after a tap the side lights show the stop: one light for the drone, all four for the rush.
- Drag is `gl_slow(1)`. It slows only Glag, so Quadrants' clock must be multiplied by `gl_speed` too.

### In every harbor

| Stop | What happens |
|---|---|
| 1/2 | half time. Pad attacks half as long again |
| 1/4 | the arp thins to half its notes, long ones; the kit keeps the downbeat; the reverb + 0.15; chords last twice as long. Harbors with no pad get a Drone, two notes |
| 1/8 | the arp and kit stop. The pad or Drone holds, opens and thickens; chords last four times as long |
| x2 | shorter notes; the arp repeats its loop exactly |
| x4 | shorter still; the loop shrinks to its last steps |

### The visitors

At each end something comes in that is heard nowhere else in that harbor. It takes a channel the rocker has emptied. It first comes one or two bars after
reaching 1/4 or x4, stays a bar or two, and comes back after two to six bars, drawn from the seed: never on a schedule. At 1/8 it comes twice as often
as at 1/4. At x2 it is only hinted at, one time in four.

| Code | Harbor | RWD, toward the drone | FFWD, toward the rush |
|---|---|---|---|
| 0000 | Room tone | the room hums a slow tune of chord tones, a note a bar | a distant hammer, three against four |
| 0001 | Hammer room | every blow leaves a gong ringing on the root | the blows bounce closer together until they blur, then one alone |
| 0010 | Lush synths | a music box answers high up, three to five notes, never ending on the root | the chord is chopped, 5 in 16, the pattern turning every bar |
| 0011 | Doom | a bass walks down in half steps under the held chord, through an echo tuned to the root | the chord trembles, faster and faster, then holds |
| 0100 | Rotating kit | the kit comes apart: single drums ring as gongs, a chord tone each | it rotates every bar, its lines on 5, 7, 11 and 13 steps |
| 0101 | Cut-up kit | the last beat comes back, backwards | the last eighth repeats two to six times, shorter each time |
| 0110 | Dub | one hit a bar, and the echo holds itself until the echo is the drone | steppers: a kick on every beat, twice the stabs |
| 0111 | Heavy dub | the strings sink an octave; now and then one snare, far back in the echo | hats roll in twos, threes and fours over a half-time kick |
| 1000 | Clashing loops | three loops of 16, 13 and 11 long notes overlap, like tape loops | the loops shrink, 7, 5, 3, to a shimmer |
| 1001 | Bouncing | each bounce rings until the next, and the stops grow to a whole bar | all the balls run backwards, out of the buzz |
| 1010 | Lush arps | the two players come back at full speed, quiet and far off, over the slow strings | a third player joins, a chord tone above |
| 1011 | Doom strums | one strum spread over a whole bar, until it is a tune | the strum becomes a tremolo |
| 1100 | Two players and kit | the parts weave in and out, on 3 in 8, 5 in 13 and 4 in 11, each at its own pace | the kit takes the players' rhythm, note for note |
| 1101 | Parts taking turns | a turn lasts two bars: each part has its solo | turns shrink to a sixteenth: the band is one arpeggio |
| 1110 | City pop | **night**: home moves to E minor, the same seven notes, with `aeolian`'s chords and softer drums | **day**: home moves to C Lydian, the same seven notes, with `lydian`'s chords, the arp an octave up |
| 1111 | Everything | the parts leave one at a time until the pad is alone, and return in another order | every part locks to the same five steps |

- City pop's two sides keep its seven notes, so the scale still sticks. If the key it was in was not G, move them with it. Back at x1, or past halfway, home is home
  again.
- Glag already has what these need: `gl_gong_hit`, `GV_MBOX`, `GV_GLOW`, `GL_ECHO_STRING` (the echo tuned to the chord's root),
  `GF_HOLD_ECHO`, `GF_HEAD` 1 and 3. `ll_synth.c` has the music box, the walk, the weave and the hammer to read from.
- A held echo must let go when the rocker, the harbor or PLAY moves on. Echo length changes go under the glue or on a rest.

## 7. Breaks and drama

### Dropouts

"Rhythmic breaks" means parts dropping out as a rhythm, or taking turns like an arpeggio. It is not chopped
breakbeats. A pattern is one bar of eighth notes saying which parts sound: `a` arp, `d` kit, `p` pad with its texture,
`*` all, `-` none.

| D | Patterns, one drawn every two bars |
|---|---|
| under 0.20 | none |
| 0.20 to 0.45 | `* * * * * * * -`, `* * * * ap ap * *`, `dp dp * * * * dp dp` |
| 0.45 to 0.75 | `ap ap ap ap d d d d`, `a a d d p p d d` |
| over 0.75 | `a d p a d p a d`, `* - - * - - * -`, `* - - - - - - -` |

- Below 0.6 the pattern plays in the second of the two bars. Above, in both. Never the same one twice running.
- Parts with their slider down are skipped in the turns: with only two up, those two swap.
- Arps and kit: leave out the note starts. Pad and texture: a 20 ms fade out, 60 ms in.
- A part starts a note as its turn begins, so the turn is heard.
- This is muting, so it only ever lowers the load.

### The arc

`d` shapes eight-bar arcs: six bars growing (level, tone and density by up to `0.3 d`), a bar of the harbor's glue, then a
**pause**, then the return on the root.

- The pause is nothing with `d` under 0.3, then a beat, two beats from 0.6, a whole bar from 0.9.
- The return gets a kick where `b` is up, a hammer blow where it is down.
- A key change that is due waits for the return if that is under two bars away.

### Punch-ins

•• held with a T, for as long as the T is held.

| | Effect | Call | Cost |
|---|---|---|---|
| T1 | repeat the last echo | `gl_perform(GF_HEAD, 1)` | 0.3 |
| T2 | tape stop | `gl_perform(GF_HEAD, 2)` | 0.7 |
| T3 | reverse | `gl_perform(GF_HEAD, 3)` | 0.6 |
| T4 | freeze the reverb | `gl_perform(GF_HOLD_VERB, 1)` | 4.1 |

- They work on the echo tape and the reverb only, so turn the dry channels down to 0.15 in 20 ms while one is on.
- During freeze the pad lets go: that pays for it.
- **Do not use Glag's DJ filter.** It costs 5.8 to 6.3 points. Sweep each channel's own tone instead.

## 8. New sounds

**Rotating kit** (`percs.c`, a fifth preset). Kick, snare, hat and ghosts on `gl_kit_hit` lanes 0, 1, 2 and 7.

- Rotation: for a turned bar, kick plays snare, snare plays hat, hat plays kick, or the other way. Swap the lane numbers
  before the hit. No change to Glag.
- Morphing: Glag's `kit_map(x, y)` blends four kits (Glag, Drill Shimmer, Lich Canvas, Brush Ring). It is static, so
  add a small wrapper under `GL_HOST_HITS`. Call it once a beat, on the last sixteenth: on the beat it adds about 3 points
  to the worst block.
- Two grooves: straight for the F1 side, one-drop (kick and snare together on beat 3) for the dubs. Kick on the chord's
  root.
- It will be drier than Glag's own Kit, whose resonators and chorus are left out here. The room comes from the sends.

**Pads** (`pads.c`, Glag channel 3).

- Glag gives a sent note a fixed 12 ms attack, so a pad would jab. Add an option, `GL_HOST_PADS`: an attack, decay, sustain and release, and the filter's start, end and time, for each
  channel in `arp_held_control`. Off by default, like the others, so the Living LFO still compiles to the same machine code.
- Super and Strings have three notes, Pad four, Drone two. On a chord change, keep the shared notes, let the others go, and start the new ones when
  a slot is free. Never steal a sounding slot.
- Super and Strings play in their light versions (`gl_lite`'s default).
- Strings cost 5.3 points even when silent. With F3 down, park the channel on Marimba.
- Dub's Rhodes stabs: short, on the off-beat, one in four thrown into the echo.

**The hammer** (`room.c`). Port it from `living_lfo/web/ll_synth.c`: the trigger near line 3395, `hammer_hit`, the timing in `control()`, the
sound near line 5764. Knocks in groups of 3, 4 or 6, three in the time of four beats, now and then the third late. Almost all of it goes to the reverb.
Draw it from the same `gl_ext_pre` call the textures use. Check its sample rate: that call runs at 24 kHz.

## 9. What it costs

Points are 1% of the 64 MHz CPU on the model. The SP-1 reads 1.42 to 1.46 times that. **Limits: 57.5 average, 67 for the
worst 2 ms block**, about 83% and 97% on the device.

| Harbor | Average | Worst | | Harbor | Average | Worst |
|---|---|---|---|---|---|---|
| 0000 Room tone | 41.7 | 46.6 | | 1000 Clashing loops | 40.1 | 48.0 |
| 0001 Hammer room | 38.2 | 43.3 | | 1001 Bouncing | 47.0 | 50.7 |
| 0010 Lush synths | 52.9 | 57.9 | | 1010 Lush arps | 52.8 | 60.3 |
| 0011 Doom | 51.9 | 58.1 | | 1011 Doom strums | 54.4 | 60.9 |
| 0100 Rotating kit | 39.6 | 47.1 | | 1100 Two players and kit | 45.1 | 55.7 |
| 0101 Cut-up kit | 39.8 | 46.5 | | 1101 Taking turns | 56.3 | **68.1** |
| 0110 Dub | 50.9 | 59.2 | | 1110 City pop | 53.3 | 65.4 |
| 0111 Heavy dub | 54.8 | 63.1 | | 1111 Everything | 57.4 | 67.0 |

| The middle, all four at half, pump on | Average | Worst |
|---|---|---|
| Loops, kit, Pad, Tape haze | **60.3** | 68.5 |
| the same without the texture | 56.6 | 64.9 |
| Loops, kit, Strings, Tape haze | **63.8** | 72.1 |

These are upper estimates for the parts named. They leave out the hammer (0.8 in the Living LFO), the coupling, the dropouts (which lower it)
and GL_HOST_PADS. The kit was a throwaway groove. 1101 was measured with every part playing at once.

**Pads, three held notes, on top of 32.0 for the space and output:**

| Drone | Pad | Rhodes | Swell | Prophet | Glow | Choir | Strings | Super |
|---|---|---|---|---|---|---|---|---|
| 5.4 | 7.5 | 8.1 | 8.4 | 8.6, spiky | 9.0 | 10.7 | 10.9 | 15.6 |

**The rocker's ends**, measured the same way, with the notes simply sped up or slowed:

| | x1 | x2 | x4 | 1/4, with a pad |
|---|---|---|---|---|
| Clashing loops alone | 40.1 / 48.0 | 43.1 / 49.0 | 43.4 / 49.5 | 41.7 / 51.0 (Drone) |
| Two players and kit | 45.1 / 55.7 | 46.3 / 55.4 | 48.0 / 57.8 | 45.8 / 57.7 (Drone) |
| Two players and Strings | - | 49.5 / 57.4 | - | - |
| Loops, kit, Pad, pump, all at once | 56.0 / 68.1 | **60.0 / 68.5** | - | 48.6 / 60.5 |

Fast is cheap because Glag limits the notes a channel sounds. Slow frees about 3 to 7 points, which is what pays for a visitor. The echo tuned to the root costs the
same as any other length (48.5 against 48.4), and a held echo slightly less (47.8). Not measured: the visitors themselves, gates, glues, the new envelopes. In the running sum, add 4 points
from x2 up.

**Do not plan from Glag's `GL_VCOST` table.** It counts how Glag plays each voice, not held chords: it puts Glow at 1 point where
three held notes cost 9. Guessing costs is what sank the Living LFO.

For the running sum: Clashing loops 8.1, Two players 6.4, Bouncing 9.9, Slow strums 11.6, Rotating kit 7.6, Ratchets
6.8, each texture 5, pump 0.7, hammer 0.8. Replace each with the real figure once built.

*How:* `host/harness.c` and `dev_cpu.py` on `df3d33e`, 2 to 3 s a run, seed 3, sliders full up where a harbor
has them up, with held chords, the groove and the effects added in a scratch copy.

## 10. Lights

| Light | Shows |
|---|---|
| T1-T4 | dim: a place is saved. Bright: you are there. Pulsing: on the way, faster as it nears |
| Side, from the •• end | the four virtual sliders, brighter as they are higher, with a dip on each beat |
| Recording a mix | all the side lights pulse with the beat |
| Entering a harbor | T1-T4 flash once |
| T1+T2 held | the average load, as T4 showed it |
| T3+T4 held | the worst block, as T3 showed it |

T pairs without PLAY are all measured, so those two are safe. A second T cancels the tap and the save of the first.
•• + T1-T4 no longer change presets on the device; the page keeps that for testing. •• + PLAY still rolls new lines, and
leaves the key, the places and the mix alone.

## 11. Building it

### Order

Finish, measure, commit and push each stage before the next. **Carry on without waiting for an answer.** Bump the version once, to 0.5.0.

| | Stage | Done when |
|---|---|---|
| 1 | **The sea**: virtual sliders, weights, drift, coupling, keys on entry, tempo glide, swaps, with stage 4's sounds | the checks below pass; the key never changes outside a harbor |
| 2 | **The hands**: places, mixes, the rocker with its table "in every harbor", lights, on page and device | a script plays every row of sections 4 to 6 and each does what it says |
| 3 | **The sounds**: rotating kit, pads, hammer | all 16 harbors and the middle within the limits |
| 4 | **Breaks and drama**: dropouts, the arc, punch-ins, build and drop | the pauses fall on the beat; still within the limits |
| 5 | **Character**: the table in 3b, the change-over, the glues | check 9 |
| 6 | **The rocker's ends**: the RWD column for all 16 harbors, then the FFWD column | checks 10 to 12; still within the limits |
| 7 | **The polish**: levels, one page, one firmware image, README | the morning report |

If something will not work, leave it out, say so and go on. **Cut in this order:** the FFWD column of the visitors, swing, the build on FFWD, freeze,
Breath and Backwards. Never cut: keys on entry, T1-T4, mixes, the halfway change-over, the RWD column, the CPU limit.

### Where it goes

- `harbor.c`: the tables, weights, coupling, keys, swaps and the running sum.
- `panel.c`: every gesture in sections 4 to 6, taking only time, sliders and a button mask. The page, the
  host check and the firmware all use it, so `qd_dev.c` shrinks to reading and lights.
- `pads.c`, `room.c`, and the new preset in `percs.c`.

### Traps already found

- `qd_preset(0, ...)` calls `roll()`, which sets the step and the chord back to 0. Swaps must not go through it.
- `qd_preset` masks with `QD_PRESETS - 1`, and `PERC` has `QD_PRESETS` entries. A fifth preset needs both changed.
- The chord is worked out from `vw.step`. Starting a new key on its first chord needs its own chord clock.
- `roll()` draws the key and chords from the arps' dice. Keep the draws and ignore them, or every arp changes.
- Frozen chords, Grains and Tape haze are made from the other parts. In 0010 and 0011 the pad must reach the echo and reverb, or they are silent.
- Room tone's rain needs its level from the harbor, not from F3, which is down there.

### Checks (`host/check.c`, about a minute in all)

1. Enter all 16 harbors in turn: the key, chords and tempo match section 2, on a bar line.
2. Wander for ten minutes without entering one: the key never changes.
3. Glide between all 32 neighbouring pairs, and from 0000 to 1111: no single-sample click, no missing or stuck note, one swap a bar at most.
4. Loudness: no harbor more than 6 dB from the middle one, except the four with F1 and F2 down, which may be 10 dB quieter.
5. Nothing stays silent for longer than a bar.
6. A recorded mix loops for ten minutes without drifting off the beat.
7. Same seed and same moves: the same samples.
8. `measure.sh` gains the 16 harbors, the centre and eight random places, and fails over either limit.
9. Glide between all 32 neighbouring pairs: the character changes once, at the middle, with one bar of glue. The key does not change until the harbor is entered.
10. A mix at 1/8 and at x4 for ten minutes: it loops on the same beats as at x1.
11. All 16 harbors at 1/8 and x4: inside both limits with the visitor playing, no click, no stuck note.
12. At 1/4 every harbor's visitor is heard within four bars, and is gone two bars after the rocker is back at x1.

### Never

- Run any eMMC format script, or write to the bootloader. `check_image.py` must pass.
- Change the Living LFO, or Glag's sound with the new options off.
- Estimate a cost that can be measured.
- Claim to have heard it. Levels are set by measuring until the user listens.

### The morning report

Short: what works, what was cut, one page, one image, and this test for the user:

1. All sliders down, then F3 up. It should drift from Room tone to Off-world.
2. Tap T2, wait two bars, tap T2 again.
3. **Hold PLAY and press T1, T2, T3, T4 in turn.** Does each light go bright? T2 and T3 are the ones in doubt. If either fails, recording will need a
   different press: PLAY held 2 s to start, T's tapped alone, PLAY to finish.
4. Let go of PLAY: the mix should loop. Move F4 and check that only F4 changes.
5. Hold FFWD, then let go: silence, then the drop.
6. In Off-world tap RWD three times and wait half a minute: a drone with the music box still at its own pace, then the tenor. Tap T2 without touching the rocker: Dub's own drone.
7. All sliders to the middle for half a minute, then hold T1+T2 and T3+T4 and read the numbers. About 83 and 97 are expected at most.

Stage 4's own readings are still owed. If they come in higher than 81 and 96, lower both limits by the same share.
