#!/bin/sh
# SPDX-License-Identifier: MIT
# The page: the firmware's own C files as WebAssembly, inside one HTML file.
# usage: sh firmware/quadrants/web/build.sh   ->  firmware/quadrants/web/build/quadrants.html
# Needs clang with the wasm32 target, and wasm-ld.
set -e
cd "$(dirname "$0")"
mkdir -p build
W="clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -I../../living_lfo/web/include"
$W -w -c -o build/g.o ../qd_glag.c &
$W -Wall -Wextra -Wdouble-promotion -Werror -c -o build/q.o ../quadrants.c &
$W -Wall -Wextra -Wdouble-promotion -Werror -c -o build/a.o ../arps.c &
$W -Wall -Wextra -Wdouble-promotion -Werror -c -o build/p.o ../percs.c &
$W -Wall -Wextra -Wdouble-promotion -Werror -c -o build/t.o ../texs.c &
$W -Wall -Wextra -Wdouble-promotion -Werror -c -o build/w.o qd_wasm.c &
wait
$W -Wl,--no-entry -Wl,--export-dynamic -Wl,--strip-all -o build/quadrants.wasm build/g.o build/q.o build/a.o build/p.o build/t.o build/w.o
python3 - <<'P'
import base64
page = open("page.html").read()
assert page.count("@@WASM@@") == 1
open("build/quadrants.html", "w").write(page.replace("@@WASM@@", base64.b64encode(open("build/quadrants.wasm", "rb").read()).decode()))
P
echo "build/quadrants.html ($(wc -c < build/quadrants.html) bytes)"
