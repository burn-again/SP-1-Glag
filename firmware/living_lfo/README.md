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
| `host/ll_test.c` | The brief's checklist, tests 1–6, then the melody writer (7) and the visits and deals (8, v14). Exits 1 on any failure. `ll_test N` runs one test. |
| `host/ll_sim.c` | A command-line simulator that prints events and parameter lines, or writes a CSV. |
| `host/cpu/` | Cycle count on a Cortex-M4F model (Unicorn + Capstone, Glag-style instruction weights): the engine (`ll_harness.c`) and, from v12b, the page's Glag voices (`gv_harness.c`). |
| `host/score_checks.py` | v18: the score review's eleven checks on `ll_render -score` runs (`python3 host/score_checks.py runs/*.ndjson`); the score sheet shows them for the five reviewed harbors. |
| `host/run_tests.sh` | Builds everything, runs the checklist, shows a minute of open water, and runs the cycle count when it can. |
| `glag/` | Glag's engine, vendored from the Lesnoto Brass remake kit (MIT, its `LICENSE`), for harbor 0001. One change: `gl_ext_tk`, a factor on its clock, so the page can slow the tempo below Glag's 20 BPM floor without changing pitch. |
| `device/` | v23: the SP-1 firmware. Glag's device app with `app/src/ll_dev.c` in place of its controls, the image in `release/living-lfo-sp1.bin`, and how to build and flash it (`device/README.md`). |
| `web/` | The browser emulator: `ll_glag.c` (harbor 0001: the Glag engine's loop, tempo and wildness), `ll_wasm.c` (glue), `ll_synth.c` (the page's synth and its per-harbor sound table), `emulator.html`, `build.sh`, and `ll_render.c` (the same sound rendered to WAV on a computer, from a patch code if given). The melody study page: `study.html` and `build_study.sh` (from `ll_render -study`). |

## Hearing it: the browser emulator

`web/` builds one page that runs the engine as WebAssembly. It has four faders, the track
buttons, ••, PLAY, rocker and volume, the LEDs, a clickable map of the 16 harbors, live
parameter bars and a scrolling piano roll. Events start at their exact sample (tick + frac), as
Glag's 1 ms sub-blocks would place them.

This is **v18**. v1 (one sketch sound for every harbor) is commit `4b9a3b8`, v2 (a sound per
harbor) is commit `af5ff5b`, v3 (harbors that hold their key, the time envelope, T1–T4 roles)
is commit `507afec`, v4 (scenes, the steady grid, Glag's chords, Lesnoto brass) is commit
`1f71f06`, v5 (the melody writer, MIDI from the page) is commit `bca81e9`, v6 (Glag's
voices, crackles on the beat, full bloom's worlds) is commit `7ea3dcb`, v7 (the noir at
Glag's pace, no pops on transitions) is commit `0b90bd5`, v8 (the noir that waits, Geiger's
tiers, dripping's dub) is commit `41674d9`, v9 (Geiger's own kit, wind on its chords, full
bloom's glue) is commit `2ef9fa6`, v10 (glue for every change of pace, open line endings,
monolith without repeats) is commit `2c700cd`, and v11 (eight of Glag's voices, umbrella as
wistful city pop, turns every fourth bar) is commit `6b63064`, and v12 (Glag's voices as Glag
runs them) is commit `9f2b5ab`, and v12b (the slow sequencer's clicks, Glag's sine table, kit
rotation in Geiger and the sequencer) is commit `e1f4b00`, and v13 (umbrella after Nyman, the slow sequencer's phasing on the
chords) is commit `02bbb8b`, and v14 (each visit a piece, the melody review's lessons) is commit
`ccee88b`, and v15 (the ornament lane, the Berlin School, the dubbier dripping) is commit
`25e8775`, and v16 (softer endings, rain, three Berlin voices, steppers, tide in F# minor) is commit
`4bbe717`, and v17 (dripping's siren quieter, wind without droplets, umbrella's sweeps, the score
sheet) is commit `ad9b92b`, and v18 (the score review's rules for embers, fog, lamplight, monolith and
submerged; glass capped; dripping an octave down) is commit `03407ff`. All nineteen pages are still up
on their own for comparison.

**The melody study page** (`web/study.html`, built by `web/build_study.sh` into
`build/living-lfo-study.html`). It plays each harbor's melody and bass over its chords and
labels every note. `ll_render -t 240 -study FILE` writes what it plays: one visit a harbor at
×1, seed 1, the faders on the corner, in four rounds of the arc (v14: home, a little bolder,
bolder, boldest; an entry each, its times from the round's start), every note as the synth starts it (through
`ls_note_hook`, null in the page), each tagged by where it came from:
- the melody writer's notes, with its part (motif, motif again, answer), its long tone's role
  and the motif's steps;
- the comping's answers, the arp's voices, the bass, a part played on the grid (umbrella's
  harpsichord), and a counter-line played between the steps (the phasing, the ribbon's and
  the flute's answers, the twinkles);
- every chord with the key, the mode and the scale.
The page draws them on a roll, plays them with a small WebAudio band (chords as a soft pad),
and lets you flag a phrase with a note and copy the flags. Since v14 a copied flag carries
what the melody review (given with the v14 request) found missing: each note's name and
octave, length in steps and loudness, the bass under the phrase, the comping's answers in
the two bars after it, the step and bar in milliseconds, and each chord's length in bars.

**What v23 changes** (a firmware image for the SP-1: `device/release/living-lfo-sp1.bin`; see
`device/README.md` for flashing, controls, every cut and the measurements). Nothing here has been listened to or run
on a device. The full page sounds as v22. The lean page drops the crackles (and the crackles' hats) in the harbors
where Glag's kit plays: Lesnoto, Geiger, dripping, monolith, fog, lamplight, the sequencer and full bloom. The
device build alone also does these things:

- Glag's reverb is always Chamber, with no reverse swells. This changes Lesnoto's room from its Hall.
- Glag's lean reverb and lean kit are always on.
- Glag plays at most 12 notes at once.
- Glag's control runs every 4th block.
- The synth's textures (wind, rain, hammer, siren, crackles) drop out while the audio thread is over 90% busy.
- RAM is trimmed: 4 synth note slots, which never sound in this build; half the stutter memory; a 4 KB boot log.

Two changes cost CPU but not sound, in every build: the sound table is blended only over harbors with weight
(the same sums), and the synth skips its drone, note filters and reverb setup while Glag plays the notes.
Measured in the emulator (% of the CPU, a floor; hardware ran 1.25-1.65× the model where Glag calibrated it, on Plaits), average and worst
10 ms:

| Harbor | Normal | Textures shed |
|---|---|---|
| room tone | 99.5 / 115 | 64 / 65 |
| Lesnoto | 78 / 84 | (not shed) |
| fog | 111 / 123 | 75 / 80 |
| full bloom | 116 / 125 | 92 / 101 |

The test build's prelude cut (`host/cpu/gv_prelude.sh`) had been broken since v22; it is fixed.

**What v22 changes** (the lean build; the full page sounds as v21). Not listened to, not
swept: built, four harbors rendered once for level, five measured for CPU.
- Free cuts: the synth is not rendered at all while 0001 holds it silent; 0001's gain in float,
  not double; the crackle, kit and note-slot loops skipped when nothing in them sounds (both
  builds); the mutes and weave glided once a millisecond (both builds); away from 0001, 0001's
  stutter ring is not written and the synth's drive, lo-fi, leveler and glue are skipped.
- Glag's voices: away from 0001 every harbor's notes go to Glag's four channels by MIDI
  (`gl_midi_note`, `gl_midi_keep`), each harbor its own patch (`LGV` in `ll_synth.c`): channel 0
  the bass, 1 the chords (the drone's root, fifth and third held, and the comping), 2 the melody
  and its answers, 3 a kit (Lite Kit, Brushes or the Kit) or the arp and other lines. Near 0001
  (its weight over a half) Lesnoto plays alone; past it the harbor's patch and voices.
- The lean synth runs at 24 kHz, Glag's rate, straight into its mix; it now plays only the
  textures: wind, rain, crackles and hats, the hammer, the siren.
- CPU on the model (% of 64 MHz; budget about 68): room tone 133, Geiger 162, umbrella 142,
  fog 156, submerged 146, full bloom 149, before the last two skips (about 15 less); was 366 to 746.
  What is left: Glag itself 50 to 60, the synth's millisecond control 16 (still steering voices it
  no longer plays), its textures 10 to 30, the engine's control 5.
- Levels at ×1 against v21 lean: room tone +15 dB, wind +11, umbrella +4, fog −11, full bloom −2.

**What v21 changes.** No harbor's sound changes unless you ask for it with the editor.
- The piano roll's key names what plays each lane: for each part (the arp's four voices, the
  melody, the answers, the bass, the comping, anything else), the instrument that started most
  of its notes over the last few seconds, and a second one with its share when there is one
  ("low voice: Rhodes 70% + vibes 30%"). It names each note's own voice. The pad and drone, the
  drums, the layers stacked inside one note (submerged's pluck and koto) and Glag's own
  instruments at 0001 are not named.
- The part editor, under the key: click a lane in the key (or pick a part) and set its level
  (−24 to +12 dB), its cutoff (a one-pole low-pass, 100 = open) and one envelope knob (left:
  shorter attack, decay and release and less sustain; right: longer attack, decay and release). It
  applies to the harbor latched now and plays at once, blended by the harbor weights as you move
  between corners. Settings are kept in the browser. Each set part writes a line,
  `LLPART harbor=1101 (submerged) part=melody (sine (the glow)) level=-6dB cutoff=open
  envelope=unchanged`; copy them and send them to have the change made in the harbor's sound.
  The envelope knob does not reach Glag's own instruments at 0001.
- Memory cuts for the device (lean build only; the full build is sample-identical to v20):
  the synth reads Glag's sine table instead of its own copy (16 KB); the synth's stutter is kept
  at 24 kHz, each pair of samples averaged, its length unchanged (16 KB); 0001's stutter memory
  is 85 ms (16 KB), which shortens a slice only when a pulse is longer than 0.65 s; the unused
  reverb diffusers in the lean build are gone (4 KB); a device build (`LL_DEVICE`) drops the
  page's groove log (5 KB); Glag's outer-album wave table can be summed at each read instead of
  stored (`GL_NO_XP_RAM`, 16 KB, the same values; Lesnoto does not use it). Lean levels after the
  cuts, all 16 harbors, 40 s at ×1, seed 1: every median within 0.1 dB of the lean build before.

**What v20 changes.** T1-T4 hold four presets (wind in E, glass in F, tide in F# at ×4,
monolith in D♭ phrygian dominant): a tap on an empty scene loads its preset, keeping the scenes
saved; a 5 s hold still saves a scene over it.
- Lesnoto Brass (0001): no distortion at ×1.41 and ×2 (the Chebyshev on the tails crackled like
  vinyl); no head repeats or XOR crush. The stutters moved to the start of the chain: a hook in
  Glag's engine (`gl_ext_pre`, 24 kHz, every 1 ms) repeats the dry instruments and their echo and
  reverb sends, before the distortion, the filter and the effects, with 2 ms crossfades at the way
  in, at every turn and at the way out. Not tested or measured, as asked.
- Dripping (0101): the bass softer and rounder, a soft saturation in place of the fuzz; each
  hit's level, attack (8 to 58 ms), brightness and drive drawn afresh.
- Lamplight (1100): the flute an octave lower, C4 to D5.
- Fog (1001): the sax blooms and sinks toward 65 % over a note; no note longer than a bar and a
  half; a note of three quarters of a bar or more moves a scale step (a whole or a half tone) at
  its middle, up if the line came up, down if it came down, re-tongued with a small dip.
- Tide (1010): thicker, after off-world: fuller saws over a stronger sub, slow swells, the
  cutoff darker, a held low bass, a bigger room, more echo, a touch of the exciter. At ×1 its
  median went from −20.9 to −16.7 dBFS (off-world −12.9); dripping from −14.7 to −18.0.
- The score sheet is no longer built.

**The lean build** (`LL_LEAN`, `build/living-lfo-lean.html`, `build/ll_render_lean`): the device's
shape, on a page to judge by ear before anything is flashed. Every harbor plays through Glag's
own echo, reverb, compressor and soft clip, as Glag's device build does: each millisecond, inside
Glag's render (the `gl_ext_pre` hook, before its distortion and effects), the synth's 48 samples
go through a [1 2 1]/4 low-pass and every other one into Glag's 24 kHz dry pair and its echo and
reverb sends. Each harbor sets Glag's echo and reverb amounts, its tempo (so the echo locks to the
harbor's beat) and the echo's length in Glag's divisions. Away from 0001, Glag's notes rest and its
room rings on. The synth's own echo (512 KB), reverb (98 KB), pre-delay, chorus and wow are gone;
its stutter is 16-bit and 0.17 s (was a second, 384 KB).
- Levels, 40 s at ×1, seed 1, median dBFS, full → lean: most harbors within 1 dB; room tone
  −35.7 → −32.8, glass −29.0 → −26.5, tide −16.7 → −14.7, the sequencer −15.3 → −17.6, aurora
  −34.1 → −41.0 (quieter: not yet matched). The full build is sample-identical to v20.
- RAM: see the device section below (v21's cuts bring it to about 235 KB plus Zephyr).

**The device: not built yet.** The SP-1 is an nRF52840 (64 MHz Cortex-M4F, 256 KB RAM, 892 KB
for the app) running Zephyr; Glag runs on it (its device build: about 189 KB of RAM with Zephyr,
voices at 24 kHz). Wakes (MIT) and the tape looper (MIT) are working audio firmwares to compare.
Measured with arm-none-eabi-gcc 13.2 (`-mcpu=cortex-m4 -mthumb -mfloat-abi=hard
-mfpu=fpv4-sp-d16 -O2`), static RAM (bss + data) of the device configuration (Glag with
`GL_DEMO_PIECES GL_NO_HAZE_RAM GL_NO_REVERSE_RAM GL_NO_XP_RAM`, the synth with `LL_LEAN
LL_DEVICE`):

| part | before v21 | v21 |
|---|---|---|
| Glag (with piece 185) | 194.2 KB | 177.8 KB |
| the synth | 81.5 KB | 39.7 KB |
| 0001's glue and stutter | 33.9 KB | 17.5 KB |
| the control engine | 0 | 0 (its state, 6.9 KB, is the caller's: see below) |
| total | 309.6 KB | 235.0 KB |

v21b: these were the objects alone. Linked, with the engine's state and audio buffers, the image
measures 242.0 KB plus 3.1 KB of stack, about 4 KB over the chip with Zephyr; and the CPU, now
measured, is 3.5 to 11 times the SP-1. Every piece's RAM and CPU, and the cuts in order:
[DEVICE_BUDGET.md](DEVICE_BUDGET.md).

Glag's device build spends about 21 KB beyond its engine (Zephyr, the stacks, the audio
buffers: 189 KB less its engine's 168 KB), which puts this at about 256 KB: at the limit, with no
margin. Further cuts that would change the sound a little: the synth's stutter at 85 ms (8 KB);
0001's stutter keeping its two sends as one (4 KB); fewer synth voices (848 bytes each, 16 now).
The rest is Glag's own: its tape (64 KB), its voices (35 KB) and its reverb (32 KB).

**What v19 changes.** Embers is gone. Harbor 0001 is Lesnoto Brass, played by Glag's own
engine (`glag/`), not by the Living LFO engine: piece 185 on seed 4258188276, the Rhythms
version (7/8 as 3+2+2, G harmonic minor, 75 BPM), set up exactly as the remake kit's
`render.js` does (the same calls, volume 0.8, the 0.5 dB gain faded in over 0.05 s). The kit's
own render (`sh build.sh`, then `node tools/render.js glag_lab.wasm rhythms 4258188276
out.wav`) came out at 181.9 s, peak −11.3 dBFS, RMS −25.9 dB. After the piece's 128 cycles
(179.4 s; the kit's 2.5 s fade is not used) it starts again from the same seed with the echo
and reverb still ringing, so the loop has no seam and plays the same notes again.
- ÷2 to ÷8 slow its tempo (37.5 BPM at ÷2, 9.4 at ÷8), through Glag's tempo control and,
  below its 20 BPM floor, a factor on its clock: the pitch does not drop.
- From ×1.41 up it grows wild, more so toward ×8 (log2 of the time over 3): the echo and
  reverb grow, a low-pass closes (wandering over 17 s), echo throws are held for 3 or 7
  pulses, the last half, quarter or eighth of a pulse is repeated 2 to 6 times, the head
  repeats, and at ×8 a cycle is now and then bit-crushed. Distortion: Chebyshev on the tails
  first, then overdrive, then fuzz on the instruments; coming back down from wild, overdrive
  in place of the Chebyshev (on a full reverb it burst to −7.6 dBFS). The level is trimmed back
  by up to 7.5 dB so it stays near ×1's.
- Faders blend it with the other harbors' sound as before; away from 0001 for over 30 s, it
  starts again from the top on return. The table blend leaves embers' sound out, so the open
  water near 0001 sounds different from v18.
- The piano roll and the MIDI file still show the Living LFO engine's notes at 0001, not
  Glag's.

**What v18 changes** (asked for with the score review, `living-lfo-score-review.md`). Its
rules, fixes and checks went only to the harbors named for them: embers (0001), fog (1001),
lamplight (1100), monolith (1000) and submerged (1101). Not to umbrella, full bloom, the
sequencer, dripping's review items or aurora, which wait for a say-so.
- **One progression per section, whatever the seed** (rule 1): embers the Neapolitan (then
  doom), fog the line cliché (then the minor C), lamplight Lesnoto (then the minor B). The
  seed changes the performance, not the harmony; no key moves in any of the five.
- **No plain major triads in the noir** (rule 2): a major triad becomes a major seventh with a
  ninth; on the fifth, a dominant seventh with a flat ninth.
- **The leads in their ranges and over the bass** (rule 3): the tenor sax (embers, fog) back
  up in MIDI 46–65 (v15 had put embers' sax an octave down, and the page played fog's melody
  12 under the engine's notes; both undone, the darker filter kept); the muted trumpet
  (lamplight) 53–69. A phrase whose lowest note would come within 10 of the bass moves up an
  octave whole. The answers keep 8 over the bass. The grace notes the review read as "two notes
  at once" are 50 ms crushed notes before the main one: the lead was already one voice, and the
  score sheet now shows them as grace notes.
- **The bass, patient** (rules 4 and 6, embers, fog, lamplight): the root on a new chord 84 %
  of the time (else the third or fifth); on beat three the fifth, a chord tone stepping toward
  the next root, or the root; a note off the chord only on the last eighth before a change,
  0.9 of an eighth long (a semitone below 60 %); a note on every change. The roots kept at or
  under A2. Lamplight's "root and the major seventh below on beat three" cliché is gone; its
  patterns hold for two bars.
- **Rootless comping, by step** (rule 8): three of the chord's third, fifth (or sixth),
  seventh and ninth, in 53–76, each chord voiced nearest to the last, never the same voicing
  twice on one chord.
- **The melody's long tones** (rule 9): after its first note no note of a phrase is shorter
  than two eighths, a bar's breath between phrases at least, vibrato only on notes of three
  beats or more.
- **Notes a semitone over a chord tone** (check 8) step down to the chord tone in the noir's
  arps, answers, the lamplight flute's echoes and submerged's counter-line; in monolith and
  submerged only the long arp notes.
- **Monolith** (1000): the root on every new chord; its line's flat sixth and fourth moved to
  beat three, the downbeat a step up on the chord.
- **Submerged** (1101): a root on every new chord, also in its slow turns.

And from the same message, not the review:
- **Glass (0110), the high vibes capped**: any arp note over E5 (76) folds down an octave; if
  that lands on a note another voice struck in the last two steps, it takes the next chord
  tone below. Top note 89–94 before, 75 now; the median note unchanged.
- **Dripping (0101), an octave down and dubbier**: the bass C1 to A1 (MIDI 24–33, was 28–43),
  its fuzz up (0.12 to 0.22); the flute and breath lines an octave down (not under C2); the
  echo's high-pass riding between 120 and 550 Hz over 27 s; now and then (four in ten bars,
  at the bar's last beat) the tape spun 1.5× or 0.67× for half a bar.
- **Umbrella (0100) and monolith (1000), softer entrances**: an entrance leveler on these two
  only. When the last 0.1 s comes in more than 4 dB over the last 8 s's level (in decibels),
  0.7 of the excess comes off (9 dB at most) in 10 ms and goes back over 1.5 s, through a
  low-pass that darkens from 16 kHz toward 2.5 kHz as it works. Their loudest notes come in
  slower (up to 40 ms more attack) and darker: umbrella's sequencer by its filter's
  brightness (the downbeat at the top of its sweep), a long bass or lead note by its length,
  any note over 0.55 leant on. After a dropout (12 dB under the 6 s level) notes come in
  softer and open over a third of a second. Umbrella's lead notes under D3 are 3 dB an octave
  softer, as aurora's and submerged's are (most of its melody is there: 76 of 87 notes at
  ×1), and umbrella has +1.7 dB of make-up gain.

### v19, measured

Against v18 (`03407ff`). Nothing was listened to by ear.
- The page's Glag build (WebAssembly) against the kit's WAV: 0 differing samples over 176.9 s.
  The native build differs by at most 2 LSB (float rounding).
- The loop: 179.40 s a round; level continuous across the seam, its largest second difference
  0.029 against 0.024 elsewhere; round two plays the same 1820 notes at the same sample times.
- Harbor 0001 at ×1 through the page's synth: median −27.0 dBFS (0.4 s windows), p95 −23.7, peak
  −11.3 (v18's embers: median −24.8, peak −1.8). ×8: median −26.9, peaks under −12, its 3 to 8 kHz
  share 15 dB below ×1's. ÷4: median −28.3. No NaN at any time.
- Time changes mid-play (×1↔×8, ×1↔÷8, ×8→×2, ×4→×1.41, ×1.41→×4): the largest second difference
  in the ten seconds round the change is within 20 % of the steady sound's on the wilder side
  (the fuzz's edges are the largest, 0.10 to 0.12 at ×8); peaks −11.4 dBFS or lower, except ×2 itself, whose dirty tails
  reach −8.7.
- The other fifteen harbors at ÷4, ×1 and ×4: sample-identical to v18. Open water near 0001
  differs (the blend), elsewhere unchanged.
- Tests: all passed, 0 failed. Both pages load without errors.

### v18, measured

Against v17 (`ad9b92b`). Nothing was listened to by ear.

The review's checks (`host/score_checks.py`, six-minute runs at ×1 seeds 1 and 2, ÷4, ×4):

| Check | v17 | v18 |
|---|---|---|
| 1 same progressions, seeds 1 and 2 | embers, fog FAIL | all PASS |
| 2 plain major triads (noir) | – | none |
| 3 one key | – | one each |
| 4 lead range | embers 35–55, fog 32–53 FAIL; lamplight to 72 | embers 47–65, fog 46–65, lamplight 53–69 |
| 5 lead under bass + 10 | up to 19 a run | 0 |
| 6 two notes at once in the lead | 0 (grace notes) | 0 |
| 7 bass off the chord, long or not into a change | lamplight 86 of 86 | 0 (but one) |
| 8 semitone over a chord tone, 4/16 or more | – | none (but one) |
| 10 noir melody median, written | – | 4/16 at ×1 and ×4, 20–24/16 at ÷4 |
| 11 changes with no bass | monolith 8 of 22 and 16 of 44, submerged ÷4 5 of 5 | 0 |
| comping on the root (lamplight) | 63 of 63 | 0 |

The one exception: monolith ÷4 seed 1's last bass note (the flat sixth on beat three, with
the render's end before the next note). Bass root share at ×1 seed 1: lamplight 39 to 50 %
(its top figure, root and major seventh below, 74 to 13 %), monolith 29 to 68 %, embers 64 to
52 %, fog 93 to 71 %.

Entrances (240 s, seed 1; short-term = 0.4 s level; a rise is over the 3 s before it, a
section rise 1.5 s over the 10 s before):
- umbrella ÷4: biggest rise 15.4 to 12.0 dB, biggest section rise 11.5 to 8.4, peak −14.5 to
  −16.4 dBFS, median −25.5 to −26.4; ×1 peak −16.3 to −17.5, median −22.8 to −23.1;
- monolith ×1: the biggest rise (a return after a dropout) 48.5 to 8.1 dB, p95 −13.2 to −14.1.

Sweep (120 s, seed 1, ×1, ÷4, ×4, all sixteen harbors): room tone, wind, Geiger, aurora,
tide, off-world, the sequencer and full bloom render the same as v17 (full bloom's noir
untouched). No NaN, no new clicks. Changed levels (median): umbrella −0.6 to −1.5 dB (p95 −0.6 to −2.0),
monolith −0.5 to −0.7 (p95 −1.0 to −1.2), dripping within 0.3, submerged within 0.1, glass
+0.3 to +1.0 (its folded notes sit where its bars ring fuller; ÷4 peak +1.9), embers −0.2 to
+1.1, fog −0.8 to +3.2 (×4: the sax an octave up and longer), lamplight −0.4 to +1.8 (÷4, a
sparse run). Tests all pass.

**What v17 changes** (asked for after listening to v16):

- **Dripping (0101)**: the siren 80 % quieter.
- **Wind (0010)**: no droplets (not asked for in v16; taken out). Past ×1 its top low-pass closes
  gradually: by ×8 its cutoff is 40 % lower and all of the sound goes through it (above 8 kHz,
  −28 dB of the whole at ×1, −39 dB at ×8), its level held.
- **Umbrella (0100)**: its own filter sweeps on everything, a low-pass over 19 s (down two
  octaves and back) and a notch coming and going over 31 s (1–4 kHz moves about 7 dB), and more
  echo (mix 0.48, feedback 0.6). About 1 dB louder.
- **Off-world (1011), the dropouts**: its bass, held a bar, rang down 12 dB by the next and stood
  15 dB over everything else, so all of it seemed to fall away each bar (an 8 s sawtooth in the
  level); and when the bass rested a phrase, the drone under it was 15 dB down. The bass is now
  held at 0.85 through its note and quieter, the drone fuller: the bar's swing is gone and a
  rest dips about 5 dB, not 12. Its clicks at slow times went with it (0 at every time).
- **Tide (1010)**: a saw chord an octave under the drone's root, fifth and third, low-passed (two
  poles near 500 Hz), gliding with the drone: 2 dB louder at every time, 120–500 Hz up 3–7 dB.
- **Full bloom (1111), noir**: found writing the score sheet: its pre-chorus and bridge were the
  city's progressions (IV, #iv dim, V; ii, iii, IV, Vsus; bVI, bVII, iii, VI7), bright chords in
  the noir. They are now noir's own (doom, the lament, the line cliché; minor blues, embers, the
  Neapolitan), never the verse's or chorus's.
- **The score sheet** (`host/score_sheet.py`, from `ll_render -score FILE`): six-minute runs of
  embers, lamplight, fog, dripping, monolith, aurora, submerged, the sequencer, full bloom and
  umbrella (×1 seeds 1 and 2, ÷4, ×4; full bloom also ÷2 and a second ÷4), written as labelled
  eight-bar excerpts per variation, each note as beat.sixteenth, name, MIDI number and length,
  every part a row, then the progressions heard and the figures that come back.
- **Glass (0110), checked (asked)**: v16 against v15 plays the same notes, note for note, in the
  engine and the synth (seeds 1, 2, 3, 5, 9, 13, ×1 ÷4 ×4 ×8; 12 minutes at seed 1); its levels
  within 0.2 dB below 4 kHz. The high vibes (voice 4, MIDI 85–101) come with some visits'
  deals and not others (seeds 1 and 4 have them, 3 never), as in v15; v16's endings change
  plays about 10 % more of them after the first four minutes.

### v17, measured

Against v16 (`4bbe717`). Nothing was listened to by ear. The changed harbors over the sweep's
seven times: no new clicks (off-world 17 to 0); wind, dripping and full bloom's levels within
0.2 dB; umbrella +0.4 to +1.2 dB (÷8 −0.8), tide +1.9 to +2.7, off-world +0.8 to +1.2. Tests
all pass.

**What v16 changes** (asked for after listening to v15, with a piano roll):

- **Endings.** The arc's last round ends at 0.45, not at the bottom, and the next starts from
  there; when the song form wraps, its verse comes in at its middle, so a piece no longer
  stops and seems to start again.
- **Wind (0010).** Its swell is gentler (at ×8 9 dB, not 14), rising at most 0.1 % a
  millisecond. A two-pole low-pass at about 3.5 kHz, 70 % blended, shades its top 30 %. Its
  sine becomes triangle, saw and a chorus, and at ×4 and above it sputters like rain: a
  flutter between three levels held 20–90 ms, and droplets (short sines at the chord's tones
  two or three octaves up, 18–48 ms).
- **Umbrella (0100), Berlin School.** Three voices, loops of 5, 7 and 16 notes, changing
  chords together. Their divisions (1, 2, 3 steps) rotate between them every four bars; each
  voice's filter sweeps from halfway through its cycle (1, 2 or 4 bars) into the next;
  accents on a 3-3-2 grid make the groove.
- **Dripping (0101), after Jah Shaka.** The bass folded into MIDI 28–43 (30–60 Hz up 7 dB,
  120–250 Hz down 8 dB); in the steppers sections a felt kick on every beat (no click); now
  and then a siren whooping into the echo at a phrase's start.
- **Glass (0110).** The ribbon has no echo; it holds the notes it copies one, two or three
  times as long and in four of ten plays a mordent on one.
- **Aurora (0111), submerged (1101): the bass pops.** Most were a voice stolen while it rang
  low: the stolen note now rings out through a 10 ms resonator at its pitch (else the
  declicker), each phasing player damps its own last note, lead notes under MIDI 50 are
  softer in these two, and the soft clip is linear to 0.75 and gentler above it (the cubic
  bent low notes). Submerged at ÷4: 550 steals, 501 loud, became 269, nearly all rung out.
- **Monolith (1000)** cymbal 70 % quieter, four hits in ten a brush as quiet. **Fog (1001)**:
  a 5.3 Hz tremolo at 20 %, a darker noise, four in ten hit again on the next eighth.
- **Tide (1010) and off-world (1011)** filter through low-pass, band-pass, notch and low-pass,
  the low-pass never under half open. **Tide** is in F# minor on the given progression
  (v, iv, VI, III/3, v/3, iv, i, III, in eighths: a pass is 21.5 s at ×8, about 90 BPM), and
  thicker: 60–500 Hz up 4–12 dB at every time (its whole level is 2–4 dB down, because v15's
  30 Hz sub and its top are less). **Off-world** has a music box: six to eight notes over G4
  at ×1's pace (360 ms apart) whatever the time, every 6–14 s.
- **Lamplight (1100)** follows the noir guidelines: G Aeolian, doom jazz progressions (doom,
  lift, the line cliché, the lament, minor blues, Lesnoto), the Rhodes in place of the vibes,
  slower attack, more reverb, darker (1–4 kHz down 2 dB at the same level).
- **The sequencer (1110), slower:** three Reich figures, the figure changing at most every two
  bars at ÷8; locks shorter.
- **Full bloom (1111).** At ÷2 and slower, after a chorus or a bridge, a coin decides whether
  the glue is a chill break of three bars (drums, bass, a wash or the vamp alone). In about a
  third of the city choruses the high line drops an octave for four or eight bars. In about a
  fifth of verses and bridges the thick gliding pad is the centerpiece for three bars (up
  7 dB and open, the lead and comping back). About one form pass in four plays as v12 did,
  unornamented (no ornaments, no drop, no centerpiece). The noir world deals doom jazz
  progressions with its own manner, and its lines end unresolved half the time.

### v16, measured

All against v15 (`25e8775`) built from git. Nothing was listened to by ear.

- **Clicks, levels** (the 148-run sweep, 60 s each): 687 clicks against v15's 680; peak 0.911
  (v15 0.944). Off-world at ÷8–÷2 and ×8 has 2–7 where v15 had none: steps of about −46 dBFS
  when the music box comes in, its own square-wave voice from Glag. Dripping's steppers kick
  first came in with Glag's click on top (13 a minute); it is now felt, and dripping has none.
  Glass at ×8 7 against 5, monolith and submerged one more at some times.
- **Levels**: within 1.5 dB of v15 except wind at ×4–×8 (−2 to −3 dB, its swell and top
  shaded), umbrella (+1.7 dB), aurora (−2 to −2.4 dB at ÷8, ÷4, ×4), tide (above), lamplight
  at ÷4 (−2.5 dB).
- **Full bloom's new parts** (15 minutes, seed 1): the octave drop, the centerpiece and the
  v12 pass come in at ×1, ÷2 and ×2 alike; the chill break 5 times at ÷2, twice at ÷4, never
  at ×1 (as meant).
- **Tests**: all pass.

**What v15 changes** (asked for after listening to v14, with "The Nocturnal Ornamentation Field
Guide" given with the request):

- **An ornament lane, to hear A/B.** The page has a button by the readouts (and a setting,
  and `ornaments=on|off` in the patch code; `ll_render -noorn`): B plays the melody with the
  guide's ornaments, A plays the lines as v14 did. They are the synth's (`orn_eval`,
  `ll_synth.c`), played as Glag's legato: the pitch moves inside the one note, the neighbour
  a little softer (−1.5 to −2 dB) and its filter a little open (×1.3). About one in four bars,
  never two running, 60 % of the places that qualify, placed where the guide places them:
  - a phrase's start: a crushed grace from above (45 ms), a scoop up into the note, a slide
    from below (lower, main, upper, main), or the note entering 60–130 ms late;
  - a long note: the slow mordent (straight, a lean into the semitone above from 30 to 50 %
    of the note, back, vibrato only after 72 %, the tail dissolving 4 dB), the stretched
    neighbour (starting on the semitone above and resolving after a third of the note), a
    delayed vibrato, or a turn;
  - the phrase's peak: a mordent from above, a turn, or a short trill;
  - its end: a fall-off (up to five semitones down as it fades), a mordent from below, or a
    delayed vibrato.
  The quick ones use the scale's neighbours (city pop's upper neighbours are its 9ths and
  13ths); the slow ones the semitone above; below the key's root, the leading tone. The
  lamplight trumpet's own grace and mordent (the engine's, since v5) stay in both A and B.
  Glag's voices (the shimmer, flute, ribbon and the rest) keep their own pitch: on them only
  the late entrance.
- **Embers' sax** (asked: too harsh up high, droning, too much vibrato; no vinyl). An octave
  lower (it sounds 31–55, about Glag's fog register). Darker: the filter's cap 600–1300 Hz by the
  velocity, darker again above C3 (was 900–2100). Glag's shaped envelopes (its doc, 7) on each
  note, chosen by how the note arrives: after a breath it blooms (or pushes), rising it pushes,
  blooms or twists, falling it leans, sags or stays, a repeat twists or sags, a step sags,
  twists or blooms; under 0.6 s flat; a loud long note fades 2–4.5 dB after its peak; at most
  6 dB taken, never faster than 9 dB a second. A sax breathes: a note is held no longer than
  1.4 s (2.2 s at a phrase's end), then its release (the median note was 2 s, held). Vibrato
  only on a hard note (velocity 0.66 and up, from near its middle) or at the tail of a long
  note or a phrase's end, shallower. No vinyl crackle.
- **Umbrella is the Berlin School** (asked: the Nyman scrapped; lower, low-passed). E minor
  (Aeolian), 96 bpm, minor triads four bars a chord: i, ♭VI, ♭VII, i; i held, iv, v; i, ♭III,
  ♭VII, iv9. A sequencer in sixteenths through each chord's root, third and fifth over two
  octaves, its root under A2: a saw through the page's resonant low-pass, its pattern dealt
  from five of the school's shapes (the octave bounce, a pedal root with tones leaping off it,
  a turn, up and down, threes against the bar), a step changed now and then at a chord, now
  and then a new shape; the filter sweeps over sixteen bars and opens with the arc; at the
  arc's height a second sequence an octave up in eighths across the stereo. A string machine
  (saw and triangle on a wide chorus), a long low root under each bar, a dark lead two octaves
  down (saw, sine, triangle) singing long tones, a dotted echo, a big room, tape. No drums,
  no comping.
- **Dripping** at 74 bpm (was 60), and dubbier: in a held bar the echo's feedback is ridden up
  (+0.14) and its tone opened, and so in one bar of almost half the phrases; a held bar comes
  in half the phrases (was 40 %); one skank chord in seven is thrown into the echo.
- **Glass** has a ribbon two octaves under its line (none below C2): at a phrase's end, about
  half the time, it plays back the last four notes in their rhythm a little stretched, as they
  were (the mimic) or upside down about the first (the inversion), each kept in the scale.
- **Aurora no longer distorts when many notes sound.** At slow times its long notes piled up:
  the echo loop saturated and the soft clip was reached. The lead and arp now go down by the
  square root of how many sound at once (past about one at full level, at most 8 dB, in 12 ms,
  back over 0.4 s), and the echo's feedback is 0.62 (was 0.7).

**What v14 changes** (asked for after a review of the study page against Glag's noir and
City Pop II engines, with notes on how those pieces work; both were given with the request):

- **A visit is a piece.** Arriving at a harbor deals its home (`deal_home`, `living_lfo.c`):
  what the roll already drew (the source, the modulator's shape, the gaps, the spread, the
  loop, the progressions) plus, in the harbors the review's lessons are for (0001 embers,
  0100 umbrella, 0101 dripping, 0110 glass, 0111 aurora, 1000 monolith, 1001 fog, 1100
  lamplight), the arc's shape (Glag's two tops, a slow build to a late top, or an early top
  and a late swell), the lead's register (±2 semitones), how often a phrase opens on the
  visit's motif (25–60 %), how often an answer comes home (12–25 %) and the manner's space
  and sparseness (×0.85–1.2). The other harbors' home is exactly what they were.
- **The arc starts again on arrival** (it ran on one clock from power-on, so you arrived
  anywhere in it) and **each time round strays further from home**: 0.35, 0.7, 1, then home
  again exactly, then the same three, then a new home (a roll and the harmony again). A
  bolder round draws some of the home afresh, more the bolder: another source, shape, gaps,
  spread or loop, other progressions of the harbor's own, another arc shape, the lead two
  to five semitones higher or lower, the manner's space ±30 %; at 0.7 a one-in-four chance,
  at 1 a three-in-five chance, of the key a fourth, a fifth or a tone away. Every harbor
  strays, the ones kept as they were too, but only in the bolder rounds. The deals come
  from a hash of the seed, the rolls, the harbor and the round, never from the roll's own
  generator, so a patch code plays them again.
- **The arc follows the time rocker, by its square root.** It was four minutes of wall
  clock at every time, so at ÷8 it held a handful of phrases and at ×8 a great many. Now
  it is 240 s ÷ √time: ×8 85 s, ×2 2:50, ×1 4:00, ÷2 5:39, ÷8 11:19.
- **Leaving and coming back.** Away from the visit's harbor for less than 30 s (scaled as
  the arc) and back: the same visit carries on, no roll, no new harmony. Longer: a new
  visit.
- **The melody review's lessons, in embers, umbrella, fog and lamplight** (the four noir
  melody harbors; off-world, the sequencer and full bloom are kept):
  - Glag's phrasing B shapes (the notes' section 8.3): a question 25 % (rising,
    the last up two), an arch 25 % (a leap of three or four, then down), a turn 15 %, the
    same note then a leap of three and down 20 %, a sigh 15 %. Before, they fell about two
    to one (embers 12 down to 3 up).
  - The visit's motif comes back to open a phrase, changed in one thing (Glag's
    `ph_mutate`: one length or one step).
  - An answer comes home to the root itself as dealt, about one in five (was 2–17 %, and
    to the root or the fifth).
  - Loudness rises through each part: 0.5 + 0.22 k/n, +0.08 on the last, +0.05 after a
    breath.
  - The horns' constant 3–5 cent vibrato is gone; only Glag's own late vibrato remains
    (from half the note or 0.9 s, growing over 1.5 s), and other leads in these harbors
    get theirs only on notes over 1.2 s, late (`S_LD_LATE`).
- **Dripping, glass, aurora and monolith phrase by the arc** (the review's guidance for
  process and drone pieces: real rests, nothing changing faster than the piece breathes).
  Near the arc's bottom their arp plays phrases of one to three notes with one to three
  bars between them, and hardly a note between phrases; in the middle the old phrases and
  half a bar to a bar of rest; near the top phrases of three to six with a step or two
  between. Dripping now plays in phrases (it played every step).
- **The page** shows the visit (its round, how far it strays, the key's move, where in the
  arc and how long the arc is) beside the melody's part.

What the review asked for and v14 does not do: harmony colours in the sequencer (G7♭9,
turnarounds), the city-to-noir crossing inside it, and a melodic city bass. The sequencer
and full bloom were kept as they are.

**What v13 changes** (asked for after v12b, which is kept):

- **Umbrella (0100) after Michael Nyman, in the key it was in.** The funk bass is out. In
  its place is Glag's harpsichord (`glag_engine.c:2704-2735`, `GV_HARPSI`) as Glag writes it:
  - a figure running through the chord's root, third and fifth over two octaves, written
    afresh on a beat of each new chord: Alberti, up and down, rising groups of three, or a
    ground of root and octave;
  - quarters, eighths or sixteenths by its activity (here the time rocker: ÷ quarters, ×1
    eighths, × sixteenths), each note held 1.25 of its steps, the first of four louder;
  - faster, a second harpsichord a third above in eighths (Glag's "Nyman Nyman",
    `glag_engine.c:6456`).
  - The bass is a low string (the page's triangle and saw) playing a ground in eighths, root
    and octave, leaning on the fifth (Glag's "Trysting Fields", `glag_engine.c:6266`), and
    walking a semitone into a chord that is due.
  - The city groove is out; only the brushes' breath is left. The shimmer still sings, the
    organ still holds, the key, mode and progression are umbrella's own.
  - The engine's arp gives way to the harpsichord in umbrella.
  - The harpsichord is the page's saw, plucked, darker than a lead and softer as time
    divides (a first try stood 10 dB up in 2.5–5 kHz and 7 dB over v12b's level at ÷8).
  - (Fixed after v13 was first put up: umbrella's bass comes from the groove's bass lane,
    not the noir's, so the brushes' walking bass still played on every beat under the
    ground. Found by the melody study page; the lane is now out in umbrella.)
- **The slow sequencer's phasing moves with the bass.** Its twelve-note figure (v11) was
  root, ninth, eleventh, fifth and 13th, with no third. A chord's change barely sounded in it
  while the bass walked on, so it seemed stuck in one key. It is now Piano Phase's own
  contour on the chord's root, third, fifth, octave and tenth. At a chord change, a pair
  locked a pulse apart moves on to the next section (a lock was 6–14 s whatever the chords
  did), the music box's tails of the last chord let go, and the weave's loop is let go.

### v15, measured

All against v14 (`ccee88b`) built from git, the sweep's codes or seed 1. Nothing was listened
to by ear.

- **Clicks, levels** (the 148-run sweep, 60 s each, every corner and open water at seven
  times): 681 clicks against v14's 682; peak 0.944 (v14 0.943). Glass at ×2 has 6 against 2:
  its vibes steal each other's voices at that time in v14 too, and the run's notes went
  another way after the ribbon's first answer; glass's ribbon plays on the comping's voices,
  which glass leaves free, so it takes none of the vibes'. Umbrella is −2.8 to +0.7 dB of
  v14 by the time, embers −0.6 to +0.2, the rest within 0.2 dB at the corners.
- **Embers** (90 s, seed 1): the sax sounds 31–55 (v14 47–67); 500 Hz–1 kHz 2.6 dB and
  1–2 kHz 1.6 dB down; the whole 1.3 dB quieter (its notes no longer held).
- **Umbrella** (120 s): −22.5 dB against v14's −22.0, 1–2 kHz 2 dB darker; the sequencer plays
  its sixteenths through each chord, the lead sounds 33–55.
- **Dripping**: 63 arp notes a minute (v14 50), the groove's hits up 16 %, level the same.
- **Glass**: the ribbon answers about every 10 s at ×1, between C2 and C4 (a first build took
  every arp voice's notes as the line and its answers jumped to MIDI 20; fixed by folding each
  note to within a tritone of the last).
- **Aurora** (240 s): at ÷4 the echo loop's saturated samples went from 0.12 % to 0.003 % and the
  output 1.1 dB down (−15.7 dB); the limiter never engages; at ×1 0.6 dB down.
- **Ornaments** (240 s, seed 1, B): embers 8, umbrella 17, fog 8, lamplight 9, the sequencer 22,
  full bloom 18; most at a phrase's start, then ends, peaks and long notes.
- **Tests**: all pass (the umbrella test at the rails holds in its new key).

### v14, measured

All renders at seed 1 or the sweep's codes, compared with v13 (`02bbb8b`) built from git.
Nothing was listened to by ear.

- **The study, round by round** (×1, four rounds of four minutes per harbor):

  | Harbor | v13 | v14 home | v14 rounds 2–4 |
  |---|---|---|---|
  | embers, melody notes/min; up:down | 10.6; 3:12 | 10.7; 6:9 | 7.4–9.4; about 4:7 |
  | fog | 13.1; 8:13 | 12.5; 8:10 | 10.5–12.0; up as often as down |
  | lamplight | 16.4; 20:15 | 12.6; 7:12 | 9.2–11.8 |
  | umbrella | 15.8; 14:19 | 17.7 | 11.5–14.3 |
  | dripping, arp notes/min; rests over 4 s | 71; 8 | 50; 13 | 44–51; 15–16 |
  | glass | 155; 3 | 104; 14 | 40–87; 14–23 |
  | aurora | 78; 9 | 57; 16 | 27–165; 16–17 |
  | monolith | 25; 27 | 22; 19 | 8–20; 16–17 |
  | sequencer (kept) | 67.1 | 67.1, the same notes | 65–71 |

  Phrases ending on the root, all four rounds: embers 4 of 25, umbrella 8 of 42, fog 6 of
  27, lamplight 2 of 32 (v13's home rounds: 0 of 6, 2 of 9, 1 of 6, 0 of 7); the chance of
  coming home is scaled down by each lead's unresolvedness, so lamplight stays the most open.
  Aurora's boldest-but-one round drew another gap generator and plays 165 notes a minute:
  that is what a bold round is for, and it goes home after.
- **Clicks, levels** (measured before the last change, the home chance scaled by
  unresolvedness, which moves no level; the 148-run sweep, 60 s each, every corner and open water at seven
  times): 684 clicks against v13's 686; no clip (peak 0.943, v13 0.943). Glass 13 against
  33. Embers is 1.1–1.7 dB louder at every time and fog and umbrella move ±2 dB: their
  homes deal a busier or sparser manner and a register (held plain, umbrella measures
  v13's level to the tenth of a dB). 2.5–5 kHz is the same or darker in all eight.
- **The rounds' changes** (ten minutes at ×8, about seven rounds, every corner; and 1000 s
  at ×1, five rounds, in embers, umbrella, glass, fog, lamplight and the sequencer): no
  clicks gather at a round's change (the few within half a second of one are what chance
  gives in the harbors that click often anyway: room tone, glass). Ten minutes at ×8: 682
  clicks against v13's 704.
- **Tests**: test 8 (visits and deals) checks the arc starting again on arrival, the rounds'
  boldness (0.35, 0.7, 1, home), the key home again, a new home after eight arcs, a short
  leave carrying on and a long one dealing again, the arc's length at ×8 and ÷8, the kept
  harbors' plain home, and the same seed dealing the same.

### v13, measured

Nothing here was listened to by ear.

- **Notes, probed** (the render's notes against the engine's chord):
  - Umbrella stays in its key (E♭ here). The harpsichord plays each chord's own tones,
    including Glag's chromatic III chord (G, B, D).
  - The slow sequencer's phasing (the sequencer code at ÷8): over a G major chord v12b played
    G, D and C, never B; over a C minor, C, D, F and G, never E♭. v13 plays each chord's triad
    (G, B, D; C, E♭, G).
- **Clicks** (the click rule of v12b: a spike 3× over anything within 20 ms), every harbor at
  seven speeds and twelve open-water spots at three, 60 s each (148 runs):
  - All runs: v12b 837 → v13 686.
  - Umbrella: 0, 0, 3, 8, 8, 10, 8 from ÷8 to ×8 → 0 at every speed.
  - Open water, where umbrella blends in, mostly fewer (ow02 ×8 28 → 11, ow08 ×8 31 → 10);
    three spots one to five more (ow04 ×1, ow06 ×1, ow11 ÷8).
  - The sequencer: the same at every speed.
- **Highs and level:**
  - Umbrella above 8 kHz: 5–9 dB darker than v12b at every speed.
  - Umbrella in 2.5–5 kHz: up to 6 dB more at ×1 to ×8 (−24 dB of the total, as the
    sequencer's and Geiger's are).
  - Umbrella's level: within 2.5 dB of v12b from ÷2 to ×8, 4 dB louder at ÷8 (v12b's was the
    quietest of all; −26.3 dB now). (After the bass fix; the clicks stay 0 at every speed.)
  - Open water: above 8 kHz two spots 5–6 dB brighter at ×8 (ow02, ow08: −32 and −34 dB, in
    the range of the rest); 2.5–5 kHz at ow03 ÷8 14 dB more, still −37 dB.
  - No clips and no NaNs anywhere.
- **The governor** (`ll_render -times -t 40`): umbrella 56.3, 59.3 and 68.5 points at ÷8, ×1
  and ×8 (v12b asked 69.2 at ×1, the funk bass a Glag voice). The highest anywhere is still
  monolith ×1 at 71.5.
- **Tests:** `host/run_tests.sh` all passed. The page loads in Chromium and plays, with no
  errors.

**What v12b changes** (from the sequencer code at ÷8, `LL12 seed=31c499e0 f=100,100,100,0
harbor=14 … time=0.125`, which had 20 clicks a minute):

- **A note no longer cuts off the one begun in the same tick.** `grab()` ranks notes still in
  their attack by 1e6 less a thousandth per note's age. At 1e6, a thousandth is below float's
  step, so all of them tied and the first slot was always taken. The Reich pulses at slow time
  then stole each other's slots. The ranking is now 1000 less the age.
- **Reich's pulses stay pulses at slow time.** The rocker gave every note a 1.2 s swell at ÷8,
  so no pulse got through its attack before the next took its slot. Pulses now skip the swell
  (`pulse_n`).
- **The steal's declick covers every bus.** A stolen note's last dry sample was carried over
  3 ms, but its chorus, reverb and echo sends stopped dead. Its dry sample was also off by the
  chorus share. All of them are now carried.
- **The weave (the slow sequencer's stutter) declicks and stays in its memory.** It recorded
  the lead and comping without the steal's declick, so it replayed every steal's step. Its loop
  could also be nearly as long as its half-second memory and play three times over, so the live
  write ran through it. The declick now goes into the recorded sum. The loop and its playing fit
  the memory, as the ×8 stutter's always did, and the memory is now a second.
- **Glag's sine and phases in Glag's voices.** Glag reads a 4096-point table by the phase's top
  12 bits, with 32-bit phases stepped by integer adds (`glag_engine.c:20-24`; the organ's
  `sin_u(2u * pc)`, `glag_new.h:597`). The port used the page's polynomial sine on float phases.
  It now does as Glag does. On the M4F model the sine voices cost half as much or less (the
  organ 11.6 → 4.1 points a note, the music box 10.8 → 4.6; below). The
  table's truncation is Glag's too: about −70 dB under the voice above 4 kHz (the organ −91 →
  −68 dB; the music box −85 → −75 dB).
- **The crackle's ghosts and vinyl clicks follow the groove's mute** (only its hats did). This is
  what the two pops in the code with `f=62.5,45.7,41.3,32.2` were: the crackle, on purpose.
- **Geiger and the sequencer learn from each other** (the page's own, as asked):
  - Geiger past ×1 rotates its kit for its last bar or two in eight (two or three at ×8). The
    kick's part goes to the snare, the snare's to the ratchet, the ratchet's to the zap and the
    zap's to the kick. The hats keep the time: with them in the round, the hats' sixteenths fell
    on the ratchet and made Geiger 3-6 dB brighter above 8 kHz.
  - At ×8 and ÷8, Geiger and the sequencer both rotate (the sequencer's kick, snare, hat and
    clap). They also play a round robin on every drum, each hit a touch apart in level (1, 0.88,
    0.95) and the kick in tune (±2 %), as a sampler's alternate takes. Geiger gets the
    sequencer's synth retriggers: the stutter at ×8 and the weave at ÷8.
  - A rotated part is played lighter where it lands heavier (a backbeat on the hats at half,
    the kick on the snare at 0.7).
- **The governor charges Glag's measured costs** for the voices Glag's own model now measures
  (below), not GL_VCOST's estimates.

### v12b, measured

- **Clicks:** a detector that counts a spike only when nothing within 20 ms comes near it, so a
  waveform's own corners don't count. v12's detector counted the slow sequencer's square-bass
  corners, 207 a second, as clicks.
  - The sequencer code at ÷8: v12 20 → v12b 0. The slow sequencer code: 2 → 1 (the crackle, on
    purpose). The full bloom code: 9 → 9, the kick's noise beater 30 dB under it, by design.
  - Every harbor at ×8, ×4, ×2, ×1, ÷2, ÷4 and ÷8, plus 12 open-water positions at ×8, ×1 and
    ÷8, 60 s each (148 runs): v12 930 → v12b 833. Better in 13 runs, worse in 3 by one to
    three.
  - Glass gains the most: ×2 27 → 5, ×8 46 → 18, and 10 dB less above 8 kHz. What remains is
    the same in both: open water and room tone at ×8 (the crackle's vinyl and Geiger's
    ratchets, on purpose).
- **Highs:** above 8 kHz, every run is within 1.5 dB of v12 except glass (10 dB darker), Geiger
  at ×2-×4 (rotation: −20.7 to −21.6 dB against v12's −23 to −26, inside the −18 to −22 Geiger
  has at its other speeds) and two open-water spots at ÷8. One of them (+8 dB, in a band 50 dB
  down) is a single crackle drawn as a hat where v12 drew a vinyl click: the random sequence
  runs differently, and that one second makes the difference.
- **Levels:** no clipping and no NaN in any of the 148 runs. RMS is within 0.3 dB of v12 in all
  but five, at most 0.9 dB (Geiger at ×8, an open-water spot at ×8).
- `run_tests.sh`: all passed, the engine unchanged.
- The page: Playwright, no errors, plays at 48 kHz.
- Nothing was listened to by ear.

**What v12 changes:**

- **Glag's eight voices, run as Glag runs them** (`web/ll_gv.h`). v11 made them timbres of the
  page's notes, with values of its own in places, and opened the page's per-note low-pass over
  them by ten times, so they came through unfiltered. Glag puts no filter after its voices
  (`chan_render`, `glag_engine.c` ~5729-5800: the pump, the pan and the sends only). Its low-pass
  is each voice's own filter plus the voice rate: voices run at 24 kHz (`VOICE_HALF 1`,
  `glag_engine.c:80, 98`) and come up to 48 kHz through a 12-tap half-band ("27 dB down by 15 kHz
  and 42 by 16", `:5372-5375`, used at `:5874-5885`). v12 does exactly that. Each voice's control
  runs once a millisecond (Glag's sub-block): its envelope, pitch and filter coefficients, with the
  level and FM index ramping across the millisecond (`ramp`, `:1290`). It renders 24 samples at
  24 kHz, and Glag's half-band, with its own taps, brings them to 48 kHz. The page's note filter
  is bypassed for them, and its opening (`gw`, v11) is gone; the horns keep theirs, as in v10.
  Each voice plays alone: Glag never blends two voices on a note. Where a part has two Glag
  voices, each note goes to one, chosen by their weights (the page's choice).
- **Times as Glag means them.** Glag's decays are "-60 dB over t seconds" (`dcoef`, `:103`); the
  page's `decay()` is a 1/e time constant, and v11 passed Glag's times to it, so its envelopes ran
  about 7x long. v12 uses Glag's `dcoef`, `expmap` and `flog2` as written.
- **The knobs from Glag's own pieces.** TONE, LENGTH and CHARACTER for each voice come from one
  of Glag's pieces (the preset table; per channel: ACTIVITY, TONE, LENGTH, REGISTER, ECHO, VERB,
  PAN, CHARACTER, LEVEL). Glag's `eff_tone` (`:869`) also moves TONE with a section's arc and the
  register as a piece plays; that is not ported.

  | voice | piece (`glag_engine.c`) | TONE | LENGTH | CHAR |
  |---|---|---|---|---|
  | music box | Paper Cathedral, ch 2 (`:6760`) | 0.55 | 0.55 | 0.40 |
  | breath | Wind Harp, ch 1 (`:6775`) | 0.45 | 0.70 | 0.55 |
  | flute | Wobble Room, ch 3 (`:6229`) | 0.45 | 0.50 | 0.50 |
  | ribbon | Lab Ribbon, ch 1 (`:6613`) | 0.45 | 0.55 | 0.25 |
  | shimmer | Rain City, ch 4 (`:6161`) | 0.50 | 0.60 | 0.50 |
  | organ | Soft Machines, ch 3 (`:6816`) | 0.40 | 0.50 | 0.55 |
  | funk bass | Shibuya, 5 PM, ch 2 (`:6966`) | 0.40 | 0.35 | 0.25 |
  | upright | Rain Window, ch 3 (`:6868`) | 0.30 | 0.85 | 0.10 |

- **Where each voice's values come from** (all Glag's, nothing else):

  | voice | control | render | trigger |
  |---|---|---|---|
  | music box | `glag_new.h:309` (`nv_perc` `glag_engine.c:1313`): attack 4 ms, decay `expmap(LENGTH, 0.5, 4)`, partials' life 0.4 s; partials at 2.756x and 5.404x, their level (0.3 TONE + 0.08), falling above C3; the one-pole at 1.2-4 kHz; the top softer | `glag_new.h:333` | vel x 1.35 (`glag_engine.c:2493`) |
  | breath | `glag_new.h:359`: attack 0.06 + 0.4 (1 - TONE), release 0.3 + 1.5 LENGTH; `band_set` (`glag_new.h:225`) at the note, hz / (60 - 50 CHAR) wide, gain x 3.2 / (1 + 2 (1 - CHAR)); the sine 0.35 (1 - CHAR); level x 1.2 | `glag_new.h:395` | never above D5, the top softer; hold `expmap(LENGTH, 0.8, 7)` (`glag_engine.c:2484-2495`) |
  | flute | `glag_engine.c:3293`: attack 0.4 + 1.2 LENGTH, release 0.6 + 2 LENGTH; feedback (0.1 + 1.1 TONE)(0.4 + 0.6 env), capped by `IDX_TOP` (`:1276`) and `idx_cap` (`:1281`); vibrato 0.0015 + 0.006 CHAR at 5.1 Hz | `:4318` (the DX7's two-sample average) | hold `expmap(LENGTH, 0.8, 7)` |
  | shimmer | `:3449`: `nv_perc(0.04 + 0.2 LENGTH, expmap(LENGTH, 1.5, 8), 3)`; tremolo 22 % at 7.3 Hz; index (0.3 + 1.8 TONE)(0.4 + 0.6 menv), capped as a modulator 1 + 2 buzz wide; the buzz (0.4 + 1.4 CHAR), less above 800 Hz; vibrato 0.4 % | `nv_render_shimmer` `:1395` | swoop up 3 semitones, vel x 1.15; the echo an octave up at vel x 0.55 a dotted eighth later, bent 2 (`:2453-2458`, `:3450-3460`) |
  | ribbon | Glag's default method (`alt_m[GV_RIBBON] = 1`, `:729`): `ribbon_control` `:2143-2215`: attack 0.05 + 0.12 LENGTH, release 0.25 + 0.8 LENGTH, a long note falling to 0.2; late vibrato; saws 1.0012 apart; cutoff hz (1.15 + (1 + 1.4 TONE + 1.6 CHAR) env), darker up high, 1.1 hz to 3 kHz; q 0.3; level 0.8 | `nv_render_ribbon` `:3746` (the 24 dB ladder) | blown +0.18 semitones, gliding in over 0.06 s (`ribbon_blow` `:2051`) |
  | organ | `held_control` `glag_new.h:488`: attack 12 ms, release 80 ms; drawbars 4' 0.25 + 0.55 CHAR, 2 2/3' 0.6 CHAR², 2' (CHAR - 0.4)(0.5 + 0.8 TONE); vibrato 0.15 % under the Leslie; level 0.27, the top softer | `held_render` `glag_new.h:578` (the Leslie: 0.55 between the sides at 0.75 + 0.3 CHAR Hz) | |
  | funk bass | `:3182`: attack 3 ms, to 0.7 over 0.4 s, release 0.12 s; the quack (120 + 700 TONE² + vel menv (250 + 3200 CHAR)) 2^((note - 40)/24), 1.2 hz to 5 kHz; Chamberlin, damping 1.3 - 0.85 CHAR; level 0.9 | `nv_render_seq` `:3714` (saw and square, x 1.5) | hold `expmap(LENGTH, 0.07, 0.6)` (`:2645`) |
  | upright | `glag_new2.h:563`: attack 8 ms, decay `expmap(LENGTH, 1.2, 5)`, release 0.25 s, 0.08 s when the next note stops it; plucked sharp 0.12 vel 2^(-18 t); the octave 0.42 + 0.25 TONE, the twelfth with the pluck; the thump through 500 Hz; level 0.62 | `upright_render` `glag_new2.h:601` | `upright_note` `glag_new2.h:546` (the finger stops the last note) |

  What is the page's own, not Glag's: how long a held voice holds (the page's note length, at most
  Glag's for the flute and breath); the extra slow attacks of the time rocker and the monolith,
  added to Glag's; the note's level (the page's velocity, which its parts set); and a mix level per
  voice (`GV_MIX`), set so each voice's loudest 50 ms matches v11's and the harbors keep their
  balance. Glag's channel LEVEL and mixer are not ported.
- **Full bloom's hook, as Glag's phrasing C** (`glag_new2.h`). After a motif, the motif again
  and the answer each come by the arc, in the city as in the noir (`:3250-3255`; v11 always
  played both). Between phrases the line rests whole bars: a bar at most near the arc's top, two
  to four at its bottom, else one or two (`:3259-3262`); City Pop II's singer (the sequencer) a
  breath, at most a bar. The answer takes Glag's forms (`ph_fit_b`, `:2958-2990`). A hook on the
  home chord always comes home to the tonic (2, 2, 8). Otherwise: down home 20 %, up to a colour
  30 %, one long tone, or none at 0.25 (1.2 - arc). Lengths are in Glag's eighths. The noir's
  unresolved leads (v8) still go home less often. The hook itself is kept from phrase to phrase,
  as in Glag ("the hook is kept", `:2833`).
- **Pops.** A tom (or kick) hit again while it rings starts its sine over; what it was playing
  now goes out through the declicker (3 ms) instead of being cut. Those were the pops in full
  bloom's tom fills. The kick loses its click as time divides in every harbor, not only the
  monolith (at ÷8 the click read as a pop).
- **The render tool reads LL6 to LL12 codes.** It took only LL2 to LL5, so a newer code played
  without its latch and melody.

### v12, measured

- Each voice alone (one note, 4 s), share of the energy above 4 kHz, v11 → v12: flute -22.5 →
  -56.6 dB, shimmer -14.7 → -29.8, ribbon -41.9 → -55.9, breath -57.1 → -54.9. The music box,
  organ and funk were already dark. The upright gains Glag's thump (-98 → -57 dB above 4 kHz,
  noise through 500 Hz, 10 ms).
- `run_tests.sh`: all passed. `-harbors -t 60`: no clipping, no NaN. Umbrella is 3.4 dB quieter
  (-21.4): Glag's funk bass holds 0.15 s, not the page's note.
- Clicks (60 s, a second-difference detector), v11 → v12: the full bloom code with tom fills
  3 → 0; the slow sequencer code 2 → 0. Over all 16 harbors at ×1, ÷4 and ÷8, none is worse than
  v11. The remaining counts are Geiger's ratchets, which are clicks on purpose, the monolith's and
  the slow sequencer's saw bass edges (unchanged), and tide at slow time (unchanged).
- Nothing was listened to by ear.

**What v11 changed:**

- **Eight of Glag's voices, ported** (`glag_new.h`, `glag_new2.h`, `glag_engine.c`) as timbres of
  the page's notes, so the arp, the comping, the bass, the governor and the glue all reach them:
  the **music box** (a sine and two partials at 2.756x and 5.404x dying faster, darker as it
  climbs), the **breath** (noise through a narrow band at the note, a sine under it, never above
  D5), the **flute** (a sine fed back on itself, the DX7's two-sample average, breathier on the
  attack), the **ribbon** (a muted brass: two saws a few cents apart through a 24 dB ladder that
  opens as the note blows in and settles back), the **shimmer** (FM, its modulator buzzing on its
  own feedback), the **organ** (four drawbars, a slow Leslie swapping the sides) and the **funk
  bass** (a saw and a square through an envelope filter's quack). The **upright** was already
  Glag's sound; v11 takes Glag's way of playing it (below). A part can also have a voice of its
  own (the twinkles, the echoes, the answers, the second player).
- **0010 wind** is an octave down and in E Lydian, Ionian every other pass (only the fourth
  moves). v9's key a major third up each pass is gone: it was what sounded discordant. Its
  progression is I, II, vi, II, iii, II (v10's had a diminished chord on the sharp fourth).
- **0011 Geiger**: the rule of three. Most phrases' fourth bar turns: a bar of glue (the
  downbeat, a wash, a ratchet), the kick and bass out (the clicks alone), or the ratchets doubled;
  below its tiers, thinned to a fill, glued or in half time. Half its changes of tier take a bar
  of glue first. The time rocker's changes of pace are glued over three bars as embers' are. As
  time divides its blips are softer and shorter (the lead at ÷4 -32.1 dB, v10 -27.0; at ÷8
  -34.6, v10 -26.1).
- **0100 umbrella**, reworked as wistful city pop: the shimmer singing with a breath of flute
  in it, the organ comping on a slow Leslie, the funk bass played with the fingers, a soft city
  groove with brushes. Its chords: IVmaj9 to the borrowed minor iv6, iii, vi, ii; IVmaj7, III7b9,
  vi9, bVII9, Isus; Glag's wistful, summer letter and pines. No cello.
- **0101 dripping**: Glag's flute and breath for its higher sounds; its melody before its arp
  (the arp 0.7, the melody 1.25); and the rule of three: the fourth bar takes another riff or the
  downbeat alone, a fill, and the line goes up an octave on the breath into the echo.
- **0110 glass** stays on F and walks between the Japanese scales, a note or two each pass of
  its progression: hirajoshi (F G Ab C Db), in (F Gb Bb C Db), insen (F Gb Bb C Eb), in, and back.
  Root and fifth stay; the sad colours give way to the stark suspension one step at a time
  (measured in 24 s windows over 260 s: the pitch classes follow that path).
- **0111 aurora**: no crackle (it was the crackling); the lead at 0.7 (it ran at -13.8 dB rms
  in v10, -15.9 now). Glag's ribbon answers its line: three notes below it, moving against it,
  never ending on the chord's root, into the long echo, about every 8 s.
- **1000 monolith** slower: every attack smooth (the bass and the lead swell in, the kick felt,
  no click, the drone only leaning back on a chord, the bass rounder). The click detector at ÷4
  and ÷8: 0 (v10 1 and 2).
- **1001 fog**: Glag's upright as it plays at an eighth of the time, at every time: the root when
  the chord moves, let ring; the fifth on three only now and then. The ride two octaves down and
  80 % of its ring gone.
- **1011 off-world**'s twinkles on the music box.
- **1100 lamplight**: the flute echoing the melody's last notes an octave up between its chords,
  softly, into the echo (at a phrase's end, and now and then on a chord); the upright walks the
  line cliche down each half bar while a chord holds (46 45, 41 40, 43 42, 38 37).
- **1101 submerged**: its chords sparse (one when the chord moves, now and then another), and
  most phrases' fourth bar a glue (the downbeat, the snare thrown into the echo, a fill).
- **1110 sequencer** slower: two players on one twelve-note figure of the chord, the second a
  seventy-second faster until it is a sixteenth ahead, locked there a while, then on (Glag's
  outer album's Phase, after Reich), the lead's voice against the music box; its changes of pace
  glued; the rule of three.
- **1111 full bloom**: the rim, the popping woodblock on the groove's 11th sixteenth, 70 %
  quieter.

**What v10 added:**

- **Glue for the changes of pace.** Embers, dripping, fog and submerged change pace when the
  time rocker thins their arp and groove to every 2nd, 4th or 8th step. That change now waits
  three bars, as full bloom's crossing does: a bar thinning (hats, ride, the kick's offbeats,
  comping, snare and brush at half), a bar of the downbeat alone under a wash, and a third that
  ends in a fill from the pool. The wash is the brush's slow circle and a soft ride under
  brushes (embers, fog), the snare thrown into the echo in the dub (dripping, submerged). A
  change of mind on the way starts the count again. The page shows "glue bar n of 3".
- **Lines left open in glass, aurora and tide.** A note that ends a phrase or rings into a gap
  of more than 0.6 s is never the chord's root: it lifts to the ninth, falls to the seventh or
  reaches the sixth. Glass now plays in phrases (it had no line endings to leave open). Over
  180 s: glass 9 of 59 endings on the root before, 0 of 67 now; aurora 4 of 30, now 0 of 40.
  Tide has no arp, so two in three of its chords hang on the fourth or the second in place of
  the third, the ninth on top.
- **Monolith's voices never repeat.** Its top two voices kept coming back to the same notes
  across chords (86, 89, 90). A voice within a semitone of its last note now moves a third
  toward the middle. Over 240 s: 9 of 46 arp notes repeated before, 0 of 46 now. Its bass
  walk (v8) had one repeat in four minutes.
- **CPU checks** (below, "v10, CPU").

**What v9 added:**

- **Geiger's own kit.** v8's tiers brought back a rim two octaves over the chord (the woodblock
  and cowbell) and pitched toms. In Geiger's kit (`S_GKIT`) the rim lane is now a ratchet (2-4
  clicks of crushed noise a 32nd or a triplet 16th apart, each louder, into the beat) and the
  tom lane a zap (noise through a band falling from about 4.5 kHz to 180 Hz in a tenth of a
  second). No note in either. A ratchet runs into each new tier.
- **Off-world's twinkles** are a rare passing question: three or four soft notes of the chord
  (sine and a little vibes) from G4 to A5, rising to the ninth, the sixth or the fourth and left
  there, with their own envelope (25 ms in, a second's fall) instead of the slow time's swell and
  sustain, which made v8's a drone. 9-20 s of quiet after each; in two minutes at ÷4, two.
- **Wind** changes chord twice for each breath of its gust, at every time: the gust's phase
  follows the chord clock, the chords move on the step (12 s at ×1, 4 s at ×4, 48 s at ÷4), and
  each pass of the progression the key steps a major third (E, G#, C). Within a breath the gust
  is a cosine bent by its second and third and a parabola's arches.
- **Tide**'s filter rides tangled waves (`S_SWEEP_X`: 19 s, 7.3 s bent by 41 s, an 11.3 s
  parabola, a glided sample-and-hold for the sets), the engine's sine turned down.
- **Embers** has darker progressions: i(maj7), bVI#11, iv9, V7b9, and the Neapolitan
  (i9, bII maj7#11, V7b9, i(maj7), bVI9); lift and the bossa are gone from its list.
- **Lamplight** plays about half as much: slower, longer rests (fog's manner, fewer
  ornaments), the upright and vibes at half Glag's activity, the brushes barely there. In 120 s:
  groove 427 → 220 hits, comping notes 120 → 78, melody 45 → 31.
- **Fog**'s ride bell is an octave down (`S_RIDE_OCT`); **monolith**'s cymbals are noise, no
  ring (`S_RIDE_NOISE`).
- **Submerged**'s upper arp voices (MIDI 86-99 on a sine: the pennywhistle) fold down below G4
  (`S_LD_TOP`).
- **Sequencer**'s lead is rounder (glow with some saw), and as time slows it becomes Glag's glow.
- **Full bloom** crosses between its worlds over three bars of glue: the first thins (hats, the
  kick's offbeats, the comping), the second keeps the downbeat under a cymbal wash, the third
  ends in a fill; the tempo glides across them. Its fills, and every harbor's, come from a pool
  after Glag's kit (`kit_fill`): toms down or up the chord, triplets, call and answer, snare and
  toms, one low tom left ringing, ghost rolls, hats slowing; under brushes only the soft ones.

**What v8 added:**

- **The noir waits.** Embers, umbrella, fog and lamplight now phrase the way Glag's `ph_new_b`
  does: a motif of one or two notes, a breath inside the phrase (`mel_split`), then a rest of
  0–4 whole bars by the arc. Later parts of a phrase wait for the bar line. Glag's upright plays
  the root on the one when the chord changes and little else; the Rhodes strikes on the change
  and only now and then otherwise. Every fourth bar may be a hushed bar: the brushes on 1 and 3
  and nothing more. A per-harbor `UNRES` weight leans motifs to the 7th and colour notes and
  makes the walk home the rarest answer (lamplight most, then umbrella, embers, fog, off-world).
  Comp notes in 120 s: embers 126 → 57, umbrella 192 → 69, lamplight 198 → 120.
- **Geiger past ×1 gets new rhythms.** Each half-step of time above ×1 is a tier (up to six at
  ×8). A tier is a set of lanes with lengths 6, 5, 7, 9, 11, 13 counted from where the tier
  started, so they drift against the bar. The melody loop's length follows, in the key. A
  change only lands on a bar line, and the second half of the bar before it drops the hats and
  bass, so the new rhythm arrives on a kick.
- **Room tone** hums a slow melody of chord degrees at ×8 and has a distant hammer: 3, 4 or 6
  knocks a third slower than the grid, in 3 against the 4, mostly in the reverb.
- **Wind** walks a slow chord progression and its gust is three slow cosines and a
  parabola, never a plain sine.
- **Dripping** is a dub: a riff that drips through 4 sections (steppers, one drop, dub space,
  throw) with the echo time taken from them, hushed bars that keep only the downbeat, and a
  floor of ÷4 so ÷8 no longer drags.
- **Glass** is Glag's vibes two octaves lower with a long dotted echo; **aurora** is an octave
  lower and sparser; **monolith** walks the cliché line down and never repeats its last note;
  **tide** keeps a thick unfiltered path when slow; **off-world** twinkles 3–5 notes of the
  recent theme an octave or two up when slow, never ending on home.
- **Submerged is rerolled**: Hungarian minor murk with a sine and koto lead, dub throws, light
  fuzz and lo-fi, no hats, and a phasing pair (two copies of a figure, one 0.6–1.4% slower).
- **Sequencer** slow: the weave stretches up to 6×, repeats steps at half, ¾ or reversed rate.
- **Full bloom** has a dusk between ÷1.4 and ÷2.83: the hats and offbeat kicks thin, brushes
  come in, and the harmony borrows iv, bVI, bVII and minor v, so the noir at ÷2.83 doesn't
  arrive out of nowhere.

**What v7 added:**

- **The noir at Glag's pace.** Full bloom's noir world played the eighth-note brushes, the
  walking bass and city pop's sixteenth melody rhythms on its sixteenth grid, at 0.78–0.88 of
  100 BPM. That is double time, nothing like Glag's city pop → noir. It now follows
  `glag_new2.h` (F2_SHIFT and the noir world's comment): the crossing waits for a bar line, the
  grid counts **eighths** (`hbar()`, a step twice as long), and the tempo drops **halfway to
  0.70 at once** (Glag's pivot sets halfway, then glides), then glides the rest (τ 6 s). The
  result is **70 BPM** in eighths, with the brushes on 2 and 4, Glag's noir melody manner
  (eighths, sparse, late), and the **upright in two**: the root on beat 1, and on beat 3 the
  fifth or the root, 85% of the time, 1.8 beats long, walking a semitone into the next chord
  on beat 3. Back out of the noir, the same pivot runs the other way.
- **Umbrella** (0100), a ballad Glag plays at 86 (the Kit) and 78 (brushes), shifted to noir at
  0.72–0.86: now **63 BPM** in eighths (rate 2.4 → 2.1), with the upright in two.
- **Pops.** A pad that "breathes in again" on each chord (`S_PAD_SWELL`: off-world, the
  lamplight's horns, full bloom's noir) dropped its level to 0.12 in a single sample, which
  popped on every chord change, including the first chord when off-world loads from tide. The
  dip now takes about 12 ms, and the drone's level is smoothed by the sample. The 1010 → 1011
  move renders with no clicks (`ll_render -f 1,0,1,0 -to 1,0,1,1 12`, a new option that moves
  the faders mid-render). A sweep of all 64 one-fader moves shows only drum attacks and saw
  edges.
- **Off-world's bass**: it had no bass line, only the drone's sub, and its arp's rare low notes
  sat at E♭3/E♭4 as a raw saw. Now the root is held through each bar (the doom groove's bass lane,
  no drums), an octave down, sine and triangle: −17.8 dB rms on its own, from −30.5.
- **Tide at ÷8** keeps the ÷4 pace: notes every 4th step, chords stretched ×4, the envelopes,
  the wind's glide and the thickening as at ÷4.
- **Aurora**: the lead the glow and a triangle (0.55/0.45); the wind at half (noise 0.08 →
  0.04), low-passed two octaves and 0.6 softer (`S_WIND_LP`).
- **Glass**: vibes for the koto, an octave up from v6's koto (vibes sit there), sparser (arp
  0.55 → 0.30, rate 5 → 4).
- **Dripping**: the snare heard (muted 0.45, not 1, which left a 22 ms tick under the kick; tone
  0.5, velocity 1.0, the kit up); **dub throws** (`S_DUB_THROW`): now and then a bass note (40%
  off the one, 12% on it) goes into the echo, whose feedback is now 0.68 and its mix 0.6.
- **Room tone**: the reverb level 0.25 → 0.70, a room of 0.8, an echo (6 steps, feedback 0.6,
  mix 0.45) that the crackles and the hum now feed; the hum a little louder (body 0.16).

**What v6 added:**

- **Glag's voices, everywhere they play** (`glag_new2.h`'s `horn_render`, `glag_engine.c`'s
  voices). The **trumpet** and **sax**: a saw through two one-pole low-passes that open with
  the level squared and the velocity, darker up the keyboard (×2^−(note−48)/24, 0.35–1.3),
  capped at 950–2050 Hz (trumpet) or 900–2100 Hz (sax); a scoop up into each note (−0.12 or
  −0.3 semitones, 2^−9t); Glag's attacks (0.22 s or 0.28 s, slower the softer, never longer than
  0.03 + 0.3 × the note), sustain 0.8, a release; vibrato only on long notes, from 0.9 s or half
  the note, growing over 1.5 s, 4.2–5.3 Hz; the trumpet's Harmon mute (a band at 900–1300 Hz)
  and the sax's breath, by the harbor's *character*. The **cello** (new): a bowed saw with
  rosin noise, its two poles opening to 1000–2500 Hz, a body band at 450–1650 Hz, a 0.7 s bow
  and a late vibrato. The **double bass**: sine, 2nd and 3rd (the 3rd fading), the finger's
  thump (noise below 500 Hz, 20 ms), a 0.12-semitone pluck sharp, about 1.8 s of ring. The
  **vibes**: the bar's 4th harmonic fading in 0.35 s (less up high), the motor at 3–7 Hz by the
  character, the low bars ringing longer and the high ones softer. Every **sine is Glag's
  glow**: a 2nd and a −3rd that fade out above about G3, 0.5 dB softer for each semitone
  above C4 (Glag's from E3; from C4 so the page's levels hold), a 70 ms attack. A **koto** is
  the double bass's pluck on the lead.
- **Crackles on the beat.** A share of the crackle (`S_CRK_GRID`) lands on the grid as ghost
  notes, in the groove's gaps (not on its kick, snare, clap or rim) with the grid's swing,
  softer than the brushes and a little louder before a backbeat: soft brushes of noise below
  3 kHz that open into little hisses as time slows. Free vinyl clicks are a third quieter,
  come in over a third of a millisecond and are low-passed; the old click jumped from silence
  in one sample. **Room tone**: a room that comes and goes (about 26 s round, dry most of it)
  and, as it comes, the crackles take a Euclidean form (5 in 16, turned every four bars).
  **Submerged**: the crackles play trap hats, eighths with rolls of 2, 3 or 4 in a step,
  rising or falling, and a clap on 3. **Off-world** and **umbrella** have none.
- **Harbors.** *Wind* quieter, half low-pass from the start, and every step of the time rocker
  glides over a second (all the envelopes do now). *Geiger* loses its woodblock (the rim's
  resonator), tom, open hat and square "harmonica" lead: glow and triangle blips, hats in the
  kit's gaps. **0100 umbrella** replaces raindrops: Glag's *Umbrella Season*, a city pop
  ballad in E♭ at 72 BPM in eighths, the cello singing (the melody writer), vibes comping on
  a slow motor, double bass, brushes; the ballad, diminished ballad, summer letter, turnaround
  and walk-down progressions. *Dripping*: the bass heavier (full level, Glag's fuzz a little,
  the kick lower) and the one drop on a muted snare, not the rim. *Glass*: a koto and the glow
  in **hirajoshi** (a new family, `LL_FAM_JAPAN`: hirajoshi, in, insen, iwato, kumoi), no
  bells, two octaves down. *Aurora* two octaves down. *Fog* Glag's sax, its arp two octaves
  down. *Tide*: as time slows the noise glides further down and quieter, and the drone
  thickens (up to 1.8× its level, its filter 1.5 octaves more open). *Off-world*: no crackle;
  the melody's answers (now 75 %) on a soft low voice, glow and triangle, an octave down: a
  counterpoint. *Lamplight*: Glag's trumpet, the crackle on the beat. *Sequencer*: at ×8 a
  stutter (the lead and comping's last eighth or sixteenth repeated for a step or two, each
  pass faded over 2 ms) and the comping vamping on the a of each beat; at ÷8 the layers weave,
  each in its own Euclidean rhythm (3 in 8, 5 in 13, 4 in 11, 5 in 9) at its own pace,
  cross-fading over 25 ms.
- **Full bloom keeps time as Glag's city pop crosses to its noir** (Glag's D+ shift presets):
  slower than ÷2.8 it crosses to the noir (the relative minor, Aeolian; the minor ballad,
  line cliché, lament, minor i11, bossa and doom progressions; a sax, the upright, the
  Rhodes, brushes, the room wetter; the melody in embers' manner); faster than ×2.8, a brighter
  world (Lydian; the coast, pines, royal road, interchange and sophisticated progressions; the
  melody higher and hooked; Rhodes and vibes). The band never thins and the tempo only eases:
  0.78 of itself at ÷8 (Glag's shifts are 0.72–0.86) and 1.18 at ×8, gliding over 3 s; the
  chords keep their bars; the time envelopes go a third as far.
- **Clicks found and fixed.** The pops in the reported code (full bloom at ÷8) were three
  things: (1) the fractional delay read (chorus, echo, tape): a position a hair below zero
  wrapped to exactly the buffer's length and read one past it, a single sample of whatever
  memory sat there (here a pan gain, 0.707), every so often on every harbor; (2) a note's voice
  taken while it still sounded stopped dead (now its last sample is let go over 3 ms); (3) the
  vinyl click. The code's largest jump went from 0.65 to 0.07, a drum's attack. The kick's own
  click is softer and its level 1.3 (was 1.5, into the limiter).
- **The page:** `LL6` codes (`LL5` codes load as they were), the new columns in the sound
  table, Japanese scales in the settings.

**What v5 added:**

- **A melody writer** (`cfg.melody`, the engine's), after Glag's noir and city pop phrase
  writers (`glag_new2.h`). Each harbor that has one (`LL_HARBOR_MELODY`: embers, fog,
  lamplight, the sequencer and full bloom; open water a little) has a manner: how much space,
  how slow, how sparse, a hook or not, how ornamented, how often it answers, how late, its
  floor and its range. A phrase is a motif (two to seven notes, its long tone on the chord's
  third 35 %, seventh 25 %, fifth 12 % or a colour 28 %, the shape a sigh, an arch, a turn or a
  rise, rhythms from Glag's noir `RN` and city `RC` tables), then the motif again (whole, cut
  short, late, another colour, or a neighbour), then an answer (none, down, up or long), then a
  breath. Avoid notes, a semitone over a chord tone, are left out of the long tones. The
  responder answers a bar later on the comping, an octave lower (not under MIDI 43). Full
  bloom's hook keeps its role and comes back on the I chord. Phrases follow Glag's four-minute
  arc (`KX`/`KY`): sparse at the ends, fullest about two thirds in. The arp steps back while
  the melody plays (its chance ×(1 − 0.85 × melody), its second voice given to the melody).
  Notes carry `LL_EVF_MELODY`, answers `LL_EVF_ANSWER` as well.
- **Noir drums after Glag's brushes and kit director.** Ghost taps between the beats (0.22 on
  the and of 2 and 4, 0.05 elsewhere); sweep and tap accents that rise and fall over a phrase
  (bars ×1, 0.86, 0.94, 0.9), the phrase's last backbeat ×1.15; the brushes thin out with the
  arc; and in a 4-bar phrase, with a chance that grows with the arc, a dropout bar (bar 3, or
  bar 2): the kick, the hats or all but the hats left out. City pop D's backbeat sits 3–9 ms
  late, drifting.
- **Lean.** Lesnoto brass is gone as a sound: no 7/8, no ritardando, no tuba, horn section or
  Lesnoto groove (the sound table is 65 columns, not 68). Its melodies stay, in 1100
  **lamplight**: a muted trumpet over upright and brushes, G harmonic minor, the Lesnoto and
  Glag's minor-ballad progressions, a 66 BPM swung-eighths ballad. Embers and fog lose their
  Rhodes lead (the Rhodes answers). Notes keep their two strongest timbres; the pad has five
  voices, not seven; each kind of note has a cap (lead 6, arp bass 2, bass 2, comping 4).
- **The device's load in Glag's own points** (`ls_load`): each sounding voice at Glag's
  `GL_VCOST` (sine or triangle 1, saw or square 2, Rhodes 1.5, the upright 0.5, a full kit
  14.5, the space 42.5 or 49.5 for a big room ...), and **Glag's governor** (`ls_governor`):
  over 68 points it sheds two voices, the wind, the shapers, the crackle's hats, the second
  timbre, the drone and the comping, in that order, and takes one back only after 1.5 s with
  2 points to spare. v4's table below guessed; v5's figures are in "v5, measured".
- **The wind mellows as time slows:** at ÷4 and ÷8 it turns pink, its band slides down by up
  to 2.5 octaves and opens into a low-pass, a little louder so it stays (its centre 3.3 kHz at
  ×1, 1.5 kHz at ÷4, 740 Hz at ÷8).
- **MIDI from the page.** The page records what plays (the grid's steps, each chord's tones as
  the engine voiced them, the melody, answers, arp, bass, comping and drums) for 10 minutes and
  saves the last 8, 16, 32 or 64 bars, or all of it: a format 1 file at 480 a quarter, a part a
  track, one beat for every two steps in eighths or four in sixteenths, a tempo change where a
  beat moves by 1 % or more, the chords as markers, drums on channel 10 (General MIDI; brush
  sweeps 40, the GM2 brush kit chosen when the brushes lead). In the artifact viewer the save is
  a zip, with a text chart and the patch code beside the `.mid` (the viewer saves no `.mid`); a
  plain copy of the page saves the `.mid` itself. *Copy the chords* puts the chart on the
  clipboard.
- **The page:** a *Device load* cell (points of 68 and what is shed), the melody's part and the
  arc in *Song and melody*, the melody and its answers outlined on the roll, settings for the
  melody and the governor, `LL5` codes (`melody=` and `governor=`; `LL4` codes load without the
  melody), and the 8 new progressions by name.

**What v4 added:**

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

The page's synth renders offline with `web/build/ll_render` (`sh web/build.sh` builds it):
`-harbors` (every harbor, levels, voices and load), `-load` (each layer's points), `-mel`
(the melody's and answers' notes), `-glog` (every drum hit), `-code 'LL5 ...'` (a patch code),
`-o out.wav`.

To regenerate the zeta table:

```bash
python3 firmware/living_lfo/tools/gen_zeta.py
```

## Checklist results

All seven tests pass. The run takes a few seconds.

1. **F2 held.** λ 2.95 gives one fixed note. λ 3.20, 3.50 and 3.555 give 2-, 4- and 8-step
   patterns. λ 3.70 and 3.99 are chaotic. λ 3.835 gives a clean 3-step pattern. All of these
   hold with the deliberate fader jitter on and off. With jitter on, a few notes of the 4- and
   8-step patterns are off (4 of 48 and 2 of 48).

   The 3-step window is λ 3.8284–3.8415. That is F2 raw 0.6735–0.6810, which is **0.75 % of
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
   | One voice | 7,390 | 10,495 (164) | 1.16 % | 1.6 % |
   | Unison | 6,017 | 11,526 (180) | 0.94 % | 1.3 % |
   | Open water | 8,973 | 11,568 (181) | 1.40 % | 2.0 % |
   | Open water, zeta + fold | 9,180 | 12,155 (190) | 1.43 % | 2.0 % |
   | v5: full bloom, its song form and hook | 6,387 | 18,356 (287) | 1.00 % | 1.4 % |
   | v5: lamplight, the melody | 6,256 | 14,637 (229) | 0.98 % | 1.4 % |
   | v5: embers, the melody and answers | 6,245 | 13,884 (217) | 0.98 % | 1.4 % |
   | v4: open water, fading to a scene and back | 8,820 | 18,619 (291) | 1.38 % | 1.9 % |

   (Measured as of v5; Phase 0's first figures were about 20 % lower.) The worst ticks, about
   290 µs, are where a scene's state takes over and where a song section turns. Flash is 50 KB
   with the 16 KB zeta table; RAM is 7.5 KB, most of it the four scenes and their loops. The real cost is the sound: see
   below.

   **Timing:** every event carries a fractional position within its tick. If events fire
   whenever the 100 Hz tick runs, they are up to 10 ms late (5 ms on average; 9.5 ms for
   unison on a 4 Hz grid). If they are placed by that fraction in Glag's 1 ms sub-blocks, they
   are within 1 ms. The brief's "tens of ms" of main-loop jitter doesn't apply on Glag. No
   events were dropped; the most in one tick was 5.
7. **The melody writer (v5).** Embers over 5 minutes: 74 melody notes (0.25 a second), the
   longest rest 23.8 s, MIDI 46–65, 12 answers below the call (mean 49.2 against 55.8), never
   two melody notes at once, the same line from the same seed; full bloom's hook 321 notes;
   lamplight 138; none in room tone or with the setting off.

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

### v12b, CPU: the Glag voices on Glag's own model

`host/run_tests.sh` now also cross-compiles the page's Glag voices (`web/ll_gv.h`, with what it
takes from `ll_synth.c` cut out unchanged) for the M4F. It counts them with the same instruction
weights as Glag's `cpu_count.py` (`host/cpu/gv_harness.c`, `gv_cpu.py`). Each voice plays a
note every 0.4 s, let go after 0.3 s, at about one note sounding.

| Voice | Page port, pts a note (v12 → v12b) | Of which the half-band | Glag's model, its own engine, one channel |
|---|---|---|---|
| music box | 10.8 → 4.6 | 1.9 | +2.5 |
| breath | 6.7 → 4.5 | 1.9 | did not play (GL_VCOST est. 1) |
| flute | 5.8 → 3.8 | 1.9 | did not play (est. 1) |
| ribbon | 5.5 → 5.5 | 1.9 | +1.3 (GL_VCOST, measured: 2) |
| shimmer | 8.7 → 4.6 | 1.9 | did not play (est. 1) |
| organ | 11.6 → 4.1 | 1.9 | +8.9 (a channel of chords) |
| funk bass | 5.7 → 5.7 | 1.9 | +1.9 (GL_VCOST: 1.5) |
| upright | 10.9 → 4.9 | 1.9 | +2.6 (est. 0.5) |

Glag's column is Glag's real engine under its own `cpu_count.py`: the voice alone on channel 0,
the other three muted, minus the all-muted floor of 52.2 % (5 s each). Breath, flute and shimmer
did not sound in its harness piece in that time.

What it means:

- **The device should run Glag's voices in Glag's channel structure, not the page's port.** The
  port's biggest single cost is the 12-tap half-band, run once per voice (1.9 points each). Glag
  runs it once on the mix. Without it the port is 1.9-3.8 points a note: near Glag's figure for
  the monophonic voices (upright 3.0 against 2.6, music box 2.7 against 2.5). It is still twice
  Glag's for the ribbon and funk, where Glag's own loops are leaner than the port's.
- **Glag's estimates for three of these voices were low.** GL_VCOST calls the organ, music box
  and upright "estimates, not measured" at 1.5, 1 and 0.5 points. Its model measures 8.9 (a
  channel of chords, about 2.2 a note), 2.5 and 2.6. The page's governor now charges the
  measured figures. After the governor, every harbor at ÷8, ×1 and ×8 still holds at 49.5-71.5
  points (monolith at ×1 highest, as in v10). Umbrella, with its funk bass and organ, asks 69.2
  at ×1, against about 58 before. Glag holds itself to 68 (about 88 % of the device).
- **The engine is unchanged:** 0.95-1.44 % of the M4F model at 100 Hz (about 2 % at the device's
  1.4×), the worst tick 385 µs (full bloom's song form).

### v5, measured

`web/build/ll_render -harbors -load -t 40` runs the page's synth and the governor over 40 s at
each harbor and in open water (`-load` adds each layer's mean). Points are Glag's, as the device
would run the sound; "before" is the most it asked for, "after" the most once the governor had
shed. The core % is of one core of this computer for the page's synth, 48 kHz.

| Harbor | Core % | Voices avg/max | After (before) | Shed at the end |
|---|---|---|---|---|
| room tone | 1.0 | 0/0 | 52.0 | |
| embers | 3.2 | 7.2/12 | 62.7 | |
| wind | 1.2 | 0/0 | 51.5 | |
| Geiger | 1.4 | 0.7/4 | 64.7 (68.7) | shapers |
| raindrops (v5; umbrella in v6) | 1.0 | 0.6/4 | 45.6 | |
| dripping | 1.6 | 3.6/9 | 56.3 | |
| glass | 1.3 | 1.5/4 | 60.3 | |
| aurora | 1.7 | 7.3/8 | 61.0 | |
| monolith | 3.6 | 6.9/10 | 71.5 | two voices |
| fog | 3.7 | 7.3/12 | 65.5 | |
| tide | 1.6 | 0/0 | 49.5 | |
| off-world | 3.0 | 3.5/6 | 68.0 (74.0) | wind |
| lamplight | 3.2 | 7.3/12 | 56.3 | |
| submerged | 5.1 | 6.2/8 | 67.2 (73.2) | wind, shapers |
| sequencer | 2.3 | 4.8/9 | 68.0 (76.1) | drone, comping |
| full bloom | 2.8 | 6.6/11 | 68.0 (74.1) | drone |
| open water | 2.3 | 6.0/10 | 68.0 (81.0) | drone, hats, wind, shapers |

v4 measured fog at 11.7 % of a core with 18 voices on average (28 at most) and open water at
9.8 %; v5 has fog at 3.7 % with 7 and open water at 2.3 %. The noir harbors, lamplight and the
quiet ones fit without shedding. Monolith's 71.5 is notes still ringing while the caps come
down. The sequencer sheds its comping at its busiest; to keep it there, the sequencer's drone
should go on the device (its engine `body`, 0.45 now). The engine with the melody writer is
about 1 % of the device's processor (`host/run_tests.sh`, the cycle count).

### v11, measured

`ll_render -harbors -t 60`, then `-times -t 40` for the load at ÷8, ×1 and ×8:

```
                    peak  rms dB  clip  NaN groove/s  core %   voices  mel/s  ans/s load (before)  time x1
0000 room tone     0.180   -32.5     0    0      0.0    1.03   0.0/0    0.00   0.00  57.5 ( 57.5)
0001 embers        0.731   -17.7     0    0      1.9    3.25   6.2/10   0.17   0.05  60.0 ( 60.0)
0010 wind          0.278   -29.4     0    0      0.0    1.40   0.0/0    0.00   0.00  51.5 ( 51.5)
0011 Geiger        0.598   -19.9     0    0      8.7    1.54   0.9/4    0.00   0.00  68.0 ( 68.2) shed shapers
0100 umbrella      0.682   -18.0     0    0      4.7    2.24   6.6/11   0.23   0.05  70.7 ( 71.7) shed 2 voices
0101 dripping      0.944   -14.5     0    0      3.2    2.42   7.9/13   0.00   0.00  65.2 ( 65.2)
0110 glass         0.782   -16.3     0    0      0.0    1.83   6.2/8    0.00   0.00  50.5 ( 50.5)
0111 aurora        0.792   -15.9     0    0      0.3    1.83   7.4/8    0.00   0.00  62.0 ( 62.0)
1000 monolith      0.577   -14.9     0    0      0.5    4.08   7.6/10   0.00   0.00  71.5 ( 71.5) shed 2 voices
1001 fog           0.676   -16.7     0    0      2.1    3.66   6.2/9    0.22   0.00  63.0 ( 63.0)
1010 tide          0.413   -20.1     0    0      0.0    1.49   0.0/0    0.00   0.00  49.5 ( 49.5)
1011 off-world     0.763   -13.8     0    0      0.1    2.40   4.8/7    0.15   0.05  68.0 ( 72.0) shed wind,shapers
1100 lamplight     0.725   -16.8     0    0      2.2    2.58   7.5/11   0.30   0.05  58.2 ( 58.2)
1101 submerged     0.718   -16.7     0    0      1.2    2.88   6.6/9    0.00   0.00  67.8 ( 73.3) shed hats,shapers
1110 sequencer     0.944   -15.9     0    0     16.9    2.36   6.4/9    1.40   0.00  68.0 ( 73.1) shed drone
1111 full bloom    0.910   -17.1     0    0     14.2    2.34   6.6/11   1.18   0.05  68.0 ( 74.1) shed drone
```

No clip, no NaN. The funk bass first came out 10 dB too hot (umbrella -13.8 dB); it was brought
down to sit at -19.6 alone. Umbrella costs more than v9's (58.0 then, 70.7 now): the city groove
is Glag's Kit (14.5 points) where the brushes alone were 0.5, and the funk bass 1.5 a note where
the upright was 0.5; it sheds two voices. The highest load at any time is still monolith's 71.5
at ×1 (umbrella 71.4 at ×8, submerged 69.4 at ÷8, the sequencer 69.0 at ÷8 with its two players).
The engine on the M4F is unchanged (`host/run_tests.sh`: 0.95-1.44 %, worst tick 358 us; glass's
walk and wind's mode turns cost nothing measurable). The ported voices' costs are Glag's own
(`GL_VCOST`, a voice's share: the music box, the organ 0.5, the breath and shimmer 0.6, the flute
0.7, the funk bass 1.5, the ribbon 2), estimates by analogy, not run on the nRF52840.

Clicks (the v8 detector, 90 s): umbrella, dripping, wind, aurora, off-world at ÷4: 0. Monolith
at ÷2 12 (v10 16), all on the low saw bass's own edges; at ÷4 and ÷8 0 (v10 1 and 2). The
sequencer at ÷4 2, both in its first half second (v10 6). Geiger at ×4 208 (v10 255): the XOR
crush, as documented in v9.

### v10, CPU

**The engine on a Cortex-M4F** (`host/run_tests.sh`, Unicorn running the ARM build at the M4F's
cycle costs; 3000 ticks a scenario after 500 of warm-up). New scenarios for v8-v10:

```
                              avg cyc  worst cyc   worst us  CPU @100 Hz
v8: Geiger x8, tiers             6931       9820      153.4       1.083%   (x1.4: 1.516%)
v9: full bloom to /2.83, glue    6566      18594      290.5       1.026%   (x1.4: 1.436%)
v10: embers to /2.83, glue       6355      13451      210.2       0.993%   (x1.4: 1.390%)
v9: wind x4, key moves           6580       8186      127.9       1.028%   (x1.4: 1.439%)
v10: monolith, no repeats        6578       9625      150.4       1.028%   (x1.4: 1.439%)
v10: glass, open phrases         6639       9647      150.7       1.037%   (x1.4: 1.452%)
```

The older scenarios are unchanged (0.95-1.44 %, worst tick 358 us in v4's scene fades). The
engine stays at 1-1.5 % of the device at 100 Hz, about 2 % at the device's 1.4x.

**The sound, in Glag's points** (`ll_render -times -t 40` and `-load` runs, the governor on):
at ÷8, ×1 and ×8 every harbor holds at 49.5-71.5 points after the governor (asking at most 85.4
in open water). Monolith at ×1 is the highest single harbor at 71.5 (it sheds two voices).
Through the glue moments: full bloom 68.0 (74.1 asked), embers 60.0, dripping 64.0, submerged
67.9 (73.4 asked), fog 63.0. Geiger at ×8 64.5. Glag holds itself to 68, about 88 % of the
device. The ratchet and zap cost what the rim and tom did (one filter a sample); the glue and
the fills add no voices, only hits on the kit's existing ones. The page's synth itself takes
1-4 % of one core of this computer. These points are the model's estimate by analogy with
Glag's voices: the synth has not run on the nRF52840.

### v9, measured

`ll_render -harbors -t 60`. The sequencer's groove count rises because the rounder lead costs
less and the governor no longer sheds its comping.

```
                    peak  rms dB  clip  NaN groove/s  core %   voices  mel/s  ans/s load (before)  time x1
0000 room tone     0.180   -32.5     0    0      0.0    0.97   0.0/0    0.00   0.00  57.5 ( 57.5) 
0001 embers        0.731   -17.7     0    0      1.9    3.11   6.2/10   0.17   0.05  60.0 ( 60.0) 
0010 wind          0.275   -29.4     0    0      0.0    1.35   0.0/0    0.00   0.00  51.5 ( 51.5) 
0011 Geiger        0.590   -19.5     0    0      9.2    1.46   0.9/4    0.00   0.00  68.0 ( 68.2) shed shapers
0100 umbrella      0.805   -17.1     0    0      2.9    2.10   6.4/10   0.23   0.05  58.0 ( 58.0) 
0101 dripping      0.944   -14.2     0    0      3.2    1.76   3.6/9    0.00   0.00  58.7 ( 58.7) 
0110 glass         0.756   -16.0     0    0      0.0    1.74   6.0/8    0.00   0.00  50.3 ( 50.3) 
0111 aurora        0.843   -17.5     0    0      0.0    1.68   6.6/8    0.00   0.00  59.0 ( 59.0) 
1000 monolith      0.579   -14.8     0    0      0.5    3.85   7.6/10   0.00   0.00  71.5 ( 71.5) shed 2 voices
1001 fog           0.749   -16.4     0    0      2.2    3.39   6.2/9    0.22   0.00  63.0 ( 63.0) 
1010 tide          0.412   -20.1     0    0      0.0    1.42   0.0/0    0.00   0.00  49.5 ( 49.5) 
1011 off-world     0.739   -13.8     0    0      0.1    2.25   4.8/7    0.15   0.05  68.0 ( 72.0) shed wind,shapers
1100 lamplight     0.707   -17.2     0    0      1.8    2.43   6.2/9    0.30   0.05  57.5 ( 57.5) 
1101 submerged     0.704   -16.6     0    0      1.2    2.72   6.6/9    0.00   0.00  67.8 ( 73.3) shed hats,shapers
1110 sequencer     0.944   -15.6     0    0     18.8    2.28   6.8/9    1.40   0.00  68.0 ( 73.1) shed drone
1111 full bloom    0.944   -17.0     0    0     14.2    2.26   6.6/11   1.18   0.05  68.0 ( 74.1) shed drone
0000 open water    0.749   -19.0     0    0      3.1    2.14   7.6/11   0.27   0.05  71.0 ( 85.2) shed drone,hats,shapers,lead2
```

Clicks (the v8 detector): none at tide ×1 and ÷8, off-world ÷4 and ÷8 (its twinkles),
submerged, fog ÷4, lamplight, wind ×4, full bloom at ÷2.83 (through its glue), or across the move
to submerged. The sequencer at ÷8 shows two in its first half second. Monolith's bass shows ten at
32-34 s, as in v8: its driven saw's corners on a loud note. Geiger at ×8 shows 67 in 30 s (v8: 25):
one-sample steps from its XOR crush on the louder kit (its crunch by design; ×1 and ×2.83 match
v8's count).

### v8, measured

`ll_render -harbors -t 60`. Melody rates fall where the noir now rests between phrases. Room
tone is louder by its hammer; glass is up 9 dB after the vibes move down two octaves.

```
                    peak  rms dB  clip  NaN groove/s  core %   voices  mel/s  ans/s load (before)  time x1
0000 room tone     0.180   -32.5     0    0      0.0    0.97   0.0/0    0.00   0.00  57.5 ( 57.5) 
0001 embers        0.671   -17.3     0    0      2.1    3.30   6.2/10   0.17   0.05  60.0 ( 60.0) 
0010 wind          0.262   -29.6     0    0      0.0    1.66   0.0/0    0.00   0.00  51.5 ( 51.5) 
0011 Geiger        0.590   -19.5     0    0      9.2    1.51   0.9/4    0.00   0.00  68.0 ( 68.2) shed shapers
0100 umbrella      0.805   -17.1     0    0      2.9    2.13   6.4/10   0.23   0.05  58.0 ( 58.0) 
0101 dripping      0.944   -14.2     0    0      3.2    1.85   3.6/9    0.00   0.00  58.7 ( 58.7) 
0110 glass         0.756   -16.0     0    0      0.0    1.80   6.0/8    0.00   0.00  50.3 ( 50.3) 
0111 aurora        0.843   -17.5     0    0      0.0    1.87   6.6/8    0.00   0.00  59.0 ( 59.0) 
1000 monolith      0.577   -14.9     0    0      0.5    4.36   7.6/10   0.00   0.00  71.5 ( 71.5) shed 2 voices
1001 fog           0.758   -16.5     0    0      2.2    3.79   6.2/9    0.22   0.00  63.0 ( 63.0) 
1010 tide          0.344   -22.2     0    0      0.0    2.16   0.0/0    0.00   0.00  49.5 ( 49.5) 
1011 off-world     0.782   -13.6     0    0      0.1    2.32   4.8/7    0.15   0.05  68.0 ( 72.0) shed wind,shapers
1100 lamplight     0.730   -16.0     0    0      3.5    2.63   6.3/10   0.37   0.05  57.0 ( 57.0) 
1101 submerged     0.697   -17.1     0    0      1.2    2.99   6.6/8    0.00   0.00  67.8 ( 73.3) shed hats,shapers
1110 sequencer     0.944   -15.6     0    0     14.9    2.68   4.8/9    1.40   0.00  68.0 ( 76.1) shed drone,comp
1111 full bloom    0.944   -16.9     0    0     14.4    2.74   6.6/11   1.18   0.05  68.0 ( 74.1) shed drone
0000 open water    0.678   -18.8     0    0      3.5    2.27   7.2/11   0.30   0.00  70.9 ( 84.1) shed drone,comp,hats,shapers,lead2
```

Clicks (a second-difference detector, 0.03 over 10× the local level): none at the noir harbors,
dripping, fog at ÷8 to ×8, room tone at ×8, or across the moves 1101→1001, 1101→1100, 1111→1101 and
0110→0111. Geiger's detections are its own 1–2 ms attacks and match v7 exactly.

### v7, measured

`ll_render -harbors -t 60`, as below for v6. Full bloom at ÷8 (`-times`) now plays its noir at 70 BPM in
eighths: groove 4.8 hits/s (v6: 10, double time), melody 0.33 notes/s.

```
                    peak  rms dB  clip  NaN groove/s  core %   voices  mel/s  ans/s load (before)  time x1
0000 room tone     0.066   -35.2     0    0      0.0    1.36   0.0/0    0.00   0.00  57.5 ( 57.5) 
0001 embers        0.800   -16.1     0    0      3.2    2.67   6.3/12   0.22   0.10  61.2 ( 61.2) 
0010 wind          0.248   -27.5     0    0      0.0    1.48   0.0/0    0.00   0.00  51.5 ( 51.5) 
0011 Geiger        0.590   -19.5     0    0      9.2    1.79   0.9/4    0.00   0.00  68.0 ( 68.2) shed shapers
0100 umbrella      0.864   -15.0     0    0      4.2    3.03   8.7/12   0.55   0.00  58.9 ( 58.9) 
0101 dripping      0.803   -16.1     0    0      3.0    2.41   3.6/9    0.00   0.00  58.5 ( 58.5) 
0110 glass         0.504   -25.2     0    0      0.0    2.27   6.0/8    0.00   0.00  56.3 ( 56.3) 
0111 aurora        0.863   -16.7     0    0      0.0    1.85   7.1/8    0.00   0.00  59.0 ( 59.0) 
1000 monolith      0.548   -15.1     0    0      0.5    4.97   7.6/10   0.00   0.00  71.5 ( 71.5) shed 2 voices
1001 fog           0.839   -15.3     0    0      2.8    3.59   6.4/12   0.22   0.10  64.2 ( 64.2) 
1010 tide          0.381   -22.2     0    0      0.0    1.51   0.0/0    0.00   0.00  49.5 ( 49.5) 
1011 off-world     0.694   -13.9     0    0      0.1    2.69   4.3/8    0.18   0.05  68.0 ( 73.0) shed wind,shapers
1100 lamplight     0.849   -15.7     0    0      5.0    2.21   7.2/13   0.48   0.13  55.4 ( 55.4) 
1101 submerged     0.904   -19.2     0    0      1.0    4.68   6.4/8    0.00   0.00  67.2 ( 73.2) shed wind,shapers
1110 sequencer     0.944   -15.6     0    0     14.9    2.03   4.8/9    1.40   0.00  68.0 ( 76.1) shed drone,comp
1111 full bloom    0.944   -16.9     0    0     14.4    2.21   6.6/11   1.18   0.05  68.0 ( 74.1) shed drone
0000 open water    0.619   -19.0     0    0      3.2    2.47   6.5/11   0.58   0.00  69.0 ( 81.5) shed drone,hats,shapers,lead2
```

### v6, measured

`ll_render -harbors -t 60` (a minute at each corner, ×1; load in Glag's points of 68, before
the governor in brackets):

```
                    peak  rms dB  clip  NaN groove/s  core %   voices  mel/s  ans/s load (before)  time x1
0000 room tone     0.069   -35.4     0    0      0.0    1.23   0.0/0    0.00   0.00  50.5 ( 50.5) 
0001 embers        0.800   -16.1     0    0      3.2    3.60   6.3/12   0.22   0.10  61.2 ( 61.2) 
0010 wind          0.248   -27.5     0    0      0.0    1.52   0.0/0    0.00   0.00  51.5 ( 51.5) 
0011 Geiger        0.590   -19.5     0    0      9.2    1.57   0.9/4    0.00   0.00  68.0 ( 68.2) shed shapers
0100 umbrella      0.857   -15.1     0    0      5.4    3.19   8.1/12   0.38   0.10  58.8 ( 58.8) 
0101 dripping      0.803   -16.4     0    0      3.0    2.69   3.6/9    0.00   0.00  58.5 ( 58.5) 
0110 glass         0.727   -20.7     0    0      0.0    2.51   5.6/8    0.00   0.00  53.2 ( 53.2) 
0111 aurora        0.874   -17.0     0    0      0.0    2.72   7.1/8    0.00   0.00  61.0 ( 61.0) 
1000 monolith      0.548   -15.1     0    0      0.5    5.64   7.6/10   0.00   0.00  71.5 ( 71.5) shed 2 voices
1001 fog           0.839   -15.3     0    0      2.8    4.02   6.4/12   0.22   0.10  64.2 ( 64.2) 
1010 tide          0.381   -22.2     0    0      0.0    2.30   0.0/0    0.00   0.00  49.5 ( 49.5) 
1011 off-world     0.715   -16.7     0    0      0.0    3.00   3.3/6    0.18   0.05  68.0 ( 74.0) shed wind
1100 lamplight     0.849   -15.7     0    0      5.0    2.57   7.2/13   0.48   0.13  55.4 ( 55.4) 
1101 submerged     0.904   -19.2     0    0      1.0    5.48   6.4/8    0.00   0.00  67.2 ( 73.2) shed wind,shapers
1110 sequencer     0.944   -15.6     0    0     14.9    2.63   4.8/9    1.40   0.00  68.0 ( 76.1) shed drone,comp
1111 full bloom    0.944   -16.9     0    0     14.4    2.96   6.6/11   1.18   0.05  68.0 ( 74.1) shed drone
0000 open water    0.604   -19.6     0    0      3.1    3.00   7.1/11   0.47   0.05  68.0 ( 82.0) shed drone,comp,hats,shapers
```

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
