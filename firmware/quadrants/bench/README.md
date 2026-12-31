# The sound bench

Small sounds for the SP-1 and everything needed to shape them, in C: no malloc, no libm, float, 24 kHz, blocks of 48 frames
(2 ms). Nine places in a harbor (RHY, NOTE, VOX, ANS, HIT, AIR, FX, ECHO, ROOM), each filled by any one of its parts. `device/` is a
test firmware that plays ten settings starred on the page.

- `lab.h`: how to drive it. Every setting has a number and goes through `lab_set` and `lab_get`.
- `lab.c`: the first 27 parts, and the bench that joins one of each kind. It includes the rest:
  `beats.h` rhythms, `tunes.h` note makers, `chords.h` progressions, `voices2.h` voices, `voices3.h` seven
  that never bend, `env.h` envelopes, `drums.h` the 39 light
  drums of Quadrants, `fx2.h` effects, `strip.h` a strip per part (level, low cut, brightness, character, sends), `space.h` echoes
  and rooms.
- `living.h`: four slow oscillators, and for each sound and for the whole mix a filter, a distortion and four cords. See below.
- `drive.h`: drum lanes that drive the rest, heard or silent: they move other parts, and play lines and arps. See below.
- `rigs.h`, `dress.h`: 104 starting points. 0 to 26 and 33 to 68 star one part each; 27 to 32 and 69 to 74 are mixes; 75 is a small one to
  build on; 76 to 88 are mixes for the living part; 89 to 95 star the steady voices, and 96 to 103 are mixes of them that stay in key.
- `tight.h`: fifteen very small parts, off unless built with `-DLAB_TIGHT`. See Tight ones below.
- `arp.h`: key, scale, octave and tuning for everything with a pitch, and one arpeggiator (with `-DLAB_TIGHT`).
- `gain.h`: loudness, worked out in advance by `host/gain.py`.
- `web_glue.c`: what a page needs to run the same files as WebAssembly.
- `host/`: `mk.c` renders to a file, `roll.c` prints the notes, `stress.py` runs extremes and random harbors under the sanitizers,
  `audible.py` checks that every control does something, `cost.sh` and `cost.py` count cycles;
  `stress_living.py`, `audible_living.py` and `cost_living.sh` do the same for the living part,
  and `stress_drive.py`, `audible_drive.py` and `cost_drive.sh` for the drums that drive.
  `regions.py` finds the memory a take needs.
  `steady.py` follows every peak from frame to frame to see which sounds bend, and `cost_steady.sh` weighs the voices that don't.

## Codes

The page's codes look like `LAB2|name|parts|#rig:id=value,id=value`. To play one: `lab_load(rig)`, then `lab_set(id, value)` and
`lab_apply()` for each pair, in the order given. Whatever isn't named stays as the rig has it.
A code can end in `|without=effect+sectionC+sectionD` (what was switched off with `lab_bypass`, as 1, 2 and 4) and in `|starred`.

A code holds the numbers, not what the parts that improvise (Rungler rhythm, Sandpile, Shift register tune, Three loops and others)
were up to: the same code plays its own way each time. The page therefore keeps a take beside each saved setting: a copy of the
engine's memory without its sound buffers, 37 KB, squeezed to about 6. Load the code first, then put the take back, and it goes on
exactly where it was. `host/regions.py` lists that memory from the linker's map. A take only fits the engine it came from, so
`host/regions.json` keeps the names, places and sizes for each engine whose takes may still be around.

| Numbers | What | Values |
|---|---|---|
| 0 to 8 | the part in each place, in the order above but with ANS as 6 | see the table below, 0 for none |
| 9 to 17 | its version | -3 to 3 |
| 18 to 53 | its four faders (18 + place x 4 + fader) | 0 to 1 |
| 54 to 89 | strips (54 + strip x 9 + k; strips are voice, answer, hits, air) | level, low cut, brightness, character amount and color, to the echo, to the room, then swell and length for hits, tide depth and speed for air |
| 90 to 93 | character of each strip | 0 clean, 1 warm, 2 folded, 3 crushed, 4 bit flip, 5 ring, 6 wobble, 7 comb, 8 rungled |
| 94 to 103 | envelopes of voice and answer (94 + who x 5 + k) | attack s, fall s (to -60 dB), level, fade s, length s |
| 104 to 107 | kit lanes: low, middle, small, accent | 0 to 39, see `drums.h` |
| 108 to 111 | pauses, ghost notes, tune comes late, kit turns | 0 to 1 |
| 112 to 114 | tempo, root (MIDI), scale | scales: 0 Dorian, 1 Minor, 2 Phrygian, 3 Lydian, 4 Pentatonic, 5 Insen, 6 Hirajoshi, 7 Major, 8 Harmonic minor, 9 In |
| 115 | chords | 0 Stay on one, 1 Two, slowly, 2 Four, out and back, 3 Four, wandering, 4 Three, long, 5 Royal road, 6 Noir turn, 7 Trading scales, 8 Tide chords, 9 One voice sinking, 10 The sigh |
| 116 | how the answer answers | 0 as the tune writes it, 1 calls back, lower, 2 calls back, upside down, 3 long notes underneath, 4 shadows it, late and low, 5 only when a drum lane plays it |
| 117, 118 | octave of voice and answer | -2 to 2 |
| 119, 120 | echo and room level | 0 to 1.2 |
| 121 to 124 | the four big faders | 0 to 1 |
| 125 | rocker | -3 to 3 |
| 126 to 129 | mute a strip | 0 or 1 |
| 130 | loudness, set in advance | |
| 131 to 133 | the living part: how much (0 nothing moves), speed of all four oscillators, pull | 0 to 1 |
| 134 to 153 | oscillators (134 + n x 5 + k) | kind, speed, shape, what hurries it (a source), by how much (0.5 is not at all) |
| 154 to 253 | filters and distortions (154 + sound x 20 + k; sounds are voice, answer, hits, air, everything) | filter, cutoff, peak, its third knob, distortion, amount, its second knob, order (1 filters first), then four cords of source, destination, depth (0.5 is none) |

| 254 | the drums that drive: how much their hits move | 0 to 1.5 |
| 255 to 342 | the four drum lanes (255 + lane x 22 + k) | see "Drums that drive" |

Setting a filter, a distortion or a kind of oscillator brings its own settings with it, so those go first. Sources: 0 nothing, 1 to 4
the oscillators, 5 to 8 how loud the voice, answer, hits and air are, 9 velocity, 10 pitch, 11 silence, 12 a new number each note.
Destinations: 0 cutoff, 1 peak, 2 the filter's third knob, 3 and 4 the distortion's two, 5 level.

## The parts

Points are percent of the nRF52840 at 64 MHz, from the cycle model (no flash wait states, cache or interrupts: the real
SP-1 has run up to a fifth higher). Usual is the average; worst is the highest 2 ms with all four faders in the middle, up, or down.
RAM is in bytes. A note maker is weighed inside the clock that calls it, so its figures are upper bounds.

| Place | Part | Faders (down to up) | Points, usual / worst | RAM |
|---|---|---|---|---|
| RHY 1 | Plain clock | Drums (none to all), Gaps (none to many), Breath (short to long), Late (straight to dragging) | 0.1 / 0.3 | 4 |
| RHY 2 | Slow clock | Rests (none to many), Loose (on time to adrift), Kicks (one to three), Ticks (none to many) | 0.1 / 0.2 | 4 |
| RHY 3 | Fireflies | Pull (apart to together), Speed (slow to fast), Stubborn (alike to unlike), Startle (rarely to often) | 0.3 / 2.8 | 104 |
| RHY 4 | Sandpile | Sand (a grain to pouring), Slide (slow to fast), Reach (small to far), Slope (flat to downhill) | 0.1 / 3.2 | 84 |
| RHY 5 | Staircase | Density (few to many), Magnet (free to sticky), Small hits (few to many), Late (straight to dragging) | 0.1 / 0.3 | 16 |
| RHY 6 | Neurons | Nerves (calm to jumpy), Bursts (single to flurries), Manners (talk over to take turns), Speed (slow to fast) | 0.5 / 0.9 | 48 |
| RHY 7 | Endless rush | Direction (slowing to rushing), Busy (sparse to full), Layers (one to all), Uneven (level to ragged) | 0.2 / 0.9 | 24 |
| RHY 8 | Rungler rhythm | Change (loops to rewrites), Loop (short to long), Density (few to many), Small hits (none to many) | 0.1 / 1.8 | 12 |
| RHY 9 | Own 102 drums | Fills (none to all), Hats (few to all), Drop out (never to often), Swing (straight to dragging) | 0.1 / 1.1 | 4 |
| NOTE 1 | Plain line | none | 0.1 / 0.4 | 4 |
| NOTE 2 | Chord tones | none | 0.1 / 0.4 | 4 |
| NOTE 3 | Bell ringers | Bells (three to eight), Calls (plain to shuffled), Rest (none to long), Steps (close to wide) | 0.1 / 0.7 | 16 |
| NOTE 4 | Infinity series | Slow twin (silent to always), Range (narrow to wide), Partner (alone to answered), Rests (none to many) | 0.1 / 2.5 | 4 |
| NOTE 5 | Number tune | Tread (walking to repeating), Range (narrow to wide), Rests (none to many), Return (wandering to homesick) | 0.1 / 0.7 | 4 |
| NOTE 6 | Habit | Mood (habit to boredom), Memory (short to long), Leap (steps to jumps), Rests (none to many) | 0.1 / 1.1 | 48 |
| NOTE 7 | Call and answer | Words (two to five), Silence (short to long), Answer (rarely to always), Ending (open to comes home) | 0.2 / 0.4 | 504 |
| NOTE 8 | Slipping pair | Slip (slower to quicker), Notes (few to many), Change (a little to a lot), Spread (together to apart) | 0.1 / 0.8 | 20 |
| NOTE 9 | Sinking line | Steps (half steps to in the scale), Top (almost silent to busy), Pace (two bars each to half a bar), Depth (four steps to eight) | 0.1 / 0.5 | 4 |
| NOTE 10 | Returning hook | Changes (never to always), Space (little to whole bars), Lean in (rarely to often), Answer (rarely to always) | 0.2 / 0.2 | 516 |
| NOTE 11 | Long landing | Run (two notes to eight), Speed (slow to quick), Held breath (never to always), Space (little to whole bars) | 0.1 / 0.4 | 500 |
| NOTE 12 | Three loops | Five (few to all), Seven (few to all), Sixteen (few to all), Drift (with the chords to all the time) | 0.1 / 1.2 | 32 |
| NOTE 13 | Own 102 loops | Flute (out to every time), Wait (none to long), Touch (even to as played), Notes (all to few) | 0.2 / 0.6 | 20 |
| NOTE 14 | Shift register tune | Change (loops to wanders), Loop (short to long), Range (narrow to wide), Rests (none to many) | 0.1 / 0.3 | 4 |
| VOX, ANS 1 | Pluck | Bright (dark to bright), Under (none to an octave down), Width (narrow to wide), Hard (soft to hard) | 4.3 / 6.7 | 264 |
| VOX, ANS 2 | Scanned string | Tension (loose to tight), Damping (rings to muted), Pluck (broad to sharp), Twist (round to growling) | 8.6 / 10.1 | 1308 |
| VOX, ANS 3 | Parabola | Bright (dark to bright), Slow (tone to drips), Bend (down to up), Ring (short to long) | 8.3 / 11.5 | 208 |
| VOX, ANS 4 | Coherence, light | Healing (quick to slow), Apart (a little to wild), Grit (clean to torn), Edge (soft to sharp) | 13.4 / 13.9 | 120 |
| VOX, ANS 5 | Throat | Rate (drips to sings), Vowel (oo to ee), Gaps (none to many), Breath (steady to shaky) | 5.1 / 7.2 | 216 |
| VOX, ANS 6 | Two sines, one law | Law (lower to bits), Interval (octave to odd), Lean (first to second), Bright (dark to open) | 9.4 / 10.8 | 188 |
| VOX, ANS 7 | Ribbon | Bright (muted to open), Nose (round to nasal), Scoop (straight to from below), Vibrato (none to late and wide) | 3.2 / 3.2 | 120 |
| VOX, ANS 8 | Gendy | Wander (steady to wild), Uneven (even to lurching), Bright (dark to bright), Edge (ramps to steps) | 4.9 / 6.5 | 468 |
| VOX, ANS 9 | Rungler | Chaos (in tune to torn), Ratio (low to high), Bright (dark to bright), Ring (dry to squelchy) | 3.3 / 3.4 | 128 |
| VOX, ANS 10 | Glow | Bright (dark to warm), Bell (none to some), Breath (none to airy), Vibrato (still to moving) | 7.4 / 8.7 | 176 |
| VOX, ANS 11 | Upright | Wood (dark to woody), Finger (soft to thump), Slide (none to from below), Octave (none to up front) | 6.7 / 7.9 | 144 |
| VOX, ANS 12 | Flute | Breath (clean to airy), Blast (pure to overblown), Vibrato (none to late and wide), Distance (close to comes and goes) | 6.2 / 6.2 | 96 |
| VOX, ANS 13 | Electric piano | Tine (none to ringing), Bark (soft to growling), Body (thin to warm), Tremolo (none to side to side) | 9.8 / 10.6 | 144 |
| VOX, ANS 14 | Felt piano | Hammer (soft to hard), Thump (none to close by), Two strings (as one to beating), Octave below (none to under it) | 8.1 / 10.0 | 208 |
| VOX, ANS 15 | Drawbars | Overtones (mellow to full), Hand (leaves them to keeps moving), Knock (none to on every note), Cabinet (stopped to fast) | 4.3 / 6.3 | 1204 |
| VOX, ANS 16 | Stained glass | Color (clear to colored), Lighting up (all at once to one by one), Glow (fades to stays), Flicker (still to flickering) | 8.8 / 11.1 | 324 |
| VOX, ANS 17 | Slow pulse | Bright (dark to open), Breathing (hollow to thin and back), Octave below (none to under it), Closes (stays open to as it goes on) | 9.9 / 10.0 | 120 |
| VOX, ANS 18 | Nylon | Plucked with (a thumb to a nail), Ring (muted to long), Where (the middle to near the bridge), Brushed (plucked to brushed) | 7.7 / 10.2 | 4200 |
| VOX, ANS 19 | Undertones | Tone (round to hollow), Swells (steady to in turn), Below (mostly the note to mostly under it), Each swell (short to long) | 8.0 / 9.9 | 168 |
| VOX, ANS 20 | Confetti | How many (a few to a crowd), Pieces (dots to ribbons), Reach (one note to two octaves), Order (any to in turn) | 4.3 / 14.3 | 288 |
| HIT 1 | Plain drums | none | 4.4 / 4.4 | 44 |
| HIT 2 | Shrapnel | Crumble (whole to gravel), Weight (light to heavy), Bend (falling to rising), Length (ticks to trails) | 1.3 / 18.8 | 720 |
| HIT 3 | Crumbs | Look back (just now to earlier), Speed (slow to fast), Length (crumbs to slices), Backwards (never to always) | 3.6 / 7.6 | 32928 |
| HIT 4 | Lake ice | Distance (near to far), Thickness (thin to thick), Cracks (one to branching), Under (nothing to boom) | 5.0 / 7.6 | 392 |
| HIT 5 | Kit | Tune (low to high), Length (short to long), Bright (dull to bright), Loose (exact to by hand) | 2.3 / 7.4 | 2436 |
| AIR 1 | Bubbles | Flow (drip to boil), Size (small to big), Rise (level to rising), Tuned (wild to in key) | 15.6 / 23.0 | 392 |
| AIR 2 | Creak | Load (light to heavy), Swell (slow to quick), Size (small to a hull), Hand (even to uneven) | 4.3 / 4.7 | 96 |
| AIR 3 | Whistlers | Distance (near to far), Storms (few to many), Dawn (silent to busy), Pitch (low to high) | 4.4 / 7.2 | 408 |
| AIR 4 | Dissolve | State (chord to wind), Tide (slow to quick), Light (dark to bright), Ripples (still to rippling) | 12.6 / 12.6 | 96 |
| AIR 5 | Pond | Nerves (calm to jumpy), Call (croak to chatter), Size (small to huge), Crowd (one to many) | 7.3 / 9.5 | 124 |
| FX 1 | XOR tape | Trick (swap to stutter), Pieces (long to short), Mix (dry to all of it), Echo (once to repeating) | 3.6 / 3.9 | 32800 |
| FX 2 | Wavesets | Repeats (once to twelve), Sines (original to all sines), Holes (none to many), Pieces (tiny to long) | 7.3 / 7.6 | 9068 |
| FX 3 | Walkaway echo | Walk (sinking to climbing), Repeats (few to endless), Time (short to long), Dark (open to dark) | 10.6 / 10.6 | 32912 |
| FX 4 | Collapse | Damage (a crack to ruin), Healing (quick to slow), How (frozen to torn), When (rarely to every kick) | 4.5 / 5.6 | 52 |
| FX 5 | Undertow | Pull (none to inside out), Slow wave (clear to murky), Return (lazy to snappy), Below (none to octave down) | 6.4 / 6.5 | 28 |
| FX 6 | Bit flips | Which bit (small to big), How often (now and then to always), Hold (clean to crushed), Mix (dry to all of it) | 7.3 / 7.6 | 32 |
| FX 7 | Rungler filter | Clock (slow to quick), Depth (none to shut), Ring (soft to squelchy), Memory (repeats to forgets) | 2.9 / 3.0 | 32 |
| FX 8 | Soggy comb | Wet (dry to soaked), Tune (low to two octaves up), Ring (short to long), Grit (clean to rough) | 8.2 / 8.2 | 8216 |
| ECHO 1 | Plain echo | Time (short to long), Repeats (few to many), Dark (open to dark), Width (middle to wide) | 2.1 / 2.1 | echo tape |
| ECHO 2 | Tape | Time (short to long), Repeats (few to many), Dark (open to dark), Wear (steady to worn) | 2.9 / 2.9 | echo tape |
| ECHO 3 | Dub | Time (short to long), Repeats (few to endless), Dark (open to dark), Throws (everything to a few hits) | 2.4 / 2.4 | echo tape |
| ECHO 4 | Backwards | Time (short to long), Repeats (few to many), Dark (open to dark), Overlap (with gaps to overlapping) | 5.5 / 5.5 | echo tape |
| ECHO 5 | Crumbling | Time (short to long), Repeats (few to many), Dark (open to dark), Decay (whole to in crumbs) | 2.8 / 2.9 | echo tape |
| ECHO 6 | Climbing | Time (short to long), Repeats (few to many), Dark (open to dark), Interval (octave down to octave up) | 3.4 / 3.4 | echo tape |
| ECHO 7 | Scatter | Time (short to long), Repeats (few to many), Dark (open to dark), Moves (rarely to often) | 5.3 / 5.4 | echo tape |
| ECHO 8 | Catch | Time (short to long), Hold (briefly to for bars), Dark (open to dark), Wear (stays to fades) | 2.6 / 2.6 | echo tape |
| ROOM 1 | Small room | Size (small to big), Tail (short to long), Dark (open to dark), Width (narrow to wide) | 9.8 / 9.8 | room |
| ROOM 2 | Hall | Size (small to big), Tail (short to long), Dark (open to dark), Late (at once to far behind) | 11.5 / 11.5 | room |
| ROOM 3 | Chamber | Size (small to big), Tail (short to long), Dark (open to dark), Late (at once to far behind) | 11.4 / 11.4 | room |
| ROOM 4 | Shimmer | Size (small to big), Tail (short to long), Dark (open to dark), Halo (none to bright) | 12.6 / 12.6 | room |
| ROOM 5 | Bloom | Size (small to big), Tail (short to long), Dark (open to dark), Smear (grainy to smooth) | 12.9 / 12.9 | room |
| ROOM 6 | Spring | Size (small to big), Tail (short to long), Dark (open to dark), Boing (soft to springy) | 10.4 / 10.5 | room |
| ROOM 7 | Sand | Reach (just now to a second ago), Tail (short to long), Dark (open to dark), Grains (dust to pebbles) | 9.2 / 9.2 | room |

A strip costs 0.48 points, 1.4 more with low cut, 2.3 more with brightness, and a character adds: warm 2.6, folded 3.4, crushed 1.1, bit flip 3.6, ring 1.3, wobble 3.9, comb 2.5, rungled 2.9.
Kit sounds cost 0.4 to 3.9 points each while they ring. The 33 mixes take 41 to 67 points on average, 72 at worst.

### By what rings

A voice or a kit costs what rings in it, so the same part can cost three times as much in one harbor as in another. Built with `-DTALLY`
(the page is, the firmware needn't be), `lab_tally()` counts the ringing notes, bubbles and drums block by block: 0 the voice, 1 its answer,
2 bubbles, 3 to 9 drums by how they are made. Over 20 seconds of a harbor, its cost is then 16 points for what holds it together, plus:

| Voice | At rest | Each ringing note |
|---|---|---|
| pluck | 0.2 | 3.3 |
| scanned string | 3.8 | 3.7 |
| parabola | 4.0 | 3.5 |
| coherence | 0.1 | 13.6 |
| throat | 0.1 | 2.8 |
| two sines | 3.5 | 3.0 |
| ribbon | 0.1 | 3.0 |
| gendy | 0.7 | 2.5 |
| rungler | 0.2 | 3.1 |
| glow | 0.7 | 4.0 |
| upright | 0.1 | 3.8 |
| flute | 2.0 | 2.5 |
| electric piano | 0.1 | 3.3 |
| felt piano | 0.1 | 2.3 |
| drawbars | 2.6 | 1.6 |
| stained glass | 0.1 | 2.8 |
| slow pulse | 0.1 | 3.8 |
| nylon | 0.1 | 2.5 |
| undertones | 3.8 | 2.5 |
| confetti | 0.1 | 3.0 |

Drums are counted twice a block, once for each half. Each count costs: body 1.4, noise 1.4, modes 0.9, shaker 1.2, string 0.8, rungler 1.9, gendy 2.6. So a ringing low drum is 2.8 points. Each bubble: 2.6. Everything else costs what the table above says. Against the cycle model
this came within 4 points on 20 harbors, eight mixes slimmed down and twelve random ones.
The figures come from `host/ringing.sh`.

## The living part

| | Kind | Knobs (down to up) | Points |
|---|---|---|---|
| Oscillator 1 | Tide | Speed, Shape (quick to rise to slow to rise) | 0.2 |
| Oscillator 2 | Slope | Speed, Shape (strikes to swells) | 0.2 |
| Oscillator 3 | Euclid | Speed, Shape (few to all sixteen) | 0.2 |
| Oscillator 4 | Steps | Speed, Shape (loops to rewrites) | 0.2 |
| Oscillator 5 | Wander | Speed, Shape (smooth to shaky) | 0.2 |
| Oscillator 6 | Rungler | Speed, Shape (restless to locked) | 0.2 |
| Oscillator 7 | Storm | Speed, Shape (mild to wild) | 0.2 |
| Oscillator 8 | Bounce | Speed, Shape (dead to springy) | 0.2 |
| Oscillator 9 | Nerve | Speed, Shape (sleepy to jumpy) | 0.2 |
| Oscillator 10 | Breath | Speed, Shape (even to uneven) | 0.2 |
| Oscillator 11 | Stairs | Speed, Shape (short to long) | 0.2 |
| Filter 1 | Low pass | Cutoff (dark to open), Peak (flat to peaky), Slope (gentle to steep) | 1.7 |
| Filter 2 | SEM | Cutoff (low to high), Peak (flat to peaky), Shape (low pass to high pass) | 1.7 |
| Filter 3 | Polivoks | Cutoff (dark to open), Peak (flat to howling), Shape (low pass to band) | 2.0 |
| Filter 4 | Resonant | Cutoff (dark to open), Whistle (none to sings), In key (free to on the scale) | 2.4 |
| Filter 5 | Notch | Place (low to high), Ring (soft to hollow), Apart (together to far apart) | 1.6 |
| Filter 6 | Comb | Note (low to high), Ring (short to long), Kind (hollow to full) | 2.7 |
| Filter 7 | Low pass gate | Open (shut to open), Decay (short to long), Fades (only darker to quieter too) | 1.0 |
| Filter 8 | Mouth | Size (big to small), Lips (loose to tight), Vowel (oo to ee) | 4.7 |
| Filter 9 | Chord | Height (low to high), Ring (short to long), Turns (all at once to one at a time) | 5.1 |
| Distortion 1 | Chebyshev | Amount, Harmonic (second to sixth) | 3.8 |
| Distortion 2 | Fuzz | Amount, Starve (steady to sputters) | 3.6 |
| Distortion 3 | XOR | Amount, Bits (a few to all) | 4.5 |
| Distortion 4 | Through-zero FM | Amount, Ratio (an octave down to five times) | 3.6 |
| Distortion 5 | Random alias | Amount, Steps (even to random) | 2.9 |
| Distortion 6 | Divider | Amount, Counts (two to eight) | 3.9 |
| Distortion 7 | Slew | Amount, Lean (even to lopsided) | 2.6 |

Points are for one sound. A sound with anything on it costs 1.9 more, the whole mix 2.3 and then twice each figure, the four loudness
meters 0.48. RAM is about 500 bytes a sound, and 2 KB more for a comb.

- Everything reads levels that are measured against each sound's own recent loudest, so a cord means the same on a quiet voice as on a
  loud one. Levels are taken after the filter: a cord from a sound to itself is a loop, and two sounds can hold each other down.
- The oscillators find the nearest simple fraction of a bar, or of each other, and Pull draws them there. A hard drum can knock them out
  again.
- Under about 130 Hz a sound goes around its distortion. The makeup gain is worked out from what went in, so more distortion isn't louder.
- The living part has its own random numbers. With it off, rigs 0 to 75 are the same to the last bit as before it was added.
- `lab_live()` gives what it is doing right now, for a page or for the four lights.

## Drums that drive

Each of the four lanes has 22 settings (`W_` in `drive.h`), all 0 to begin with but where it says so:

| k | What | Values |
|---|---|---|
| 0 | when it hits | 0 the rhythm’s own hits, 1 pulse, 2 3 in 8, 3 5 in 8, 4 5 in 12, 5 7 in 12, 6 7 in 16, 7 9 in 16, 8 golden, 9 golden, inside out, 10 fractal, 11 fractal, inside out, 12 on the rests, 13 between the notes, 14 contrapuntal, 15 with the tune |
| 1 | rate | 0 to 6: every 4th, 3rd, 2nd step, every step (3, the default), 2, 3 or 4 times a step |
| 2 | shift | 0 to 15 steps later |
| 3 | combine | 0 as it is, 1 only on the tune's rests, 2 only on its notes, 3 turned around |
| 4 | what is heard | 0 the drum, 1 nothing (it only drives), 2 round robin of its own kind, 3 round robin of the four lanes |
| 5 to 8, 9 to 12 | two things a hit moves | target, amount (-1 to 1), shape (0 pump, 1 blip, 2 hold, 3 ramp), seconds (0.02 to 4) |
| 13 | both at once, or in turn | 0, 1 |
| 14 | who plays a note | 0 nobody, 1 voice, 2 answer, 3 the drum itself, in tune, 4 voice and answer in turn |
| 15 | the note, from the tune's | 0 the tune’s note, 1 a third above, 2 a fifth above, 3 an octave above, 4 upside down, 5 against the tune, 6 the key note, 7 drifts around it, 8 a seventh above, 9 a ninth above |
| 16 to 18 | arp, its notes, its range | 0 none, one note a hit, 1 up, 2 down, 3 up and down, 4 at random, 5 from the middle out; 0 the chord, 1 thirds up, 2 thirds down; 1 to 3 octaves |
| 19 to 21 | octave, level, length | -2 to 2, 0 to 1, 0 to 1 |

Targets: 1 everything but the drums, 2 to 5 the level of voice, answer, drums, air, 6 to 9 their brightness, 10 a throw to the echo,
11 a throw to the room, 12 the echo's repeats, 13 leaves drum hits out, 14 to 33 the faders of voice, answer, hits, air and effect,
34 to 58 the filters and distortions of the living part (34 + sound x 5 + cutoff, peak, third knob, amount, second knob).

- A lane with a pattern of its own no longer plays the rhythm's hits. The rhythm still sends its notes to the tune.
- An arp on the same chord starts one note further on after two bars, and again after two more.
- The next drum in a round robin of one kind is played as loud as the lane's own, by a small table in `drive.h`.
- On the cycle model, lanes with patterns of their own take 0.3 points together, one target 0.25, eight targets 1, a throw about 1, a
  brightness that was fully open up to 3 (its filter comes in). Notes cost what the voice costs. A silent drum is not made at all, which
  saves 1 to 4 points. RAM: about 1.2 KB.
- With it off, every rig is the same to the last bit as before it was added.

## Tight ones

Fifteen parts in `tight.h`, each built on one trick with shifts, XOR and AND, or on a random walk between two walls. They are off: build
with `-DLAB_RAIN -DLAB_TIGHT` to get them. Without the flags all 104 rigs are the same to the last bit as before. The ideas are old and
well known (HAKMEM 149, Karplus and Strong, Xenakis' GENDYN, Hordijk's rungler and Benjolin, delta modulation, octave dividers, Gray
code, rule 90, Schroeder's rooms). The code was written from scratch.

| Part | What | Faders | Points | Bytes |
|---|---|---|---|---|
| RHY 10 | Folding row: rule 90 on sixteen cells, burns out within eight bars, then rests | hats, back beat, rest, late | 0.1 | 4 |
| RHY 11 | Walking clock: a bar in uneven pieces whose cuts wander | wander, pieces, lopsided, pull to the grid | 0.1 | 16 |
| NOTE 15 | Walking tune: eight notes, each on its own walk along the scale | notes move, lengths move, reach, gaps | 0.1 | 19 |
| NOTE 16 | One at a time: a chord in Gray code, one voice moves at each step | pace, gaps, length, register | 0.1 | 0 |
| NOTE 17 | Two registers clocking each other | turns over, busy, reach, low answers | 0.1 | 3 |
| VOX, ANS 21 | One-bit strings: Karplus and Strong with a coin toss for the average | pluck, damping, bow, width | 8.5 | 400 |
| VOX, ANS 22 | The register is the wave: 32 bits read round at the note's pitch | turns over, changes, bright, width | 6.5 | 148 |
| HIT 6 | Kick from two numbers in a circle, snare from a random word, hat from its XOR | dark, length, knock, grain | 3.5 | 44 |
| AIR 7 | Drops on the chord: ANDed random words, five ringing circles | rain, ring, octave, splash | 4.8 | 92 |
| AIR 8 | Surf that finds its note: Xenakis' walk, calm or wild | finds it, size, octave, waves | 8.0 | 112 |
| AIR 9 | Eight bits, eight strings of the chord | pace, ring, octave, turns over | 3.8 | 172 |
| FX 9 | Flip-flop octave | amount, follows, second octave, dry | 3.5 | 32 |
| FX 10 | Shifted: up one to three bits and folded, when a register says so | how far, how often, sample rate, amount | 3.3 | 32 |
| ECHO 9 | One-bit echo: 1.4 seconds in 4 KB | time, repeats, dark, rough | 4.6 | 4140 |
| ROOM 8 | Shift room: whole numbers, every gain a shift | size, length, dark, width | 4.4 | 7316 |

Points are % of a 2 ms block on the cycle model, on top of the same setting without the part. A voice's strip and filter are in them.
`lab_told()` and `lab_line()` hand a page the parts' own bits to draw; `-DLAB_NOTAP` leaves them out. `host/stress_tight.py` runs all of
them at the ends of their faders and in random harbors under the sanitizers: clean. `arp.h` is part of the same runs. Not yet heard on an SP-1.

### Key, tuning and the arpeggiator

`arp.h` adds fifteen settings, which `lab_load` puts back to rest. At rest every part plays as it did before, to the last bit.

| Number | What | Values |
|---|---|---|
| 343 | scale for everything | -1 the setting's own, else 0 to 17: the ten above, 10 Harmonic major, 11 Mixolydian, 12 Major pentatonic, 13 Yo, 14 Phrygian dominant, 15 Double harmonic, 16 Blues, 17 Whole tone |
| 344 | octave | -2 to 2 |
| 345 | tuning, counted from the key note | 0 equal, 1 just, 2 Pythagoras, 3 mean tone, 4 overtones, 5 sevens, 6 seven equal steps, 7 slendro, 8 pelog |
| 346 | fine tuning in cents | -120 to 120 |
| 347 | arpeggiator | 0 off, 1 the voice plays it, 2 the air part plays it (AIR 7, 8 and 9) |
| 348 | order | 0 up, 1 down, 2 up and down, 3 centre out, 4 centre in, 5 patterned |
| 349 | octaves | 1 to 4 |
| 350 | which way the octaves go, or which end the other orders start from | 0 up, 1 down |
| 351 | moves by | 0 notes, 1 octave jumps |
| 352 | speed | 0 the part's own rhythm, 1 1/4, 2 1/8, 3 1/8 triplets, 4 1/16, 5 1/16 triplets, 6 1/32, 7 every hit of the rhythm |
| 353 | runs through | 0 three notes of the chord, 1 four, 2 root and fifth, 3 the scale |
| 354 | starts over | 0 when it's through, else after that many notes, up to 16 |
| 355, 356 | note length, gaps | 0 to 1 |
| 357 | pattern | 0 two up and one back, 1 low note in between, 2 bits read backwards, 3 Gray code, 4 infinity series, 5 rungler, 6 every third note, 7 random, never the same twice |

The order is worked out from the number of the step, so nothing is stored. The chord's inversion turns every two bars and follows the note
the tune last held, so it doesn't sit on one figure. On the cycle model an arpeggio costs 0.2 points where a voice plays already, up to
4 octaves at 1/32. On a setting with only drums it needs a voice first: the folding row with an arpeggio took 3.5 points more than with
the same voice playing its tune.

## In a harbor

- A rhythm maker calls `hit(lane, level, who)`: lanes 0 low, 1 middle, 2 small, 3 accent, 4 notes only. `hmask` and `nmask`
  say which lanes strike the kit and which ask the note maker for a note.
- A note maker returns a MIDI note in the harbor's key, or -1 for a rest, or plays its own phrases (`call/answer`, `slipping pair`
  and the others from 7 on). Notes are made as they are needed; only the 102 BPM loops are stored.
- XOR tape, Walkaway echo and Crumbs each want 32 KB. In the firmware they should share the echo's tape, one at a time.
- In the mixes: F1 the voice and the tune, F2 the rhythm and the wear on the drums, F3 the air (or the answer), F4 the effect (or the
  living part, or the echo and room). Rocker up: another deal of the same parts, and each cord moves to the next oscillator. Rocker down: slower, then the tune only, then mostly air.
- Changing a part or a character dips the mix for 2 ms so it doesn't click.

## Checked

Every newer part at the ends of its faders and stops, and random harbors, and 900 random settings of the living part and 990 of the drums that drive, under the address and undefined-behavior
sanitizers: clean, nothing above 1.00 after the limiter. Every control was compared low against high to make sure it does something.
Not yet heard on an SP-1.
