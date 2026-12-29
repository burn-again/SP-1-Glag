#!/bin/sh
# a check: sh mkt.sh NAME (t/NAME.c with both engines)
cd "$(dirname "$0")"
cc -O2 -w -I. t/$1.c build/lt_page.o build/lt_synth.o build/lt_glag.o build/ll_glag.o build/ll.o build/lt_gspace.o -o build/$1 -lm -ldl
