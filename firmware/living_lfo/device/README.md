# Living LFO on the SP-1 (v23)

A firmware image for the SP-1 that plays the Living LFO: `release/living-lfo-sp1.bin`.

It is Glag's SP-1 firmware with one part swapped. Glag's firmware supplies the board, power,
watchdog, standby, battery, controls, LEDs, USB and audio (`app/src/sp1_*`, from Worldwave/Wakes,
MIT). It comes from this repository's `claude/practical-edison-o5b3wk` branch. `app/src/ll_dev.c`
replaces Glag's controls (`glag_ui.c`) and makes the same `glui_*` calls that `main.c` makes.
The audio thread calls `ll_dev_render()` in place of `gl_render()`. What renders is the lean
device build:

- the Living LFO engine (`../living_lfo.c`);
- the lean synth (`../web/ll_synth.c`, with `LL_LEAN LL_DEVICE`);
- harbor 0001's glue (`../web/ll_glag.c`);
- the vendored Glag engine (`../glag`).

Every harbor except 0001 is played by Glag's own voices. Harbor 0001 is Lesnoto Brass.

Nothing here has been run on a device yet. It builds, it passes Glag's image check, and the cycle
counts below come from an emulator. Nobody has listened to it.

## Flashing

1. Open <https://solderless.engineering> in Chrome or Edge.
2. Hold **T1 + T4**, and keep them held while you plug in USB-C.
3. Select `release/living-lfo-sp1.bin` in the firmware utility, then flash it.

T1 + T4 lives in Teenage Engineering's bootloader, below 0x20000. This image never writes there
(`tools/ci/check_image.py` checks this), so the same steps always put Glag or Wakes back. Never run
any eMMC format script.

## Controls

These match the page's default mode, "scenes; shift: roles".

| Control | What it does |
|---|---|
| F1-F4 | the four modulators; the harbor is the corner they sit nearest |
| T1-T4 tap | fade to that scene, if one is saved there |
| T1-T4 held 5 s | save what plays now as that scene (the LED fills, then lights fully) |
| •• + T1 | hold: the arp repeats its loop |
| •• + T2 | roll the harbor's motion again |
| •• + T3 | lock the harmony |
| •• + T4 | drop |
| FFWD / RWD | time faster / slower (÷8 … ×8) |
| •• + FFWD / RWD | the next / previous note source |
| PLAY | start / stop new notes |
| VOL | output level (Wakes', unchanged) |
| •• held 3 s | power (Glag's / Wakes' gesture, unchanged) |

The LEDs:

- The track LEDs show each modulator, glow under a saved scene, and light fully for the scene
  sounding.
- While •• is held, they show hold, lock and drop.
- The play row shows the coupling; it dims while stopped.

The page's four presets are not on the device. A tap on an empty scene does nothing. Each ON
starts afresh.

## What v23 cuts for the device

| Cut | What it saves | What you hear |
|---|---|---|
| Glag's reverb always Chamber; no reverse swells | 7 of Glag's cost points over Hall; the reverse buffer (32 KB RAM) | Lesnoto (0001) is in Chamber, not its Hall. Other harbors were not in reverse anyway |
| Glag's lean reverb and lean kit always (`GL_LEAN_ALWAYS`) | what Glag's governor otherwise does only when hot | a shorter, plainer reverb tail; a lighter kit |
| At most 12 Glag notes at once (`GL_FM_CAP=12`, was 18) | voice cost at the busiest | fewer overlapping tails in dense passages |
| Glag's room at 24 kHz, its control every 4th block (`gl_cpu_opts(1, 4)`) | control overhead | slower parameter sweeps (4 ms steps) |
| Crackles off wherever Glag's kit plays | the crackle voices | Lesnoto, Geiger, dripping, monolith, fog, lamplight, the sequencer and full bloom: no crackles or crackle hats (the page's lean build too) |
| The synth's drone, note filters and reverb setup skipped while Glag plays the notes | about 3 points | nothing: they were not sounding |
| The sound table blended only over harbors with weight | about 4 points | nothing: the same sums |
| The sound table glided every other ms (by 1 − 0.97²) | about 1 point | nothing audible expected |
| Under load: the synth's textures shed | 25–35 points | when the audio thread passes 90% of its time (smoothed over about 40 ms), wind, rain, hammer, siren and crackles drop out; Glag's voices play on. They come back after 2 s under 70% |
| Synth note slots 16 → 4, stutter memory halved, boot log 16 → 4 KB | 22 KB RAM | stutters at most 85 ms. The slots never sound in this build |

Glag's own governor (`gl_load`, unchanged) still sheds Glag's notes if the whole render runs hot.

## Measured (emulator, Cortex-M4 cycle weights, `../host/cpu/dev_run.sh`)

Figures are % of the 64 MHz CPU: the average over 2 s, then the worst 10 ms. They are a floor.
Real hardware ran 1.25-1.65× this model where it was calibrated, on Plaits; nobody has
measured it on this build.

| Harbor | v22 | v23 | v23, textures shed |
|---|---|---|---|
| 0000 room tone | 132.6 (avg) | 99.5 / 115.0 | 64.2 / 65.0 |
| 0001 Lesnoto Brass | — | 78.2 / 83.7 | (not shed: the synth is silent here) |
| 1001 fog | 155.5 (avg) | 110.7 / 122.7 | 74.6 / 79.6 |
| 1101 submerged | 145.9 (avg) | — | 76.8 / 80.7 |
| 1111 full bloom | 148.6 (avg) | 115.6 / 125.3 | 91.7 / 101.4 |

Away from 0001, the shed is likely on most of the time on hardware. Full bloom is the
heaviest harbor (Funk, Rhodes, Prophet and the Kit); there Glag's governor will also drop notes.

- RAM: 258,028 of 262,144 B (98.4%).
- Flash: 684,680 of 913,408 B (75.0%).
- The audio thread's stack is now 5 KB. Its deepest measured use is 3.4 KB.

## Building

This uses the same pinned toolchain as Glag: Zephyr v4.3.1 and SDK 0.17.4. Set up a west
workspace from `west.yml`. Apply the two patches in `zephyr-patches/` to `zephyr/` with
`git apply`, as their README says. Then run:

```
west build -p always -b stem_player <this repo>/firmware/living_lfo/device/app -- -DBOARD_ROOT=<this repo>/firmware/living_lfo/device
python3 <this repo>/firmware/living_lfo/device/tools/ci/check_image.py build
```

The image is `build/zephyr/living-lfo-sp1.bin`.
