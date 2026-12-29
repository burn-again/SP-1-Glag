/* SPDX-License-Identifier: MIT
 * The Glag that plays the parts side C's tuner has given away: Quadrants' own (qd_glag.c), with the tuning page's hands on it. */
#define GL_HOST_TUNE
#define HT_X 10                         /* (the tiny players' own places) */
#define GL_HOST_PLAIN                   /* (its last stage as side C has it on the SP-1: no soft clip) */
#define TT_SENDS                        /* (every send here is a dial's) */
#include "../../quadrants/qd_glag.c"
int lq_ready(int c, int v);
int lq_ready(int c, int v) { return CH[c & 3].voice == v && !CH[c & 3].fading && P.voice[c & 3] == v; }
/* no room at all: its return held down (space_control() lifts it by dt / 0.08 again, each ms) */
void lq_roomless(int off);
void lq_roomless(int off)
{
	static float cap = 1.0f;
	cap += off ? -0.05f : 0.05f;
	cap = cap < 0.0f ? 0.0f : cap > 1.0f ? 1.0f : cap;
	if (cap < 1.0f && rv.fade > cap - 0.0125f)
		rv.fade = cap - 0.0125f;
}
