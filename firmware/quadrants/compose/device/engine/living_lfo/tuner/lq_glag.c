/* SPDX-License-Identifier: MIT
 * The Glag that plays the parts side C's tuner has given away: Quadrants' own (qd_glag.c), with the tuning page's hands on it. */
#define GL_HOST_TUNE
#define HT_X 10                         /* (the tiny players' own places) */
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
#ifdef CX_DEVICE
	if (off && cap <= 0.0f) {
		rv.fade = 0.0f;
		rv_sleep = 1;
	} else if (!off && rv_sleep) {          /* (begun anew, its ring emptied) */
		rv_sleep = 0;
		rv.cur = -1;
		rv.fade = 0.0f;
	}
#endif
}
#ifdef CX_DEVICE
int gl_room_asleep(void);
int gl_room_asleep(void) { return rv_sleep; }
#endif
/* how long the echo goes on, on top of its dial (1 as Glag has it): the composer's hand on it */
void gl_echo_x(float x);
void gl_echo_x(float x) { echo_x = x; }
