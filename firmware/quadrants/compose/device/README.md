# The composer's harbors on the SP-1

Sixteen pieces written with the Harbor composer (`../`), one at each corner of the four sliders, with open water between them. Only the sounds these pieces use are in the firmware, not the composer.

- `app/` the firmware: the player (`hb.c`), the pieces' settings as numbers (`hb_places.h`), the sliders, buttons and lights (`hb_dev.c`). The shell (`firmware/living_lfo/device`) and a few of Quadrants' files (`firmware/quadrants/device/app`: the start-up copy of the busiest code to RAM, a fast `memset`) are used where they are.
- `engine/` a copy of the parts of the three engines they need (Glag's, Quadrants' sounds, the sound bench), made lighter for one speaker: in mono every sum, filter and send is worked out once. It is apart from the originals so that none of those change.

## Playing it

- **Sliders.** All four at an end: a harbor. Its key and scale come on once all four are there, and stay until another harbor is reached. Between harbors the piece takes on more and more of what waits at the other end.
- **Rocker.** Seven stops. The middle one is the piece as it was written. Up: a variation, a bigger one, then another piece in the harbor's key. Down: sparser, a drone made of the same harbor, then an ambience without drums.
- **T1 to T4.** Held 1.5 seconds: keep this place. Tapped: glide there in two bars. Tapped again: back to where the sliders are. Places are kept until the SP-1 is switched off.
- **PLAY** stops and starts. VOL is the volume. The •• gestures are the shell's.
- **Lights.** Above T1 to T4: dim, a place is kept; bright, the sound is there; pulsing, on its way. All four flash as a harbor is entered. The side: how far up each slider of the sound is; for a second after the rocker, its stop.

If the chip has too much to do for half a second (84%), one player rests, and comes back once it is calm.

## Building

    west build -p always -b stem_player firmware/quadrants/compose/device/app -- -DBOARD_ROOT=$PWD/firmware/living_lfo/device
    python3 firmware/living_lfo/device/tools/ci/check_image.py build --name harbors-sp1

Linked without Zephyr and without the shell: 686 KB of flash and 220 KB of RAM, 20 KB of it code. On a model of the processor the sixteen pieces take 38 to 82% on average with the rocker in the middle. Not measured on an SP-1.

The serial port prints a `HARBOR` line at each harbor and stop, and every ten seconds: the sliders, the load (average and longest block, percent) and how many players rest.

## The tour

With `-DHB_TOUR=1` the firmware sails itself through everything, once, in about 40 minutes (`app/src/hb_tour.h`): every harbor at all seven stops of the rocker, all 32 crossings with a rest in the middle, the middle of all four sliders, and the sliders thrown about. It writes a `TOUR` line for each of the 148 places (load, longest block, late blocks, level, peak, who played, who had to rest), a `HICCUP` line as soon as a block took longer than it lasts, and the whole table at the end and whenever a serial page connects.

    west build -p always -b stem_player firmware/quadrants/compose/device/app -- -DBOARD_ROOT=$PWD/firmware/living_lfo/device -DHB_TOUR=1
    python3 firmware/living_lfo/device/tools/ci/check_image.py build --name harbors-tour-sp1

A hand on a slider or a button stops it where it is, and the sound is yours; it goes on two minutes after the last touch. "••" + PLAY turns it off, or on again from the start. The light next to PLAY blinks while it sails; all of them run around when it is done.
