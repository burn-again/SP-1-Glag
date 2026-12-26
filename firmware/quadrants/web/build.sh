#!/bin/sh
# SPDX-License-Identifier: MIT
# The page: the firmware's own C files as WebAssembly, inside one HTML file.
# usage: sh firmware/quadrants/web/build.sh   ->  firmware/quadrants/web/build/quadrants.html
# Needs clang with the wasm32 target, and wasm-ld.
set -e
cd "$(dirname "$0")"
mkdir -p build && rm -f build/*.o
W="clang --target=wasm32 -DQD_DESCENTS -O2 -nostdlib -ffreestanding -fno-builtin -I../../living_lfo/web/include"
$W -w -c -o build/g.o ../qd_glag.c &
$W -w -c -o build/ds.o ../descents.c &     # a second Glag, for Last Ferry Home and Glass Tower: on the page only
SRC="quadrants harbor char rocker panel drama arps percs texs pads room drums kits airs offworld noir side beyond"
for f in $SRC; do $W -Wall -Wextra -Wdouble-promotion -Werror -c -o build/$f.o ../$f.c & done
$W -Wall -Wextra -Wdouble-promotion -Werror -c -o build/glue.o qd_wasm.c &
wait
O=; for f in $SRC; do O="$O build/$f.o"; done
$W -Wl,--no-entry -Wl,--export-dynamic -Wl,--strip-all -o build/quadrants.wasm build/g.o build/ds.o build/glue.o $O
python3 - <<'P'
import base64
page = open("page.html").read()
assert page.count("@@WASM@@") == page.count("@@NOTES@@") == 1
page = page.replace("@@NOTES@@", open("notes.js").read().strip())
open("build/quadrants.html", "w").write(page.replace("@@WASM@@", base64.b64encode(open("build/quadrants.wasm", "rb").read()).decode()))
P
echo "build/quadrants.html ($(wc -c < build/quadrants.html) bytes)"
