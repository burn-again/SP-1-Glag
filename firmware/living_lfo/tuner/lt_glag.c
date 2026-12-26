/* SPDX-License-Identifier: MIT
 * Lesnoto's Glag, for side C's tuner: v23's own, each channel of which can be let go, and which tells what it plays. */
#ifndef GL_DEMO_PIECES
#define GL_DEMO_PIECES
#endif
#define GL_HOST_TUNE
#define GL_NOTE_LOG
#include "../glag/glag_engine.c"
int lt_glag_log(const uint32_t **t, const uint32_t **i, uint32_t *now);
int lt_glag_log(const uint32_t **t, const uint32_t **i, uint32_t *now)
{
	if (!nl_on)
		gl_nlog(1);
	const int n = nl_n;
	*t = nl_t;
	*i = nl_i;
	*now = nl_clock;
	nl_n = nl_sn = 0;
	return n;
}
const float *lt_glag_ch(int c);
const float *lt_glag_ch(int c) { return P.ch[c & 3]; }
int lt_glag_voice(int c);
int lt_glag_voice(int c) { return CH[c & 3].voice; }
float lt_glag_g(int i);
float lt_glag_g(int i) { return P.g[i]; }
int lt_glag_space(int i);
int lt_glag_space(int i) { return P.space[i]; }
float lt_glag_dist(int i);
float lt_glag_dist(int i) { return i == 0 ? (float)dist.type : i == 1 ? (float)dist.amt : (float)dist.post; }
