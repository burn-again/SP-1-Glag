/* SPDX-License-Identifier: MIT
 * The Glag that plays the parts side C's tuner has given away: Quadrants' own (qd_glag.c), with the tuning page's hands on it. */
#define GL_HOST_TUNE
#define TT_SENDS                        /* (every send here is a dial's) */
#include "../../quadrants/qd_glag.c"
int lq_ready(int c, int v);
int lq_ready(int c, int v) { return CH[c & 3].voice == v && !CH[c & 3].fading && P.voice[c & 3] == v; }
