# Living LFO: Phase 0

A generative "living LFO" for the SP-1. Four faders (F1 Body, F2 Notes, F3 Brightness, F4 Space)
drive four cross-coupled modulators. The 16 fader corners are stable "harbors" and the space
between them is chaotic "open water". This folder holds Phase 0 of the brief: the engine on its
own, with faders going in and events and live parameters coming out. It also holds the brief's
six-item test checklist. There is no sound and no hardware code yet.

**Phase 0 is in C, not Python.** The brief targets CircuitPython 11, but Glag is C on Zephyr.
A CircuitPython image would replace Glag on the device rather than run beside it (both are
full apps at 0x20000). So the engine is written the way Glag's engine is:

- plain C99, float only, no `double`;
- no libm in the tick and no malloc;
- no hardware access;
- builds with `-Wall -Wextra -Wpedantic -Wdouble-promotion -Werror`.

It can go into a Glag build as it is. The device stages below assume that.

## Files

| File | What it is |
|---|---|
| `living_lfo.h`, `living_lfo.c` | The engine. All tunable constants are in the config block at the top of `living_lfo.c` and are copied into an `ll_config` at `ll_init()`, so tests can change any of them. |
| `ll_zeta_table.h` | ζ(1/2 + it) for t = 0..200 in steps of 0.05 (4001 int16 Re/Im pairs, 16 KB of flash), plus the 79 zeros below t = 200. Generated. |
| `tools/gen_zeta.py` | Regenerates the table with mpmath (`pip install mpmath`; about 10 s; deterministic). |
| `host/ll_test.c` | The brief's checklist, tests 1–6. Exits 1 on any failure. `ll_test N` runs one test. |
| `host/ll_sim.c` | A command-line simulator that prints events and parameter lines, or writes a CSV. |
| `host/cpu/` | Cycle count on a Cortex-M4F model (Unicorn + Capstone, Glag-style instruction weights). |
| `host/run_tests.sh` | Builds everything, runs the checklist, shows a minute of open water, and runs the cycle count when it can. |
| `web/` | The browser emulator: `ll_wasm.c` (glue), `ll_synth.c` (the page's synth and its per-harbor sound table), `emulator.html`, `build.sh`, and `ll_render.c` (the same sound rendered to WAV on a computer, from a patch code if given). |

## Hearing it: the browser emulator

`web/` builds one page that runs the engine as WebAssembly. It has four faders, the track
buttons, ••, PLAY, rocker and volume, the LEDs, a clickable map of the 16 harbors, live
parameter bars and a scrolling piano roll. Events start at their exact sample (tick + frac), as
Glag's 1 ms sub-blocks would place them.

This is **v4**. v1 (one sketch sound for every harbor) is commit `4b9a3b8`, v2 (a sound per
harbor) is commit `af5ff5b`, and v3 (harbors that hold their key, the time envelope, T1–T4 roles)
is commit `507afec`. All three pages are still published on their own for comparison.

**What v4 adds:**

- **Scenes on T1–T4, an A-to-B macro fade.** Hold a T button for 5 seconds and it keeps what
  plays: where the faders sound, the time, the latched harbor and harmony, the motion, its loop,
  and which layers are muted or dropped. Tap it and everything fades there: the faders glide
  (the page shows where they sound with a coral outline), and the harmony and motion change
  halfway. The fade is 6 s at ×1 and follows the time rocker, 6/√time, from 1.5 s to 24 s
  (12 s at ÷4, 3 s at ×4). Tap the scene you are fading to and it turns back; tap the one you
  are at and it fades back to your faders; move a fader by hand and that fader is yours again.
  While a scene sounds, it holds the harmony. Shift + T1–T4 are v3's hold, roll, lock and drop;
  a setting swaps them for the mutes, or brings back v3's or v2's buttons.
- **A harbor is the last 3 %.** A hit needs every fader within 3 % of the corner, as the faders
  read on the device, and the blend snaps to the harbor's own sound there.
- **The arp keeps a steady grid** (`cfg.grid_lock`): every gap is 1, 2, 3, 4, 6 or 8 steps and
  ratchets divide a step evenly, so no gap generator chops a line into odd rhythms.
- **Phrases** (`cfg.phrasing`): in the noir harbors the arp plays lines and breathes between
  them, its last note held, after Glag's noir phrases.
- **Glag's chords and song forms** (`cfg.gchords`): each harbor plays one of Glag's
  progressions (the line cliché, the royal road, the coast, Dorian vamp...) as chromatic chords
  with their ninths, elevenths and thirteenths. Full bloom and Lesnoto brass play song forms:
  verse, pre-chorus, chorus, bridge and the last chorus a semitone up for full bloom, with a
  glue section between, drawn as Glag's World II and city pop draw theirs (never the same twice
  running, each once before any repeats): the drums alone, the bass alone, stop time, kime,
  a ritardando, a wash, a filter sweep, dub, a half-time vamp.
- **1100 is Lesnoto brass**, after Glag's World piece: G harmonic minor, i (2 bars), iv, V7, a
  bridge on III, VII, i, V7; 7/8 grouped 3 + 2 + 2 at 75 BPM; the tapan's beater on the groups,
  the tuba's oom, the sax's afterbeats, and the trumpet's line ornamented (a grace from above
  on the downbeat or a long note, else a mordent).
- **Closer to Glag's noir and city pop.** Embers and fog are its doom jazz: a tenor sax and a
  Rhodes in phrases, the double bass walking to each chord, Glag's brushes (circling sweeps on
  1 and 3, the tap laid on the head then dragged, a felt kick, the stir, ghosts), no ride.
  Full bloom and the sequencer are its city pop: the boogie and city pop D grooves, ghost
  snares, a crash on each new section, tom fills into the next one, claps in choruses, the bass
  approaching the next chord by a semitone, the comping thinner in verses.
- **Hats, not a Geiger counter.** Most of the crispy crackle now plays as hats on the grid's
  half steps (metal and noise, high-passed twice); how much stays vinyl crackle is a column per
  harbor. The Geiger harbor's clicks follow the time rocker.
- **Glag's shapers and glue** (see below for where they sit): a Chebyshev exciter on the lead
  and comping, fuzz on the bass, XOR on the kit, Glag's overdrive shape for the mix drive, and
  its glue compressor on the mix in place of the old soft one.

**What v3 added:**

- **Each harbor has a key, a scale and a mode.** There are six scale families: major, melodic
  minor, harmonic minor, harmonic major, double harmonic and pentatonic. Every family has seven
  degrees, so chords, dyads and registers work the same in all of them; the pentatonics double
  two degrees, which makes their chords sixes and nines. Some examples: fog is B♭ Aeolian,
  embers C harmonic minor, monolith D♭ Phrygian dominant, dripping A minor pentatonic,
  submerged E Hungarian minor and the sequencer E♭ Ionian (the table is in `living_lfo.c`).
- **A harbor holds the harmony.** A harbor is *hit* when every fader is within 3 % of its
  corner (v3 took half the blend; v4 follows the device's faders). It then holds the key, scale,
  mode and chord progression for 16 seconds and until another harbor is hit. So the faders can
  lean toward other harbors' sounds without changing key. Leaving a harbor (under 30 % of the
  blend) and coming back is a new hit. The new harmony starts on the next grid step, with the
  progression's first chord.
- **Each hit rolls the motion.** The note source, modulator shape, gap generator and spread
  (as the brief, round-robin, lead only, chords) each change to a different one, and the loop
  length is picked from 5 to 16. The rolls come from their own generator, seeded, so a seed
  rolls the same way each time.
- **The time rocker is a global envelope.**
  - Slower: the arp's notes and the comping swell in (up to 1.5 s), sustain (to 75 %) and ring
    out (up to 5 s). The arp plays every 2nd, 4th or 8th step, the drone swells on every chord
    and glides slowly, the drums thin to the beat, and the room grows.
  - Faster: millisecond attacks and shorter notes. The arp loops its last 5 to 16 notes, and
    each pass plays fewer of them afresh the faster and calmer it is (10 % at ×8 and at a
    harbor). Odd loop lengths drift against the drums' bar.
- **T1–T4:**
  - T1 holds the loop exactly;
  - T2 rolls the motion again without moving;
  - T3 locks the harmony (hits still roll);
  - T4 drops the groove (drums, bass line, comping). Tapped again, the groove comes back on the
    next bar, after a fill.

  Shift with T1–T4 mutes the drone, the lead, the bass or the groove. v2's kick and freeze are
  a setting away.
- **A peak limiter** in front of the soft clip, so no harbor clips at any time setting.

**The sound** is the page's own synth (`web/ll_synth.c`), float-only C with no libm like the
engine, and not the device's voices. Each harbor has a row in a sound table (`LS_SOUND`, 68
columns), and the engine's harbor weights (`out.wt`) blend those rows. Every fader therefore
moves every column:

- **drone:** sine, triangle, saw and square stacks; a sub; triad, seventh or ninth chords;
  swells on each chord change; tremolo; chorus;
- **lead:** sine, triangle, saw, square, a Rhodes (Glag's FM 1:1 with its bark), vibes (sine and
  4th harmonic, motor tremolo) and a soft bell. It sits an octave or two below v1's bells;
- **bass:** the four waves and a double bass (octave, twelfth and the finger's thump, after
  Glag's upright);
- **groove:** drums on the engine's new grid events (`LL_EV_STEP`), after Glag's Lite Kit
  (kick, snare, clap, hats, rim, tom) plus a ride and brushes. Eight 16-step grooves are
  blended: four on the floor, city pop, jazz, doom (after Bohren), break, dub, glitch and a
  heartbeat. Each groove has a bass line (disco octaves, root-octave, walking, held roots) and
  Rhodes comping (a rolled 3rd-7th-9th without the root);
- **space:** a ping-pong delay timed in grid steps, a reverb with size and pre-delay, tape wow,
  lo-fi, drive and Glag's glue compressor;
- **v4:** a tenor sax, a trumpet, a tuba, horn comping, three more grooves (Glag's Brushes, its
  city pop D and the lesnoto's 7/8), and Glag's Chebyshev, fuzz and XOR.

Which hits fall where is a hash of the step number and the seed, so a seed plays the same
every time.

**The patch code** is a line such as
`LL4 seed=3a73db44 f=100,100,100,100 harbor=15 key=Db mode=ionian src=riemann shape=fold gap=ball spread=brief@60 loop=5 rolls=2 lock=off harmony=key latch=16 roll=on shapes=on time=4 lambda=wild dyads=on shared=off grid=on phrases=on chords=glag vol=70 t1=0,0,8,3,1,1,4,3,13,13,3,0,0,52,0,0,0,1000,1,82,1,0,0`.
It holds the seed, the fader positions and every setting. It also holds what is playing when it
is copied: the latched harbor, the harmony, the motion of the last roll and how many rolls
there were, so later rolls also come out the same. Each saved scene is a `t1=` to `t4=` word:
held, locked, loop length, source, shape, gap, family, mode, harbor, harmony, spread, the two
progressions, key, the four faders ×1000, time, threshold %, rolls, mutes (bits) and drop. The
page can copy it, load it back (starting again from the seed, at that state, with its scenes),
and save it to a list with a note. v3's `LL3` and v2's `LL2` codes still load, without v4's
grid, phrases and chords. `ll_render -code "LL4 ..."` renders the same patch on a computer
(without pressing the scenes).

**What the engine gained for it:**

- `ll_midi()`;
- two harbor columns: `swing`, and `chord`, seconds per chord;
- `LL_EV_STEP`;
- `out.wt` and `out.harbor`;
- `cfg.harbor_modes`, on in the page and off by default. With it, the harbor sets the scale
  family and mode (`LL_HARBOR_FAMILY`, `LL_HARBOR_MODE`), the key at 2 (`LL_HARBOR_KEY`) and a
  chord progression (`LL_HARBOR_PROG`), and chords move on the bar. Examples: city pop's
  IV-V-iii-vi for the sequencer, i-bVI-iv-v for fog;
- for v4, off by default: `cfg.grid_lock`, `cfg.phrasing` and `cfg.gchords`; `LL_EV_SCENE` and
  the flags `LL_EVF_PHRASE` and `LL_EVF_ORN`; the scenes (`ll_scene_save()`, `_go()`,
  `_home()`, `_clear()`, `_get()`, `_put()`) and `ll_time_set()`; Glag's progressions
  (`LL_PROG_*`), song forms and glue (`LL_GLUE_*`), and the chord, song and scene fields of
  `ll_out`. Scenes work whatever the settings; nothing else changes with these off;
- for v3, also off by default: `cfg.family`, `cfg.latch_s` (the hold), `cfg.roll` and
  `cfg.time_shapes`; `LL_EV_LATCH`; `ll_hold()`, `ll_reroll()`, `ll_lock()`, `ll_spread_set()`,
  `ll_latch_to()`, `ll_retune()` and `ll_rolls_set()`; and a loop of the last 16 arp ticks that
  replays relative to the chord. With these off, the engine plays as before, and the checklist
  results below are unchanged.

```bash
sh firmware/living_lfo/web/build.sh
```

This writes `web/build/living-lfo.html` and needs clang with the wasm32 target and wasm-ld.
Serve the page over http to use it. Opened as a `file://` page, Chromium refuses the audio
worklet and the page falls back to the older ScriptProcessor, which can stutter.

`web/build/ll_render -harbors` renders every harbor on the computer and prints its peak, RMS
level and groove hits a second, to check the balance without a browser. `-times` does the same
at the slowest, normal and fastest time settings, `-ts X` sets the time scale, and `-o out.wav`
writes one render to a file. At the harbors, v3's levels run from -37 dB RMS (room tone, near
silence by design) to -12 dB (fog at the slowest time, every note swelling and sustained). There
is no clipping and no NaN at any harbor or time setting.

## Running

```bash
sh firmware/living_lfo/host/run_tests.sh
```

This needs a C compiler. The M4F cycle count also needs `arm-none-eabi-gcc` and the Python
modules `unicorn` and `capstone`; without them that step is skipped.

The simulator is built into `firmware/living_lfo/host/build/`:

```bash
firmware/living_lfo/host/build/ll_sim -t 120 -f 0.5,0.5,0.5,0.5
```

```bash
firmware/living_lfo/host/build/ll_sim -t 600 -walk 20 -src zeta -csv /tmp/ll.csv -q
```

Options:

- `-f F1,F2,F3,F4` sets raw fader positions (0..1).
- `-walk S` wanders to a new fader target every S seconds.
- `-src logistic|sine|riemann|zeta`, `-shape sine|quad|cheb2|cheb3|fold` and
  `-gap logistic|zeta|ball|cross` choose the source, modulator shape and gap generator.
- `-seed N`, `-p EVERY_S` (parameter-line interval), `-q` (no event lines), `-csv FILE`.

To regenerate the zeta table:

```bash
python3 firmware/living_lfo/tools/gen_zeta.py
```

## Checklist results

All six tests pass. The run takes a few seconds.

1. **F2 held.** λ 2.95 gives one fixed note. λ 3.20, 3.50 and 3.555 give 2-, 4- and 8-step
   patterns. λ 3.70 and 3.99 are chaotic. λ 3.835 gives a clean 3-step pattern. All of these
   hold with the deliberate fader jitter on and off. With jitter on, a few notes of the 4- and
   8-step patterns are off (4 of 48 and 2 of 48).

   The 3-step window is λ 3.8284–3.8415. That is F2 raw 0.6476–0.6540, which is **0.64 % of
   fader travel**. It is findable on the device, but only just.
2. **No immediate repeats in open water.** There were 0 repeats for each of the four sources
   (411–517 notes each; the no-repeat nudge fired 3–23 times). There were also 0 repeated dyad
   intervals. At the rails, repeats are allowed: raindrops played 247 notes with 239 repeats.
3. **Corners and the middle.** All 16 corners give the harbor row bit for bit, reached by two
   different journeys, and every chaos term is exactly 0 there. With the middle held for 15
   minutes (90,000 ticks), no parameter vector repeated. A 10⁻⁴ nudge grows to 0.46 of a
   parameter's range in open water but stays at 7.5·10⁻⁵ in a harbor. Fader memory makes the
   same position sound different depending on the way it was reached (1.2 apart after 5 s),
   and the difference fades over minutes.
4. **Spread.** With 1 fader up, every note goes to one voice. With 4 up, every note is a
   four-voice unison and the stagger is 0 ms. Just past the threshold the stagger is 1.3 ms.
   With 2 or 3 up, the notes go round-robin with no same-voice repeats, and with some
   reverses and skips. The threshold is configurable; at 0.5, everything goes to unison.
5. **Zeta.** Notes per second by |ζ|: 0.00 under 0.1, 0.19 at 0.1–0.35, 1.74 at 0.35–1, and
   1.87 above 1. All 70 zeros crossed went silent around the zero and had notes again within
   10 s.
6. **Cost and timing.** On the M4F model at 64 MHz, the engine costs:

   | Scenario | Average cycles | Worst cycles (µs) | CPU at 100 Hz | ×1.4 (Glag's model-to-device ratio) |
   |---|---|---|---|---|
   | One voice | 7,015 | 9,475 (148) | 1.10 % | 1.5 % |
   | Unison | 5,630 | 10,934 (171) | 0.88 % | 1.2 % |
   | Open water | 8,592 | 11,108 (174) | 1.34 % | 1.9 % |
   | Open water, zeta + fold | 8,800 | 12,446 (194) | 1.38 % | 1.9 % |
   | v4: full bloom, its song form | 6,154 | 13,872 (217) | 0.96 % | 1.3 % |
   | v4: Lesnoto brass | 5,987 | 10,224 (160) | 0.94 % | 1.3 % |
   | v4: open water, fading to a scene and back | 8,552 | 19,786 (309) | 1.34 % | 1.9 % |

   (Measured as of v4; Phase 0's first figures were about 15 % lower.) The worst tick, 309 µs,
   is the one where a scene's state takes over. Flash is 44 KB with the 16 KB zeta table; RAM
   is 7.3 KB, most of it the four scenes and their loops. The real cost is the sound: see
   below.

   **Timing:** every event carries a fractional position within its tick. If events fire
   whenever the 100 Hz tick runs, they are up to 10 ms late (5 ms on average; 9.5 ms for
   unison on a 4 Hz grid). If they are placed by that fraction in Glag's 1 ms sub-blocks, they
   are within 1 ms. The brief's "tens of ms" of main-loop jitter doesn't apply on Glag. No
   events were dropped; the most in one tick was 5.

## What I decided where the brief was open

These choices are all in the config block and easy to change.

- **The harbor table has 11 columns, not 8.** I added `noise`, `sweep` and `decay`, because
  wind (filtered noise), tide (sweep over minutes) and the drone/legato/staccato distinction
  can't be told apart without them.
  For the emulator's v2 two more followed, `swing` and `chord` (seconds per chord).
- **v3's keys sit between A2 and G♯3.** Each harbor's key root is placed there (D is 50, the
  brief's D3), so the voices keep their registers in every key.
- **Crackle is Poisson, not a modulator.** That lets Geiger (0011) and embers (0001)
  crackle at a corner, where wildness is 0.
- **With the default λ (2.9 + 1.09·w₂), every harbor's arp sits on a fixed point.** That
  makes raindrops and sequencer one repeated note. This is what the brief's maths does, but
  "sequencer" probably wants a pattern. The `lambda_mode` option (λ = 2.9 + 1.09·F2) makes
  every F2-up harbor chaotic instead. A pattern at a corner would need λ to land in a periodic
  window there.
- **Spread with 0 faders up isn't specified.** I chose round-robin over all four voices.
  "One up = the bass" means raindrops (only F2 up) plays on the bass voice.
- **The bouncing ball also resets** when its gap shrinks to a floor, not only on a button press.
- **Zeta t comes from F2's jitter-free position.** Jitter × 190 made t wobble across zeros.
  The thinning also has a floor (silent under |ζ| = 0.2), because otherwise it never quite
  reached zero.
- **The deliberate jitter is made by the engine.** Both Glag's fader conditioning (a 0.4 %
  hold-still deadband) and Adafruit's (384 counts) remove the hardware's own jitter. The
  engine's jitter is seeded, scales with wildness, and is zero at the rails.

## The CPU budget on the device, estimated from Glag's

Glag's README counts cost in model points (per cent of the M4F model at 64 MHz); the device
runs 1.25–1.65× the model, typically 1.3–1.4×. Shuffle keeps Glag to 68 points, about 88 % of
the device, with a load governor behind it. Its space and output chain alone is 49.5 points
(Hall; Chamber is 7 less), so **a Glag sound has about 18 points for voices on Hall and 25 on
Chamber.** The engine above is 1–1.4 points with v4 on.

The page's synth is not Glag's DSP and has not run on the nRF52840, so the table maps each
harbor's layers onto Glag's nearest voices: Pad 5, Arp 4, Rhodes as Pad/Harp 5, Bells 4.5,
Super 11 for stacked saws, Bass 3, Kit 14.5 (spikes 29), hiss 5, distortion 6, compressor 1.
The sax and trumpet (saw, pulse, breath and a filter per voice) are guessed at 6, the brushes
and the tapan at half a Kit. These are estimates by analogy, not measurements.

| Harbors | Voices (points) | On Chamber | On Hall | Device (×1.3–1.4, Chamber) |
|---|---|---|---|---|
| room tone, wind, raindrops, glass, aurora, tide, submerged, dripping | 8–16 | 51–59 | 58–66 | 66–83 % |
| Geiger, monolith, sequencer, off-world | 19–26 | 62–69 | 69–76 | 80–96 % |
| embers | sax 6, Rhodes 4, upright 3, brushes 7, hats 2: 22 | 65 | 72 | 84–91 % |
| fog | embers + a horn pad 5: 27 | 70 | 77 | 91–98 % |
| Lesnoto brass | trumpet 6, sax 6, tuba 3, horns 5, tapan 7, Chebyshev 3: 30 | 73 | 80 | 95–102 % |
| full bloom | Kit 14.5, Rhodes 5, bass 3, comping 4, drone 5, Chebyshev 3, glue 1: 36 | 78 | 85 | 101–109 % |

What it means for the device stages:

- **Chamber, not Hall,** for everything but aurora, off-world and tide, whose huge rooms are the
  point (they are light on voices).
- **The busy harbors need Glag's cuts:** no drone under a full kit (−5), one comping instrument,
  not two (−4 to −5), the Chebyshev on the lead only, and Glag's song-mode and arp savings
  (−4, −2). That brings full bloom and Lesnoto to about 65–68 points. The kit's spikes to 29
  points lean on the governor, as Glag's do.
- **Blends are the real worst case.** Between harbors every layer of every nearby harbor is
  on at once, so a blend of full bloom, Lesnoto and embers would ask for 45 points of voices.
  The device needs a rule the page doesn't: a layer under about 5 % of the blend is not
  rendered, and over budget the least-weighted layer goes first, as Glag gives up two voices
  when its distortion is on.
- **Shapers:** Glag's distortion block is 6 points on the whole mix. Ours sit on single layers
  (the Chebyshev on the lead and comping, fuzz on the bass, XOR on the kit), which should cost
  less, but follow Glag's rule: while one is on, two voices fewer.

## Glag's glue and distortions, and where they sit here

**Glue.** Glag glues at several levels, and v4 has one of each:

| Glag | Here |
|---|---|
| A song's glue sections: World II's letters (drums, bass, kime, wash, rit, ...; stop time by default), Lesnoto's "DBSKR", city pop's 18 kinds; never the same twice running | full bloom ("HWUKFRD": vamp, wash, dub, kime, filter, rit, drums) and Lesnoto brass ("DBSKR") draw theirs the same way |
| Fills and crashes into sections; drums out and back on the bar | a tom fill on a section's last chord, a crash on the next; T4's drop and fill |
| Holding a key across a gesture | the 16 s harbor latch; a scene holds the harmony while it sounds |
| Moving between states | the scene fade, its harmony switching halfway on a grid step |
| The master glue compressor GW_COMP (10 ms in, 250 ms out, −10 to −22 dBFS, 1.5–6:1, 6 dB soft knee, a quarter made up, ~1 point) | the same compressor on the mix, its amount a column per harbor (full bloom 0.5) |

**Distortions.** Glag has four, placed before the effects (the mix and sends), after them, on
the reverb only, or on the drums only:

| Glag's | Placed here | Where it plays |
|---|---|---|
| Chebyshev (T2 + T3, an exciter normalised by level) | lead and comping, before the effects, with a DC tracker so T2 doesn't thump | Lesnoto brass 0.4, full bloom 0.25 |
| Overdrive v/(1+\|v\|) | the mix drive, after the effects | monolith, Geiger, wherever `drive` is up |
| Fuzz (a biased clip) | the bass | monolith 0.45, Geiger 0.3 |
| XOR (11 → 5 bits, XORed with the last sample) | the kit only | Geiger 0.55 |

Not used yet: Glag's distortion on the reverb only, a dirty tail under clean notes, which would
suit off-world or aurora.

## Conflicts with how Glag runs

1. **CircuitPython vs Glag.** Glag is Zephyr C. CircuitPython 11's SP-1 build is a full image
   in the same app slot, so the two can't coexist. Trying the brief as written means
   reflashing away from Glag, then back with T1+T4. CircuitPython keeps TE's bootloader, so
   going back is possible.

   **Do not run Adafruit's `format_emmc.py`.** It erases the eMMC, which Glag plans to use
   for saves.
2. **•• as shift vs power-off.** CircuitPython's supervisor powers off when •• is held 3 s,
   even when user code owns the pin, and it doesn't suppress this when •• is being used as
   shift. A long shift-hold would turn the device off. Glag already handles this: using shift
   cancels the power-off.
3. **No 22 kHz.** Adafruit's CS42L42 driver only sets up 32, 48 and 64 kHz from the nRF's I2S,
   and Glag runs at a fixed 48 kHz (voices at 24 kHz internally). The brief's 22–48 kHz setting isn't
   possible.
4. **Button presses sag the faders.** BTN_COM powers both ladders and all four faders, so any
   ladder press shifts every fader reading. A kick tap would jolt all four faders, which is
   enough to knock F2 out of the 0.64 % period-3 window. Wakes, which Glag is built on, drops
   fader samples while a ladder is pressed; the Adafruit demo code doesn't.
5. **The control map collides with Glag's.**

   | Control | Glag | Brief |
   |---|---|---|
   | F1–F4 on Home | tempo, delay, reverb, filter | Body, Notes, Brightness, Space |
   | T1–T4 | channel pages | kick |
   | •• + T | next voice | freeze |
   | PLAY | grow/rest (held: Playworld) | start/stop |
   | FFWD/RWD | freeze and slow-down | time scale |

   The Living LFO needs its own mode with its own button map; it can't share Home. Glag
   already has an arp (Playworld T2) and a rain texture (T4) that overlap with some harbors.
6. **The filter.** The LP → BP → HP morph suggests a state-variable filter. Glag's DJ filter
   has no band-pass.
7. **LED order.** The play-row order in this repo's `src/stemplayer_pins.h` (TimK's) differs
   from the order Wakes verified on hardware. I've taken the brief's "4 white side LEDs" to
   be that play row (`led_side`).

## Device stages, mapped onto Glag

The brief's stages, in order, stopping after each one:

1. **Faders and LEDs.**
   - Add a build option next to Glag's `cputest.conf`/`noirtest.conf`: a `livingtest.conf`
     that sets a Kconfig switch.
   - Use Glag's drivers (`sp1_controls`, `sp1_audio`) and its fader conditioning with
     ladder-sag rejection.
   - Call `ll_tick()` at 100 Hz from the control thread.
   - Show `led_track` and `led_side` on the LEDs, and print events to the console.
2. **One voice with a filter.** A sine/saw voice plus a state-variable filter (LP/BP/HP morph)
   in Glag's 24 kHz voice path. Place events by `frac` in the 1 ms sub-blocks.
3. **Logistic arp:** check the period windows by ear.
4. **Harbor blend:** body, pad detune, reverb send.
5. **Spread:** four voices and unison. This is the worst case to measure against Glag's 88 %
   load governor.
6. **Sources:** sine, Riemann and zeta, plus shift + rocker to cycle them.

Later, if it earns a place, it could become a Glag mode instead of a separate build.
