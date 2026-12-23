# Quadrants

An arpeggiating instrument for the SP-1 on Glag's voices. "Quadrants" is a working name.

The plan is four quadrants of four presets: arps, unusual percussion, manipulated textures and
punch-in effects. Each quadrant is one Glag channel with a fixed share of the CPU. **Stage 2 is
the whole arps quadrant**: four presets, switched with •• + T1.

Notes are made, bent and played inside the instrument. No MIDI comes in or goes out over USB.

Stages 1 and 2 have run on an SP-1. Nobody has reported how the presets sound.

## The arp presets

Every preset is three lines on one Glag channel, walking the same chords. F1 brings the lines in
one after another, then makes them wilder. A slow wave on each line moves its loudness and, by
preset, how many notes it plays, how high it goes or how slowly it strums. Changing preset keeps
the roll: the same key and chords, new lines.

| | Preset | Voice | What it does |
|---|---|---|---|
| 1 | Clashing loops | Seq | loops of 16, 7 and 5 steps, below |
| 2 | Two players | Marimba | one twelve-step pattern twice. The second player pulls ahead over 2 to 8 rounds, locks one step further on, waits, and moves again. A third line sounds an octave up where both land on the same note. The pattern only changes when they are together |
| 3 | Bouncing | Koto | balls dropped every 16, 14 and 20 sixteenths (half as often below F1 0.35). Each gap is 0.72 to 0.85 of the last until it buzzes and stops. Near the top of F1, some run backwards |
| 4 | Slow strums | Harp | a chord rolled over 5 to 8 notes, a second hand answering halfway, often the other way, and a loop of five high dotted eighths over them |

### Clashing loops

Three loops run on one clock:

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

## Controls

| Control | What it does |
|---|---|
| F1 | the arp: one sparse line, then two, then three, then wilder |
| •• + T1 | the next arp preset; the lights above T1-T4 show which for a second |
| •• + T4 | the light reverb and output (one light comes on) or Glag's own (four), to compare |
| PLAY | start / stop |
| •• + PLAY | roll new lines, key and chords |
| FFWD / RWD | tempo, 4 BPM a press, 40-120 |
| VOL | output level |
| T4 held | the audio load, averaged over a second, as a number on the lights |
| T3 held | the worst 2 ms block of the last five seconds, the same way |
| •• held 3 s | power (the shell's gesture) |

F2-F4, T1 and T2 do nothing yet.

**Reading the number.** The lights above T1-T4 are the tens, worth 8, 4, 2 and 1 from the left.
The side lights, which usually show the battery, are the ones: 8 at the •• end, 1 next to PLAY.
0110 above and 0011 on the side is 63%. The page has a decoder.

**The other lights.** T1's light flashes with the arp. From the •• end, the first three side lights
are the three lines, each brighter with its wave. The fourth is the beat.

## Flashing

1. Open <https://solderless.engineering> in Chrome or Edge.
2. Hold **T1 + T4** while you plug in USB-C.
3. Choose `device/release/quadrants-sp1.bin` and flash it.

The image never writes to the bootloader (`check_image.py` checks this), so the same steps put
Glag or Wakes back. Never run any eMMC format script.

## The CPU budget

A point is 1% of the 64 MHz CPU on the cycle model. The total is **60**: at the 1.46 below, that is 88%
on the device, where Glag starts dropping notes. The shares are in `host/budget.json`, and
`host/measure.sh` fails when a preset goes over its own.

| | Share | Measured |
|---|---|---|
| Space, output and the composer | 32 | 31.6 |
| Arps | 12 | Clashing loops 8.1, Two players 5.9, Bouncing 9.3, Slow strums 11.1 |
| Percussion | 7 | |
| Textures | 5 | |
| Effects | 4 | |

Each arp's figure is the highest of three runs of 10 s: F1 at half, and two rolls at full. The whole
instrument averages 38 to 43 points, and its worst 2 ms block is 54.6. Tempo hardly matters: Slow
strums cost the same at 40 and 120 BPM, Clashing loops 4 points more at 120.

**On hardware.** T4's average on an SP-1, before the light reverb:

| Preset | Model | SP-1 | Ratio |
|---|---|---|---|
| Slow strums, F1 at full, 120 BPM | 50.6 | 74 | 1.46 |
| Clashing loops (stage 1; tens only, F1 not confirmed) | 47.6 | 50-59 | 1.05-1.24 |

The light version has not been read on a device yet. At the same ratio Slow strums would read about 62.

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

All of it is off unless the options are defined, and the Living LFO's Glag compiles to the same
machine code as before.

Firmware: 387 KB of flash (42%), 234,604 of 262,144 B of RAM (89%).

## Files

| File | What it is |
|---|---|
| `quadrants.c`, `.h` | the core: the clock, chords, waves, notes on and off, presets |
| `arps.c` | the four arp presets |
| `qd_core.h` | what the core gives a quadrant |
| `qd_glag.c` | Glag, with this instrument's options. The page, the cycle count and the firmware all compile this file |
| `web/` | the page: `sh web/build.sh` |
| `host/measure.sh` | the cycle count against the budget, 70 s for all four presets on 4 cores |
| `host/render.c` | a WAV file and its levels |
| `device/app/` | the firmware's controls and lights. The board, power, USB and audio come from `../living_lfo/device`, used in place |

`quadrants.c` and `arps.c` are new. The Living LFO's composer is built around its 16 harbors, which this
instrument does not have.

## Building the firmware

Set up the west workspace as `../living_lfo/device/README.md` says, then:

```
west build -p always -b stem_player <this repo>/firmware/quadrants/device/app -- -DBOARD_ROOT=<this repo>/firmware/living_lfo/device
python3 <this repo>/firmware/living_lfo/device/tools/ci/check_image.py build --name quadrants-sp1
```
