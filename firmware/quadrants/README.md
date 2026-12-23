# Quadrants

An arpeggiating instrument for the SP-1 on Glag's voices. "Quadrants" is a working name.

The plan is four quadrants of four presets: arps, unusual percussion, manipulated textures and
punch-in effects. Each quadrant is one Glag channel with a fixed share of the CPU. **Stage 1 is
one arp preset**, built as firmware before a second one is written.

Notes are made, bent and played inside the instrument. No MIDI comes in or goes out over USB.

Nothing here has been run on a device, and nobody has listened to it.

## The preset: Clashing loops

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
| F1 | the arp: one sparse loop, then two, then three, then octave leaps and double hits |
| PLAY | start / stop |
| •• + PLAY | roll new loops, key and chords |
| FFWD / RWD | tempo, 4 BPM a press, 40-120 |
| VOL | output level |
| T4 held | the audio load, averaged over a second, as a number on the lights |
| T3 held | the worst 2 ms block of the last five seconds, the same way |
| •• held 3 s | power (the shell's gesture) |

F2-F4, T1 and T2 do nothing yet.

**Reading the number.** The track lights are the tens and the play lights the ones. From the left,
the lights are worth 8, 4, 2 and 1. Track 0110 and play 0011 is 63%. The page has a decoder.

**The other lights.** T1 flashes with the arp. The first three play lights are the three loops, each
brighter with its wave. The fourth is the beat.

## Flashing

1. Open <https://solderless.engineering> in Chrome or Edge.
2. Hold **T1 + T4** while you plug in USB-C.
3. Choose `device/release/quadrants-sp1.bin` and flash it.

The image never writes to the bootloader (`check_image.py` checks this), so the same steps put
Glag or Wakes back. Never run any eMMC format script.

## The CPU budget

A point is 1% of the 64 MHz CPU on the cycle model. Glag keeps itself to 68. The shares are in
`host/budget.json`, and `host/measure.sh` fails when a preset goes over its own.

| | Share | Measured |
|---|---|---|
| Space, output and the composer | 44 | 39.6 |
| Arps | 8 | 7.4 to 8.0 over four rolls at full; 7.9 at half |
| Percussion | 7 | |
| Textures | 5 | |
| Effects | 4 | |

The whole instrument averages 47.0 to 47.5 points at full, and its worst 2 ms block is 61. A Seq
note still ringing costs 2 points, so the notes get shorter as the arp gets busier.

The model is a floor. Glag calibrated it against Plaits on real SP-1s, which ran at 1.25-1.65x.
The T4 number is there to find this instrument's own ratio.

Firmware: 373 KB of flash (41%), 234,732 of 262,144 B of RAM (90%).

## Files

| File | What it is |
|---|---|
| `quadrants.c`, `.h` | the notes: loops, waves, chords, controls |
| `qd_glag.c` | Glag, with this instrument's options (none). The page, the cycle count and the firmware all compile this file |
| `web/` | the page: `sh web/build.sh` |
| `host/measure.sh` | the cycle count against the budget, about a minute |
| `host/render.c` | a WAV file and its levels |
| `device/app/` | the firmware's controls and lights. The board, power, USB and audio come from `../living_lfo/device`, used in place |

`quadrants.c` is new. The Living LFO's composer is built around its 16 harbors, which this
instrument does not have.

## Building the firmware

Set up the west workspace as `../living_lfo/device/README.md` says, then:

```
west build -p always -b stem_player <this repo>/firmware/quadrants/device/app -- -DBOARD_ROOT=<this repo>/firmware/living_lfo/device
python3 <this repo>/firmware/living_lfo/device/tools/ci/check_image.py build --name quadrants-sp1
```
