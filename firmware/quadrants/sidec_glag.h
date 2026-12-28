/* SPDX-License-Identifier: MIT
 * In glag_engine.c, with GL_HOST_SIDEC: side C's dials on each channel (sidec.c). Its cuts after its instrument and before its pan and sends, a little more
 * or less of its tone and its sends. Side A's channels have none of it. */
#include "cuts.h"
static struct { cut_t q; float tone, echo, verb, we, wv; } sc_ch[GL_NCH] = {{.we = 1.0f, .wv = 1.0f}, {.we = 1.0f, .wv = 1.0f}, {.we = 1.0f, .wv = 1.0f}, {.we = 1.0f, .wv = 1.0f}};
/* gain only where there is a cut: otherwise it is gl_ch_gain()'s */
void gl_dials(int c, float gain, float lp, float hp, float tone, float echo, float verb, float we, float wv)
{
	c &= 3;
	sc_ch[c].tone = tone;
	sc_ch[c].echo = echo;
	sc_ch[c].verb = verb;
	sc_ch[c].we = we;
	sc_ch[c].wv = wv;
	if (lp > 0.0f || hp > 0.0f)
		cut_set(&sc_ch[c].q, gain, lp, hp);
	else
		sc_ch[c].q.on = 0;
}
