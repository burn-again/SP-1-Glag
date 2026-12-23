# The device budget, measured: every piece, its RAM and its CPU

The whole device build was cross-compiled for the SP-1's nRF52840 (Cortex-M4F, 64 MHz, 256 KB RAM):
- the Living LFO engine;
- the lean synth;
- 0001's glue;
- Glag with piece 185.

The flags were the device configuration's (`GL_DEMO_PIECES GL_NO_HAZE_RAM GL_NO_REVERSE_RAM GL_NO_XP_RAM LL_LEAN LL_DEVICE`, `-O2`, LTO). It ran under the same cycle model as `host/cpu` (Glag's `cpu_count.py` weights).

Each block's cycles go to the piece of code it belongs to, inlined code included.

The scenarios:
- every harbor at ×1;
- 0001, dripping, aurora and full bloom at ×8;
- the sequencer at ÷8.

Each scenario ran 10 s unweighed, then counted 5 s.

The tools are `host/cpu/dev_harness.c`, `dev_cpu.py`, `dev_group.py` and `dev_run.sh` (`sh host/cpu/dev_run.sh OUTDIR`).

CPU figures are per cent of the 64 MHz CPU on the model. The model is a floor: Glag calibrated it against Plaits on real SP-1s, which ran at 1.25–1.65× it. Glag holds itself to 68 points, about 88 % of the device, with a governor behind it.

**Sanity check.** Glag alone at 0001 measures 64 points, in line with Glag's own figures.

## The headline

| | Glag | the synth and the rest | total (avg) | worst 10 ms |
|---|---|---|---|---|
| room tone (0000) | 37.5 | 329 | 366 | 373 |
| Lesnoto Brass (0001) | 64.0 | 438 | 502 | 538 |
| monolith (1000) | 37.7 | 603 | 641 | 662 |
| fog (1001) | 37.7 | 664 | 702 | 749 |
| submerged (1101) | 37.7 | 708 | 746 | 788 |

All 16 harbors at ×1 run from 332 % (aurora) to 746 % (submerged) of the CPU. The budget is about 68.

**The page's synth, as written, needs 3.5 to 11 times the SP-1.** Glag's part fits.

The earlier CPU table in the README was an estimate by analogy with Glag's voices, and it was wrong for this synth. The synth renders every voice, oscillator and filter at 48 kHz, sample by sample. Glag runs its voices at 24 kHz in four channels.

## Every piece, heaviest first

Ranked by its worst case across the 21 scenarios. RAM is bss + data from the linked image.

| # | piece | CPU: worst (where) | median of 16 harbors | least | RAM |
|---|---|---|---|---|---|
| 1 | synth: note voices (oscillators, filter, envelope per note, 48 kHz) | 383 (umbrella) | 222 | 41 | 13.6 KB (16 slots × 848 B) |
| 2 | synth: drone / pad (25 oscillators, 2 filters, tide's saw sub) | 217 (tide) | 105 | 6 | 0.4 KB |
| 3 | synth: its kit | 79 (sequencer) | 21 | 13 (idle) | 1.2 KB |
| 4 | synth: crackles and hats (16 crackles looped every sample) | 47 (0001 ×8) | 33 | 29 (idle) | 1.0 KB |
| 5 | synth: drive, lo-fi, leveler, glue on its mix (48 kHz) | 32 (lamplight) | 24 | 18 | <0.1 KB |
| 6 | synth: control (every ms) | 32 (lamplight) | 16 | 16 | 2.1 KB |
| 7 | 0001 glue: a gain in double precision, per sample | 30 | 29 | 28 | 0.8 KB |
| 8 | Glag: render mix and output (compressor, clip, half-band) | 23 (0001 ×8) | 11 | 11 | 4 KB |
| 9 | synth: wind (noise, filters) | 20 (room tone) | 2 | 1 | <0.1 KB |
| 10 | synth: per-sample bookkeeping (mutes, weave) | 16 | 16 | 15 | 0 |
| 11 | Glag: reverb | 13 | 13 | 13 | 33.3 KB |
| 12 | Glag: its kit (0001) | 10 | 0 | 0 | 3.9 KB |
| 13 | Glag: Lesnoto voices (its four channels) | 10 (0001) | 3 | 3 | 42 KB (CH 35, XD 5, tables 2) |
| 14 | Glag: control and the rest | 10 | 5 | 5 | 17.9 KB (the 16 KB sine table, shared with the synth since v21) |
| 15 | synth: rain flutter | 8 (wind) | 4 | 3 | 0 |
| 16 | lean: 48 to 24 kHz into Glag | 6 | 6 | 6 | 0.8 KB |
| 17 | synth: stutter (lead and comping) | 5.5 | 5.3 | 5.3 | 16.4 KB |
| 18 | synth: control from the engine (every 10 ms) | 5.3 | 5.3 | 5.0 | in 6 |
| 19 | 0001: stutter ring | 5.1 | 5.1 | 5.1 | 16.4 KB |
| 20 | Glag: tape echo | 3.3 | 3.3 | 3.3 | 65.5 KB |
| 21 | synth: siren | 3.2 (dripping ×8) | 0.7 | 0.2 | 0 |
| 22 | Glag: echo and reverb routing | 2.3 | 2.3 | 2.3 | in 14 |
| 23 | the Living LFO engine (living_lfo.c, 100 Hz) | 1.2 | 1.1 | 1.1 | 6.9 KB (its state) |
| 24 | synth: hammer | 0.8 | 0.8 | 0.7 | 0 |
| 25 | audio buffers and events (the harness's, standing in for the I2S buffers) | – | – | – | 4.8 KB |
| 26 | stack (measured, deepest reach) | – | – | – | 2.8–3.1 KB |
| 27 | Zephyr, drivers, its own stacks (from Glag's device build: 189 KB less its engine's 168) | – | – | – | about 21 KB |

**RAM total** (KB here is 1,000 bytes; the chip has 262,144). The linked image's static RAM is 241,982 B, plus 3,080 B of stack, giving 245,062 B before Zephyr. With about 21,500 B for Zephyr that is about 266,500 B: some 4 KB over the chip.

v21's README table said 235.0 KB. That figure left out the engine's state (6.9 KB) and the audio buffers (4.8 KB). LTO also dropped about 4.8 KB the objects had held (among them the part editor's table, never written in the harness, and a ring of Glag's this configuration never reaches).

## The cuts, in order of what they buy

**1. Free: no sound changes.**
- **Don't render the synth while 0001 holds it at zero weight.** At the 0001 corner the synth renders everything and `lean_feed` then multiplies it by zero. This saves about 430 points at 0001, leaving Glag's 64.
- **0001's gain in float, not double** (`ll_glag.c`, the render.js match). Saves about 28 points everywhere.
- **Skip what is silent.** The crackle loop with no crackle sounding saves about 29 points idle. The kit with no drum ringing saves about 13 idle. The per-sample bookkeeping, done per millisecond, saves about 15.
- Together these come to about 85 points at every harbor but 0001. It still leaves 250 to 650.

**2. The synth at 24 kHz, as Glag runs** (a small sound change: nothing above 12 kHz).
- It halves every per-sample piece of the synth.
- It feeds Glag directly, so no decimation is needed.
- Harbors would then sit at roughly 130 to 330 points, still 2 to 5 times the budget.

**3. The pad: 25 oscillators to 10** (two a tone, not five, or one wavetable a tone). About −60 % of piece 2; tide's 217 becomes about 45 after cut 2.

**4. The note voices onto Glag's voices, in Glag's channels.**
- This is the one that decides it: piece 1 alone is 41 to 383 points.
- v12b's table measured Glag's voices at 2 to 5 points a note on the same model. The page's port costs more because it runs a half-band per voice.
- In Glag's structure, with its space and output at about 37 points, a harbor gets about 30 points of voices: 6 to 10 notes at once, as Glag's pieces have.
- RAM: the synth's slots (13.3 KB) and its stutter (16 KB) go; Glag's channels already hold voices. That brings the total to about 212 KB plus Zephyr, which fits.

**v21's three extra memory cuts are not worth making on their own now:**
- the synth's stutter at 85 ms;
- 0001's sends folded into one;
- fewer synth voices.

Cut 4 removes the synth's stutter and slots entirely, and nothing short of cuts 1 to 4 brings the CPU into range.

## What it means

The device cannot run the page's synth. It can run:
- the Living LFO engine (1 point), composing;
- Glag (37 points for its space and output, 2 to 5 a note), sounding.

Each harbor needs re-expressing as Glag voices, a kit and a space. 0001 is already there.

The lean page is a fair preview of the space and output. It is not a preview of the device's voices.

## v23: the build for hardware

The cuts above were made in v22 and v23. A firmware image now builds:
`device/release/living-lfo-sp1.bin`. `device/README.md` has each cut with what it buys and
what it changes, and the measurements.

| Item | v23 figure |
|---|---|
| RAM | 258,028 B of 262,144 (98.4%), Zephyr included |
| Flash | 684,680 B (75%) |
| CPU, average away from 0001 | 100-116% in the model |
| CPU, with the synth's textures shed | 64-92% in the model; the device sheds them by itself above 90% load |
| CPU, Lesnoto (0001) | 78% |

