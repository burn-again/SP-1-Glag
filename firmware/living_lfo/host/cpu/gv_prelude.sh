#!/bin/sh
# gv_prelude.sh ll_synth.c > gv_prelude.h: what the page's Glag voices (web/ll_gv.h) take from
# the page's synth, cut from it as it is (its helpers, the svf types, the timbres and the slot),
# so the cycle count runs the same code the page does
awk '/^#ifdef LL_LEAN .*the synth.s textures at 24 kHz/,/^\/\* a triangle in phase/' "$1" | sed '$d'
awk '/^typedef struct \{ float a1, a2, a3, k; \} svf_c;/,/^typedef struct \{ float ic1, ic2; \} svf_s;/' "$1"
awk '/^enum \{ T_SINE/,/^\} slot;/' "$1"
