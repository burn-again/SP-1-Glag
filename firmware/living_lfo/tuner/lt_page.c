/* SPDX-License-Identifier: MIT
 * Side C's tuner: v23's page glue (ll_wasm.c) and what the tuning page needs beside it. A tick is 10 ms: lc_tick() plays it, then
 * lc_ev(), lc_ctl() and lc_space() have what the parts that are let go would have played (lt.h). */
#include "../web/ll_wasm.c"
#include "lt.h"
int lt_glag_log(const uint32_t **t, const uint32_t **i, uint32_t *now);
const float *lt_glag_ch(int c);
int lt_glag_voice(int c);
float lt_glag_g(int i);
int lt_glag_space(int i);
float lt_glag_dist(int i);
void gl_tune(int c, float gain, float lp, float hp, float tone, float echo, float verb, int mute);
void gl_tune_wipe(void);
float gl_tune_seen(int c);
float lg_info(int k);
#define NLES 48
static float les[NLES];
static uint32_t les_at;
static uint8_t les_out[4];
EXPORT float *lc_tick(void)
{
	lt_tick();
	float *p = lw_render();
	const uint32_t *t, *i;
	uint32_t now;
	const int n = lt_glag_log(&t, &i, &now);
	for (int k = 0; k < n; k++) {
		const int c = (int)(i[k] & 255u), kind = (int)(i[k] >> 24), note = (int)(i[k] >> 8 & 255u), vel = (int)(i[k] >> 16 & 255u);
		if (kind == 2)
			continue;
		lt_event(kind == 0 ? LE_GOFF : kind == 3 ? LE_GDRUM : LE_GON, LG_CH0 + (c & 3), (float)note, (float)vel * (1.0f / 127.0f), 0.0f, 0.0f, 0.0f, 0.0f);
		lt_ev[LT_EVW * (lt_evn - 1)] = (float)((t[k] - les_at) % 480u);
	}
	les_at = now;
	return p;
}
EXPORT float *lc_ev(void) { return lt_ev; }
EXPORT int lc_evn(void) { return lt_evn; }
EXPORT float *lc_ctl(void) { return lt_ctl; }
EXPORT float *lc_space(void) { return lt_space; }
/* Lesnoto's own: for each channel its instrument, and its eleven settings; the piece's tempo, delay, reverb, filter; echo and reverb kinds; distortion */
EXPORT float *lc_les(void)
{
	for (int c = 0; c < 4; c++) {
		les[c] = (float)lt_glag_voice(c);
		for (int k = 0; k < 9; k++)
			les[4 + 9 * c + k] = lt_glag_ch(c)[k];
	}
	les[40] = lg_info(3);
	les[41] = lt_glag_g(1);
	les[42] = lt_glag_g(2);
	les[43] = lt_glag_g(3);
	les[44] = (float)lt_glag_space(2);
	les[45] = (float)lt_glag_space(0);
	les[46] = lt_glag_dist(0);
	les[47] = lt_glag_dist(1);
	return les;
}
/* a part (enum lt_group) sounds as in v23, at this gain, or is let go */
EXPORT void lc_part(int g, int on, float gain)
{
	if (g >= LG_CH0 && g < LG_N) {
		const int c = g - LG_CH0;
		if (on && gain == 1.0f && !les_out[c])
			return;
		les_out[c] = 1;
		gl_tune(c, gain, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, !on);
	} else
		lt_part(g, on, gain);
}
/* a part played by its slim copy, and that one's dials; an effect's kind; the harbor's echo and room, the length of Glag's echo and how much of its distortion (lt.h) */
EXPORT void lc_slim(int g, int on, float lp, float hp, float oct, float echo, float room) { lt_slims(g, on, lp, hp, oct, echo, room); }
EXPORT void lc_fx(int e, int k) { lt_effects(e, k); }
float gs_gl_rooms_rt(void);
EXPORT float lc_rt(void) { return gs_gl_rooms_rt(); }
EXPORT void lc_rooms(float size, float tail) { lt_rooms_(size, tail); }
EXPORT void lc_amount(float echo, float room, int div, int amt) { lt_amounts(echo, room, div, amt); }
EXPORT void lc_wipe(void)
{
	lt_wipe();
	gl_tune_wipe();
}
EXPORT int lc_hear(int g) { return lt_hear(g); }
EXPORT void lc_quiet(int on) { lt_quiet(on); }
EXPORT void lc_look(int on) { lt_look = on; }
EXPORT float *lc_seen(void)
{
	for (int c = 0; c < 4; c++)
		lt_seen[LG_CH0 + c] = gl_tune_seen(c);
	return lt_seen;
}

/* v23's page as it opens (its restart()), but for the seed */
EXPORT void lc_init(uint32_t seed)
{
	static const float SET[][2] = {{0, 0}, {1, 0}, {2, 0}, {3, 1}, {9, 0}, {4, 1}, {5, 50}, {13, 0}, {6, 0.85f}, {7, 0}, {8, 2}, {10, 16}, {11, 1}, {12, 1}, {14, 1}, {15, 1}, {16, 1}, {17, 1}, {18, 1}, {19, 1}};
	lw_source(0);
	for (unsigned i = 0; i < sizeof SET / sizeof SET[0]; i++)
		lw_cfg((int)SET[i][0], SET[i][1]);
	lw_play(1);
	lw_volume(0.7f);
	lw_init(seed);
}
