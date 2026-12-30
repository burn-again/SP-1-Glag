# The sound bench

27 small sound generators for the SP-1, in one C file: no malloc, no libm, float, 24 kHz, blocks of 48 frames (2 ms).
Not in any firmware yet. Each part has four faders (0 to 1) and seven deals for the rocker (-3 to +3).

- `lab.c`: the parts, and a bench that joins one of each kind. `lab.h`: how to drive it.
- `rigs.h`: where each part's faders start, each part on its own (0 to 26), and six mixes (27 to 32).
- `gain.h`: loudness, worked out in advance by `host/gain.py`.
- `web_glue.c`: what a page needs to run the same file as WebAssembly.
- `host/`: renders and measurements on a computer (`nat.c`, `ana.py`, `sweep.py`), and the cycle count (`dev.c`, `dev_rows.py`, `cost.py`).

## The parts

Points are percent of the nRF52840 at 64 MHz, from the cycle model (no flash wait states, cache or interrupts: the real
SP-1 has run up to a fifth higher). Usual is the average with the faders in the middle; worst is the highest 2 ms with
all four in the middle, up, or down. RAM is in bytes.

| Slot | Part | Faders (down to up) | Points, usual / worst | RAM |
|---|---|---|---|---|
| RHY 3 | Fireflies | Pull (apart to together), Speed (slow to fast), Stubborn (alike to unlike), Startle (rarely to often) | 0.3 / 2.6 | 104 |
| RHY 4 | Sandpile | Sand (a grain to pouring), Slide (slow to fast), Reach (small to far), Slope (flat to downhill) | 0.1 / 3.2 | 84 |
| RHY 5 | Staircase | Density (few to many), Magnet (free to sticky), Small hits (few to many), Late (straight to dragging) | 0.1 / 0.3 | 16 |
| RHY 6 | Neurons | Nerves (calm to jumpy), Bursts (single to flurries), Manners (talk over to take turns), Speed (slow to fast) | 0.5 / 0.8 | 48 |
| RHY 7 | Endless rush | Direction (slowing to rushing), Busy (sparse to full), Layers (one to all), Uneven (level to ragged) | 0.2 / 0.8 | 24 |
| NOTE 3 | Bell ringers | Bells (three to eight), Calls (plain to shuffled), Rest (none to long), Steps (close to wide) | 0.1 / 0.5 | 16 |
| NOTE 4 | Infinity series | Slow twin (silent to always), Range (narrow to wide), Partner (alone to answered), Rests (none to many) | 0.1 / 2.4 | 4 |
| NOTE 5 | Number tune | Tread (walking to repeating), Range (narrow to wide), Rests (none to many), Return (wandering to homesick) | 0.1 / 0.5 | 4 |
| NOTE 6 | Habit | Mood (habit to boredom), Memory (short to long), Leap (steps to jumps), Rests (none to many) | 0.1 / 0.9 | 48 |
| VOX 2 | Scanned string | Tension (loose to tight), Damping (rings to muted), Pluck (broad to sharp), Twist (round to growling) | 9.6 / 9.6 | 1236 |
| VOX 3 | Parabola | Bright (dark to bright), Slow (tone to drips), Bend (down to up), Ring (short to long) | 6.7 / 7.3 | 160 |
| VOX 4 | Coherence, light | Healing (quick to slow), Apart (a little to wild), Grit (clean to torn), Edge (soft to sharp) | 12.4 / 12.8 | 112 |
| VOX 5 | Throat | Rate (drips to sings), Vowel (oo to ee), Gaps (none to many), Breath (steady to shaky) | 6.3 / 6.8 | 180 |
| VOX 6 | Two sines, one law | Law (lower to bits), Interval (octave to odd), Lean (first to second), Bright (dark to open) | 8.8 / 9.3 | 152 |
| HIT 2 | Shrapnel | Crumble (whole to gravel), Weight (light to heavy), Bend (falling to rising), Length (ticks to trails) | 0.5 / 17.0 | 720 |
| HIT 3 | Crumbs | Look back (just now to earlier), Speed (slow to fast), Length (crumbs to slices), Backwards (never to always) | 2.8 / 7.5 | 32928 |
| HIT 4 | Lake ice | Distance (near to far), Thickness (thin to thick), Cracks (one to branching), Under (nothing to boom) | 3.3 / 8.2 | 392 |
| AIR 1 | Bubbles | Flow (drip to boil), Size (small to big), Rise (level to rising), Tuned (wild to in key) | 1.9 / 23.4 | 392 |
| AIR 2 | Creak | Load (light to heavy), Swell (slow to quick), Size (small to a hull), Hand (even to uneven) | 4.3 / 4.7 | 96 |
| AIR 3 | Whistlers | Distance (near to far), Storms (few to many), Dawn (silent to busy), Pitch (low to high) | 4.6 / 5.9 | 408 |
| AIR 4 | Dissolve | State (chord to wind), Tide (slow to quick), Light (dark to bright), Ripples (still to rippling) | 12.5 / 12.5 | 96 |
| AIR 5 | Pond | Nerves (calm to jumpy), Call (croak to chatter), Size (small to huge), Crowd (one to many) | 6.2 / 7.7 | 124 |
| FX 1 | XOR tape | Trick (swap to stutter), Pieces (long to short), Mix (dry to all of it), Echo (once to repeating) | 3.6 / 3.9 | 32800 |
| FX 2 | Wavesets | Repeats (once to twelve), Sines (original to all sines), Holes (none to many), Pieces (tiny to long) | 7.3 / 7.6 | 9068 |
| FX 3 | Walkaway echo | Walk (sinking to climbing), Repeats (few to endless), Time (short to long), Dark (open to dark) | 10.6 / 10.6 | 32912 |
| FX 4 | Collapse | Damage (a crack to ruin), Healing (quick to slow), How (frozen to torn), When (rarely to every kick) | 4.7 / 5.6 | 52 |
| FX 5 | Undertow | Pull (none to inside out), Slow wave (clear to murky), Return (lazy to snappy), Below (none to octave down) | 6.4 / 6.5 | 28 |

A note maker is weighed inside the plain rhythm that calls it, so its figures are upper bounds.

Whole mixes, with the bench's own echo and room: 27 to 57 points on average over the same three fader positions, 63 at worst.

## In a harbor

- A rhythm maker calls `hit(lane, level, who)`: lanes 0 low, 1 middle, 2 small, 3 accent, 4 notes only. `hmask` and `nmask`
  say which lanes strike the kit and which ask the note maker for a note.
- A note maker returns a MIDI note in the harbor's key, or -1 for a rest. The rhythm or note count and the deal are all it needs, so
  no notes are stored. Number tune depends on the deal only; the harbor number can be its seed.
- XOR tape, Walkaway echo and Crumbs each want 32 KB. In the firmware they should share the echo's tape, one at a time.
- In the mixes: F1 the voice and the tune, F2 the rhythm and the wear on the drums, F3 the air, F4 the effect. Rocker up:
  another deal of the same parts. Rocker down: slower, then the tune only, then mostly air.

## Checked

Every part at six sets of fader and rocker extremes under the address, undefined-behavior and float-cast sanitizers: clean.
Peaks with the faders at either end: 0.88 or lower after the bench's limiter. Not yet heard on an SP-1.
