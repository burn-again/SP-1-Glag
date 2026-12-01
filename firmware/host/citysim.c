/* SPDX-License-Identifier: MIT
 * The city test build's album on a computer: its controls (glag_ui.c) and the engine, as the device plays it.
 *   cc -O2 -DGL_DEMO_PIECES -DGL_NO_HAZE_RAM -DGL_NOIR_TEST -DGL_CITY_TEST -DGL_TEST_HOOKS -I../glag -o build/citysim citysim.c ../glag/glag_ui.c ../glag/glag_engine.c -lm
 *   build/citysim [TRACKS] */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "glag_engine.h"
#include "glag_ui.h"
/* the city test's album as the device plays it (its controls and the engine), on the computer:
 * each track's start, the level each second, silences, NaN, the largest jump */
int main(int argc, char **argv){ int ntr = argc > 1 ? atoi(argv[1]) : 21;
 gl_init(1234u); glui_init(); gl_input rest = {{0.5f, 0.5f, 0.5f, 0.5f}, 0}; gl_ui_out out;
 static int16_t blk[192]; int seen = -2, ss = -2, tracks = 0; double acc = 0; long n = 0; int sil = 0, worst = 0; long wt = 0; int prev = 0, pd = 0, nan = 0;
 double tstart = 0; char line[4096]; int lp = 0;
 for (uint32_t now = 0; now < 8u * 3600u * 1000u; now += 2) {
  gl_input in = rest; glui_tick(now, &in, &out); gl_render(blk, 96, 1.0f);
  for (int i = 0; i < 96; i++) { int x = blk[2 * i]; int d = x - prev, dd = d - pd; prev = x; pd = d; if (abs(dd) > worst && now > 2000) { worst = abs(dd); wt = now; }
   acc += (double)blk[2*i] * blk[2*i] + (double)blk[2*i+1] * blk[2*i+1]; n += 2; }
  int pc, md; uint32_t us, fs; glui_track(&pc, &md, &us, &fs); int sh = glui_city_shift();
  if (pc != seen || sh != ss) { if (seen != -2) { line[lp] = 0; printf("   %.0f s long; levels/10s: %s\n", now / 1000.0 - tstart, line); } lp = 0;
   if (++tracks > ntr) break; seen = pc; ss = sh; tstart = now / 1000.0; printf("%7.1f s  track %d: %d %s preset %d\n", now / 1000.0, tracks, pc, gl_piece_name(pc), sh); }
  if (n >= 96000 * 10) { double db = 10 * log10(acc / n / 1073741824.0 + 1e-12); if (db != db) nan = 1; if (db < -70) sil++; if (lp < 4000) lp += snprintf(line + lp, 4096 - lp, "%.0f ", db); acc = 0; n = 0; }
 }
 printf("silent 10 s stretches: %d; NaN: %d; largest jump %d at %.1f s\n", sil, nan, worst, wt / 1000.0); }
