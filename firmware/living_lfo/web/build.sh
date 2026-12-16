#!/bin/sh
# Build the Living LFO browser emulator: the engine (unchanged) and the page's synth, compiled to
# WebAssembly and embedded in one page.
# usage: sh firmware/living_lfo/web/build.sh   ->  firmware/living_lfo/web/build/living-lfo.html
# Needs clang with the wasm32 target and wasm-ld (lld).
set -e
cd "$(dirname "$0")"
mkdir -p build
clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Iinclude -I.. \
	-Wall -Wextra -Wdouble-promotion -Werror \
	-Wl,--no-entry -Wl,--export-dynamic -Wl,--strip-all -o build/living_lfo.wasm \
	ll_wasm.c ll_synth.c ../living_lfo.c
python3 -c "
import base64
page = open('emulator.html').read()
wasm = base64.b64encode(open('build/living_lfo.wasm', 'rb').read()).decode()
assert page.count('@@WASM@@') == 1
open('build/living-lfo.html', 'w').write(page.replace('@@WASM@@', wasm))
"
echo "build/living-lfo.html ($(wc -c < build/living-lfo.html) bytes)"

# the same sound on this computer, to check levels without a browser
CC=${CC:-cc}
$CC -std=c99 -O2 -Wall -Wextra -Wpedantic -Wdouble-promotion -Werror -I.. -c ll_synth.c -o build/ll_synth.o
$CC -std=c99 -O2 -Wall -Wextra -Wpedantic -Wdouble-promotion -Werror -I.. -c ../living_lfo.c -o build/living_lfo.o
$CC -std=c99 -O2 -Wall -Wextra -I.. -o build/ll_render ll_render.c build/ll_synth.o build/living_lfo.o -lm
echo "build/ll_render: ll_render -harbors, or ll_render -t 60 -f 0.6,0.5,0.5,0.7 -o out.wav"
