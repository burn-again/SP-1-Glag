#!/bin/sh
# Build the Living LFO browser emulator: the engine (unchanged) and the page's synth, compiled to
# WebAssembly and embedded in one page.
# usage: sh firmware/living_lfo/web/build.sh   ->  firmware/living_lfo/web/build/living-lfo.html
# Needs clang with the wasm32 target and wasm-ld (lld).
set -e
cd "$(dirname "$0")"
mkdir -p build
# v19: harbor 0001 is the Glag engine itself (../glag, MIT, from the Lesnoto Brass remake kit),
# built with the kit's own flags; the rest with ours
clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Iinclude -I../glag -DGL_DEMO_PIECES \
	-c -o build/glag_engine.wasm.o ../glag/glag_engine.c
clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Iinclude -I.. -I../glag -DGL_DEMO_PIECES \
	-Wall -Wextra -Wdouble-promotion -Werror \
	-Wl,--no-entry -Wl,--export-dynamic -Wl,--strip-all -o build/living_lfo.wasm \
	ll_wasm.c ll_synth.c ll_glag.c ../living_lfo.c build/glag_engine.wasm.o
python3 -c "
import base64
page = open('emulator.html').read()
wasm = base64.b64encode(open('build/living_lfo.wasm', 'rb').read()).decode()
assert page.count('@@WASM@@') == 1
open('build/living-lfo.html', 'w').write(page.replace('@@WASM@@', wasm))
"
echo "build/living-lfo.html ($(wc -c < build/living-lfo.html) bytes)"

# v20 lean: the device's shape (LL_LEAN): the harbors through Glag's own echo, reverb and output,
# the synth's own buffers gone, Glag without its Haze memory
clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Iinclude -I../glag -DGL_DEMO_PIECES -DGL_NO_HAZE_RAM \
	-c -o build/glag_engine_lean.wasm.o ../glag/glag_engine.c
clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Iinclude -I.. -I../glag -DGL_DEMO_PIECES -DLL_LEAN \
	-Wall -Wextra -Wdouble-promotion -Werror \
	-Wl,--no-entry -Wl,--export-dynamic -Wl,--strip-all -o build/living_lfo_lean.wasm \
	ll_wasm.c ll_synth.c ll_glag.c ../living_lfo.c build/glag_engine_lean.wasm.o
python3 -c "
import base64
page = open('emulator.html').read()
wasm = base64.b64encode(open('build/living_lfo_lean.wasm', 'rb').read()).decode()
page = page.replace('<title>Living LFO v22</title>', '<title>Living LFO v22 lean</title>', 1)
page = page.replace('<h1>Living LFO <small>v22</small></h1>', '<h1>Living LFO <small>v22 lean: the device build, Glag\'s voices</small></h1>', 1)
open('build/living-lfo-lean.html', 'w').write(page.replace('@@WASM@@', wasm))
"
echo "build/living-lfo-lean.html ($(wc -c < build/living-lfo-lean.html) bytes)"

# the same sound on this computer, to check levels without a browser
CC=${CC:-cc}
$CC -std=c99 -O2 -Wall -Wextra -Wpedantic -Wdouble-promotion -Werror -I.. -I../glag -DGL_DEMO_PIECES -c ll_synth.c -o build/ll_synth.o
$CC -std=c99 -O2 -Wall -Wextra -Wpedantic -Wdouble-promotion -Werror -I.. -I../glag -DGL_DEMO_PIECES -c ll_glag.c -o build/ll_glag.o
$CC -std=c99 -O2 -I../glag -DGL_DEMO_PIECES -c ../glag/glag_engine.c -o build/glag_engine.o
$CC -std=c99 -O2 -Wall -Wextra -Wpedantic -Wdouble-promotion -Werror -I.. -c ../living_lfo.c -o build/living_lfo.o
$CC -std=c99 -O2 -Wall -Wextra -I.. -o build/ll_render ll_render.c build/ll_synth.o build/ll_glag.o build/glag_engine.o build/living_lfo.o -lm
$CC -std=c99 -O2 -Wall -Wextra -Wpedantic -Wdouble-promotion -Werror -I.. -I../glag -DGL_DEMO_PIECES -DLL_LEAN -c ll_synth.c -o build/ll_synth_lean.o
$CC -std=c99 -O2 -I../glag -DGL_DEMO_PIECES -DGL_NO_HAZE_RAM -c ../glag/glag_engine.c -o build/glag_engine_lean.o
$CC -std=c99 -O2 -Wall -Wextra -I.. -o build/ll_render_lean ll_render.c build/ll_synth_lean.o build/ll_glag.o build/glag_engine_lean.o build/living_lfo.o -lm
echo "build/ll_render: ll_render -harbors, or ll_render -t 60 -f 0.6,0.5,0.5,0.7 -o out.wav"
