# Quadrants

An arpeggiating instrument for the SP-1 on Glag's voices. "Quadrants" is a working name.

The plan is four quadrants of four presets: arps, unusual percussion, manipulated textures and
punch-in effects. Each quadrant is one Glag channel with a fader and a fixed share of the CPU.
**Stage 3 has two of them**: the arps on F1 and percussion on F2.

Notes are made, bent and played inside the instrument. No MIDI comes in or goes out over USB.

Stages 1 and 2 have run on an SP-1. Stage 3 has not yet, and its percussion has not been heard by
anyone: its levels were set by measuring them.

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

## The percussion presets

Three lines each, tuned to the chords the arps play. F2 at the bottom is silence. Then the lines come
in one after another, and the upper half makes them stranger. The percussion has its own dice, so a
seed gives the same arps as it did before there was any.

| | Preset | Voice | What it does |
|---|---|---|---|
| 1 | Ratchets and zaps | Kit | a low thump on the chord's root; bursts of 3 to 11 hits on a tuned string drum or the snare's wires, each gap shorter than the last; synced saws sweeping down. High up, some bursts slow down instead and some zaps break up into noise |
| 2 | Tissue and clank | Kit | a struck pipe in seven eighths; tissue paper stroked over a microphone for 1 to 6 sixteenths; a soft tuned skin in five. High up, a shaker between the strokes and one-bit pipes |
| 3 | Sparse gongs | Gong | a low gong at most once a bar, a higher one at most every dotted half; the pair repeats every 60 bars. High up, mallet rolls that swell into the low one |
| 4 | Chaotic clicks | Perc | the rhythm is x = r x (1 - x), once a sixteenth, and F2 is r: two values low down, chaos past two fifths. Wood follows one number, a tabla a second, and glass rings where they come close |

Hits wait their turn, one every 2 ms, because setting several up in one block would make it a long one.

## Controls

| Control | What it does |
|---|---|
| F1 | the arp: one sparse line, then two, then three, then wilder |
| F2 | the percussion: silent, then one line, two, three, then stranger |
| •• + T1 | the next arp preset; the lights above T1-T4 show which for a second |
| •• + T2 | the next percussion preset, the same way |
| •• + T4 | the light reverb and output (one light comes on) or Glag's own (four), to compare |
| PLAY | start / stop |
| •• + PLAY | roll new lines, key and chords |
| FFWD / RWD | tempo, 4 BPM a press, 40-120 |
| VOL | output level |
| T4 held | the audio load, averaged over a second, as a number on the lights |
| T3 held | the worst 2 ms block of the last five seconds, the same way |
| •• held 3 s | power (the shell's gesture) |

F3 and F4 do nothing yet, nor do T1 and T2 on their own.

**Reading the number.** The lights above T1-T4 are the tens, worth 8, 4, 2 and 1 from the left.
The side lights, which usually show the battery, are the ones: 8 at the •• end, 1 next to PLAY.
0110 above and 0011 on the side is 63%. The page has a decoder.

**The other lights.** T1's light flashes with the arp, T2's with the percussion. From the •• end, the first three side lights
are the arp's three lines, each brighter with its wave. The fourth is the beat.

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
| Arps | 12 | Clashing loops 8.5, Two players 6.2, Bouncing 9.7, Slow strums 11.4 |
| Percussion | 7 | Ratchets and zaps 6.8, Tissue and clank 5.9, Sparse gongs 5.9, Chaotic clicks 3.5 |
| Textures | 5 | |
| Effects | 4 | |

Each figure is the highest of three runs of 10 s: the fader at half, and two rolls at full. The arps
are measured with F2 down; they cost 0.3 more than in stage 2, which is the silent percussion. The
percussion's figure is what it adds to Slow strums with F1 up. That pair with Ratchets, the heaviest,
averages 49.8 points, and its worst 2 ms block is 59.8. At the 1.45 below it should read about 72 on
an SP-1. Tempo hardly matters: Slow
strums cost the same at 40 and 120 BPM, Clashing loops 4 points more at 120.

**On hardware.** T4's average on an SP-1:

| Preset | Model | SP-1 | Ratio |
|---|---|---|---|
| Slow strums, F1 at full, light reverb and output | 42.7 | 62 | 1.45 |
| The same with Glag's own | 50.6 | 72 and 74 | 1.42 to 1.46 |
| Clashing loops (stage 1; tens only, F1 not confirmed) | 47.6 | 50-59 | 1.05-1.24 |

The model had put the light version at 62, so it holds for this instrument.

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

All of it is off unless the options are defined, and the Living LFO's Glag compiles to the same
machine code as before.

Firmware: 387 KB of flash (42%), 235,500 of 262,144 B of RAM (90%).

## Files

| File | What it is |
|---|---|
| `quadrants.c`, `.h` | the core: the clock, chords, waves, notes on and off, presets |
| `arps.c` | the four arp presets |
| `percs.c` | the four percussion presets |
| `qd_core.h` | what the core gives a quadrant |
| `qd_glag.c` | Glag, with this instrument's options. The page, the cycle count and the firmware all compile this file |
| `web/` | the page: `sh web/build.sh` |
| `host/measure.sh` | the cycle count against the budget: about 85 s for the arps, 100 s for the percussion, on 4 cores. `measure.sh OUT "4" ""` does one preset |
| `host/render.c` | a WAV file and its levels |
| `device/app/` | the firmware's controls and lights. The board, power, USB and audio come from `../living_lfo/device`, used in place |

`quadrants.c`, `arps.c` and `percs.c` are new. The Living LFO's composer is built around its 16 harbors, which this
instrument does not have.

## Building the firmware

Set up the west workspace as `../living_lfo/device/README.md` says, then:

```
west build -p always -b stem_player <this repo>/firmware/quadrants/device/app -- -DBOARD_ROOT=<this repo>/firmware/living_lfo/device
python3 <this repo>/firmware/living_lfo/device/tools/ci/check_image.py build --name quadrants-sp1
```
