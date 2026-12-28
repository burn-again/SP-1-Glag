/* SPDX-License-Identifier: MIT
 * lt.h: inside ll_synth.c. */
#include "lt.h"
#include "../../quadrants/tune_filter.h"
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
static float lt_fx = 1.0f;              /* what the effects give back, on that way */
/* a slim copy (lt_slim.h): which parts have one; its cuts (Hz, 0 none), how much its pitch is raised (2: an octave), its echo's and room's sends, and where those go */
static uint8_t lt_slim[LG_N];
static float lt_cl[LG_N], lt_ch[LG_N], lt_oct[LG_N], lt_se[LG_N], lt_sv[LG_N], lt_seT[LG_N], lt_svT[LG_N];
static float lt_pfc;                    /* the pad's filter, in Hz */
static float lt_sw[LG_N];               /* the pad, the kit, the ticks: how much of the slim one is heard */
/* the effects: which kind of each now sounds (0 v23's own, 1 its slim copy, 2 and up Glag's, 9 none), and how much of it is heard */
enum { FX_CHO, FX_DLY, FX_ROOM, FX_TAPE, FX_GRIT, FX_GLUE, FX_N };
#define FX_K 10
static uint8_t lt_fk[FX_N];
static float lt_fw[FX_N][FX_K];
static int lt_fill;                     /* a tape that begins (1: v23's, 2: the slim one) */
static int lt_all;                      /* nothing of v23's own sounds: all slim, another's, or none (its note engine then leaves out what only those need) */
static int lt_smv;                      /* (ms) the sends' dials are on their way */
static int lt_plain = 1, lt_split;      /* all of them v23's own; which half of post_dry() is wanted (1 the drive and the lo-fi, 2 the leveler and the glue) */
/* What rings in the echo and the room went in at its part's level as it was. So that a dial is heard at once: how much of it is whose, by band, as if every dial were at 1,
 * and all of it as it went in. What comes back is brought to the dials as they are (lt_tail, lt_ret) */
#define LT_TN 512                       /* steps of 4 ms */
#define LT_B 5
static struct { float yy[LG_N], s[LG_N][LT_B - 1], en[LG_N][LT_B], y[LG_N][LT_B][LT_TN], ya[LT_B][LT_TN], r[LG_N][LT_B], re[LG_N][LT_B], ra[LT_B], gt[2][LT_B]; int at, ms, on; } lt_t;
static float lt_rs[6][2][LT_B - 1], lt_rg[6][LT_B];   /* what comes back: from v23's echo and room (48 kHz), the slim ones (12), Glag's (24) */
static int lt_still[6];
static float lt_am[2] = {1.0f, 1.0f}, lt_amT[2] = {1.0f, 1.0f};      /* the harbor's echo and room, more or less of them */
static const float LT_HZ[LT_B] = {90.0f, 350.0f, 1000.0f, 2800.0f, 6500.0f};
static const float LT_K24[LT_B - 1] = {0.0510f, 0.1453f, 0.3593f, 0.6921f};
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
static slot lt_ln[LG_N];                /* each part's last note as it began (lt_hear) */
static float lt_hmf, lt_hmv;            /* and the hammer's last */
static int lt_dn1, lt_cn1;              /* a drum (its lane + 1), a crackle, that began in this millisecond */
/* a note's level is set after note_on() returns: so it is handed on once the next thing happens */
static void lt_flush(void)
{
	if (!lt_p.on)
		return;
	lt_p.on = 0;
	if (sl[lt_p.i].age == lt_p.age && !lt_mute) {
		lt_ln[lt_p.g] = sl[lt_p.i];
		lt_ln[lt_p.g].on = 1;
	}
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
	lt_dn1 = lt_out[LG_DRUMS] || lt_mute || LT_NOT(d) ? 0 : d + 1;
	return lt_out[LG_DRUMS] || lt_mute || LT_NOT(d);
}
static int lt_hat(int wait, float amp, int hat, int ghost)
{
	lt_event(LE_HAT, LG_HATS, hat ? 0.0f : ghost ? 1.0f : 2.0f, amp, 0.0f, 0.0f, 0.0f, (float)wait);
	lt_cn1 = !(lt_out[LG_HATS] || lt_mute);
	return lt_out[LG_HATS] || lt_mute;
}
static int lt_knock(float hz, float vel)
{
	lt_event(LE_HAMMER, LG_HAMMER, hz, vel, 0.0f, 0.0f, 0.0f, 0.0f);
	lt_hmf = hz;
	lt_hmv = vel;
	return lt_out[LG_HAMMER] || lt_mute;
}
static inline float lt_level(int g) { return lt_any ? lt_g[g] : 1.0f; }
static inline int lt_silent(int g) { return lt_mute || (lt_out[g] && lt_g[g] == 0.0f); }
static inline void lt_see(int g, float x)
{
	if (lt_look) {
		const float y = x;
		x = x < 0.0f ? -x : x;
		lt_seen[g] = x > lt_seen[g] ? x : lt_seen[g];
		lt_sum[g] += x * x;
		lt_t.yy[g] += y;
	}
}
static void lt_first(void)
{
	if (lt_begun)
		return;
	lt_begun = 1;
	for (int g = 0; g < LG_N; g++)
		lt_g[g] = lt_gt[g] = lt_oct[g] = lt_se[g] = lt_sv[g] = lt_seT[g] = lt_svT[g] = 1.0f;
	for (int e = 0; e < FX_N; e++)
		lt_fw[e][lt_fk[e]] = 1.0f;
}
static void lt_whose(void)
{
	lt_all = 1;
	for (int g = 0; g < LG_WIND; g++)
		lt_all &= lt_slim[g] || lt_out[g];
	for (int e = 0; e < FX_N; e++)
		lt_all &= lt_fk[e] != 0 && lt_fw[e][0] == 0.0f;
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
	lt_whose();
	lt_aim(g, on ? gain : 0.0f);
}
void lt_wipe(void) { lt_wp = lt_wp > LT_W ? lt_wp : 2400; }
void lt_quiet(int on) { lt_mute = on; }
static int lt_ringing(void);
int lt_asleep(void)
{
	if (lt_mute)
		return 1;
	if (lt_mv || lt_wp || lt_ringing())        /* (what rings has yet to fade) */
		return 0;
	for (int g = 0; g < LG_CH0; g++)
		if (!lt_out[g])
			return 0;
	return 1;
}
void lt_tick(void)
{
	/* (a note begun in the last tick's last millisecond is still waiting: it is this tick's first, not lost) */
	lt_evn = 0;
	lt_base = lt_now = lt_ms_ = 0;
	lt_p.at = 0;
	lt_flush();
}
static void lt_tail0(void)
{
	for (int g = 0; g < LG_N; g++)
		for (int b = 0; b < LT_B; b++) {
			lt_t.en[g][b] = lt_t.r[g][b] = lt_t.re[g][b] = 0.0f;
			for (int i = 0; i < LT_TN; i++)
				lt_t.y[g][b][i] = 0.0f;
		}
	for (int b = 0; b < LT_B; b++) {
		for (int i = 0; i < LT_TN; i++)
			lt_t.ya[b][i] = 0.0f;
		lt_t.ra[b] = 0.0f;
		lt_t.gt[0][b] = lt_t.gt[1][b] = 1.0f;
	}
	lt_t.on = 0;
}
static void lt_begin(void);
static void lt_slim_ms(void);
static void lt_fxempty(void);
static int lt_fmv;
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
	lt_fx = 1.0f;
	lt_tail0();
	lt_begin();
	lt_p.on = 0;
	for (int g = 0; g < LG_N; g++)
		lt_ln[g].on = 0;
	lt_hmf = 0.0f;
	lt_dn1 = lt_cn1 = 0;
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
