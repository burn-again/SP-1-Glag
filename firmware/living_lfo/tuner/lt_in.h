/* SPDX-License-Identifier: MIT
 * lt.h: inside ll_synth.c. */
#include "lt.h"
float lt_ev[LT_EVN * LT_EVW], lt_ctl[10 * LC_N], lt_space[6], lt_seen[LG_N], lt_sum[LG_N], lt_act[LG_N];
int lt_evn, lt_look;
static const uint8_t LT_OF[PN] = {LG_LOW, LG_ARP, LG_ARP, LG_ARP, LG_MEL, LG_ANS, LG_BASS, LG_COMP, LG_MORE};
static uint8_t lt_out[LG_N];            /* let go */
static float lt_g[LG_N], lt_gt[LG_N], lt_gi[LG_N];      /* its level, where that is going, and by how much a sample */
static int lt_zz, lt_zz_;                       /* in a millisecond nobody hears (lt_sleep) */
static int lt_begun, lt_any, lt_mv, lt_mute;      /* any level but 1; samples they still move; no sound wanted */
static int lt_slept;
static int lt_wp;                       /* samples: down to LT_W the effects go, there they are emptied, and to 0 they come back */
#define LT_W 480
static float lt_fx = 1.0f, lt_fd = 1.0f, lt_fr = 1.0f;    /* the chorus; and with what follows the dials, the echo and the room */
/* What rings in the echo and the room went in at its part's level as it was. So that a level is heard at once: how much of it is whose, as if every level were 1, and
 * all of it as it went in. What comes back is brought to the levels as they are (lt_tail) */
#define LT_TN 512                       /* steps of 4 ms */
static struct { float en[LG_N], y[LG_N][LT_TN], ya[LT_TN], r[LG_N], ra, gd, gr, gdt, grt; int at, ms, on; } lt_t;
static int lt_base, lt_now, lt_ms_;     /* where in the tick */
static struct { int i, g; uint32_t age; float midi, vel, len; int wait, at, on; } lt_p;
static float lt_chord[PADT], lt_open;
void lt_event(int kind, int g, float a, float b, float c, float d, float e, float f)
{
	if (lt_evn >= LT_EVN)
		return;
	float *r = &lt_ev[LT_EVW * lt_evn++];
	r[0] = (float)lt_now;
	r[1] = (float)kind;
	r[2] = (float)g;
	r[3] = a;
	r[4] = b;
	r[5] = c;
	r[6] = d;
	r[7] = e;
	r[8] = f;
}
/* a note's level is set after note_on() returns: so it is handed on once the next thing happens */
static void lt_flush(void)
{
	if (!lt_p.on)
		return;
	lt_p.on = 0;
	const int now = lt_now;
	lt_now = lt_p.at;
	lt_event(LE_ON, lt_p.g, lt_p.midi, sl[lt_p.i].age == lt_p.age ? sl[lt_p.i].amp : lt_p.vel, lt_p.len, (float)(lt_p.age & 0xFFFFFFu), lt_p.vel, (float)lt_p.wait);
	lt_now = now;
}
static int lt_note(int i, int part, float midi, float vel, float len, int wait)
{
	lt_flush();
	lt_p.on = 1;
	lt_p.i = i;
	lt_p.g = LT_OF[part];
	lt_p.age = sl[i].age;
	lt_p.midi = midi;
	lt_p.vel = vel;
	lt_p.len = len;
	lt_p.wait = wait;
	lt_p.at = lt_now;
	return lt_out[lt_p.g] || lt_mute;
}
static int lt_gone(int part) { return lt_out[LT_OF[part]] || lt_mute; }
static void lt_damp(uint32_t a)
{
	lt_flush();
	lt_event(LE_OFF, 0, 0.0f, 0.0f, 0.0f, (float)(a & 0xFFFFFFu), 0.0f, 0.0f);
}
static int lt_drum(int d, float vel)
{
	lt_event(LE_DRUM, LG_DRUMS, (float)d, vel, 0.0f, 0.0f, 0.0f, 0.0f);
	return lt_out[LG_DRUMS] || lt_mute;
}
static int lt_hat(int wait, float amp, int hat, int ghost)
{
	lt_event(LE_HAT, LG_HATS, hat ? 0.0f : ghost ? 1.0f : 2.0f, amp, 0.0f, 0.0f, 0.0f, (float)wait);
	return lt_out[LG_HATS] || lt_mute;
}
static int lt_knock(float hz, float vel)
{
	lt_event(LE_HAMMER, LG_HAMMER, hz, vel, 0.0f, 0.0f, 0.0f, 0.0f);
	return lt_out[LG_HAMMER] || lt_mute;
}
static inline float lt_level(int g) { return lt_any ? lt_g[g] : 1.0f; }
static inline int lt_silent(int g) { return lt_mute || (lt_out[g] && lt_g[g] == 0.0f); }
static inline void lt_see(int g, float x)
{
	if (lt_look) {
		x = x < 0.0f ? -x : x;
		lt_seen[g] = x > lt_seen[g] ? x : lt_seen[g];
		lt_sum[g] += x * x;
		lt_t.en[g] += x * x;
	}
}
static void lt_first(void)
{
	if (lt_begun)
		return;
	lt_begun = 1;
	for (int g = 0; g < LG_N; g++)
		lt_g[g] = lt_gt[g] = 1.0f;
}
static void lt_aim(int g, float to)
{
	lt_first();
	if (lt_gt[g] == to)
		return;
	lt_gt[g] = to;
	lt_mv = 960;
	for (int k = 0; k < LG_N; k++)
		lt_gi[k] = (lt_gt[k] - lt_g[k]) * (1.0f / 960.0f);
	lt_any = 1;
}
void lt_part(int g, int on, float gain)
{
	if (g < 0 || g >= LG_CH0)
		return;
	lt_out[g] = !on;
	lt_aim(g, on ? gain : 0.0f);
}
void lt_wipe(void) { lt_wp = lt_wp > LT_W ? lt_wp : 2400; }
void lt_quiet(int on) { lt_mute = on; }
int lt_asleep(void)
{
	if (lt_mute)
		return 1;
	if (lt_mv || lt_wp || (lt_t.on && (lt_t.gd != lt_t.gdt || lt_t.gr != lt_t.grt)))      /* (what rings has yet to fade) */
		return 0;
	for (int g = 0; g < LG_CH0; g++)
		if (!lt_out[g])
			return 0;
	return 1;
}
void lt_tick(void)
{
	lt_flush();
	lt_evn = 0;
	lt_base = lt_now = lt_ms_ = 0;
}
static void lt_tail0(void)
{
	for (int g = 0; g < LG_N; g++) {
		lt_t.en[g] = lt_t.r[g] = 0.0f;
		for (int i = 0; i < LT_TN; i++)
			lt_t.y[g][i] = 0.0f;
	}
	for (int i = 0; i < LT_TN; i++)
		lt_t.ya[i] = 0.0f;
	lt_t.ra = 0.0f;
	lt_t.gd = lt_t.gr = lt_t.gdt = lt_t.grt = 1.0f;
	lt_t.on = 0;
}
/* with ls_init(): what is let go stays so, from the first sample */
static void lt_start(void)
{
	lt_first();
	lt_any = 0;
	for (int g = 0; g < LG_N; g++) {
		lt_g[g] = lt_gt[g];
		lt_gi[g] = lt_seen[g] = 0.0f;
		lt_any |= lt_g[g] != 1.0f;
	}
	lt_mv = lt_wp = 0;
	lt_fx = lt_fd = lt_fr = 1.0f;
	lt_tail0();
	lt_p.on = 0;
	for (int t = 0; t < PADT; t++)
		lt_chord[t] = 0.0f;
	lt_tick();
}
/* a sample of the levels' ways, and of the effects': only while something moves */
static void lt_empty(void);
static void lt_move(void)
{
	if (lt_mv) {
		const int last = --lt_mv == 0;
		int any = 0;
		for (int g = 0; g < LG_N; g++) {
			lt_g[g] = last ? lt_gt[g] : lt_g[g] + lt_gi[g];
			any |= lt_g[g] != 1.0f;
		}
		lt_any = last ? any : 1;
	}
	if (lt_wp) {
		lt_wp--;
		lt_fx = lt_wp > LT_W ? (float)(lt_wp - LT_W) * (1.0f / (2400.0f - LT_W)) : 1.0f - (float)lt_wp * (1.0f / LT_W);
		if (lt_wp == LT_W)
			lt_empty();
	}
	if (lt_t.on) {
		const float a = lt_t.gdt - lt_t.gd, b = lt_t.grt - lt_t.gr;
		lt_t.gd = a < 1e-3f && a > -1e-3f ? lt_t.gdt : lt_t.gd + 0.003f * a;
		lt_t.gr = b < 1e-3f && b > -1e-3f ? lt_t.grt : lt_t.gr + 0.003f * b;
		lt_t.on = lt_t.gd != 1.0f || lt_t.gr != 1.0f || lt_t.gdt != 1.0f || lt_t.grt != 1.0f;
	}
	lt_fd = lt_fx * lt_t.gd;
	lt_fr = lt_fx * lt_t.gr;
}
/* v23's governor silences layers by the notes that sound. With parts let go it would count too few, and bring back what v23 keeps quiet: so then it does what it
 * does in this harbor at this stop with everything there, 40 seconds of it over and over (t/shed.c) */
#include "lt_shed.h"
float lt_sheds[8];
int lt_shed_own;                        /* (for measuring: the governor by itself, whatever is let go) */
static int lt_govern(int n, int harbor, float tpos)
{
	if (lt_look && n >= 0 && n < 8)
		lt_sheds[n] += 1.0f;
	static uint32_t t;
	t++;
	int any = lt_mute;
	for (int g = 0; g < LG_CH0; g++)
		any |= lt_out[g];
	if (!any || lt_shed_own)
		return n;
	const int k = (int)(tpos + 3.5f);
	const uint16_t *r = &LT_SHED[LT_SHED_AT[harbor & 15][k < 0 ? 0 : k > 6 ? 6 : k]];
	uint32_t at = (t + 3400u) % 4000u;      /* (they begin 6 s in) */
	for (; r[1] && at >= (r[0] & 8191u); r++)
		at -= r[0] & 8191u;
	return r[0] >> 13;
}
