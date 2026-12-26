/* SPDX-License-Identifier: MIT
 * lt.h: inside ll_synth.c, after control(). */
/* (a voice of Glag's inside v23 has no slim copy: it is light already; its octave dial) */
static int lt_gvb(slot *s, int i)
{
	const int g = LT_OF[s->part];
	const float n = s->gnote;
	if (lt_slim[g] && lt_oct[g] != 1.0f)
		s->gnote = n + 12.0f * lg2(lt_oct[g]);
	const int r = gv_block(s, s->amp, i);
	s->gnote = n;
	return r;
}
static void lt_empty(void)
{
	for (int c = 0; c < 2; c++) {
		for (int i = 0; i < DLY_N; i++)
			dly_buf[c][i] = 0.0f;
		for (int i = 0; i < CHO_N; i++)
			cho_buf[c][i] = 0.0f;
		dly_lp[c] = dly_hp[c] = 0.0f;
	}
	for (int i = 0; i < PRE_N; i++)
		pre_buf[i] = 0.0f;
	for (int i = 0; i < 155 + 117 + 413 + 302; i++)
		ap_buf[i] = 0.0f;
	for (int i = 0; i < FDN_SUM; i++)
		fdn_buf[i] = 0.0f;
	for (int i = 0; i < 8; i++)
		fdn_lp[i] = 0.0f;
	for (int i = 0; i < STN; i++)
		st_buf[0][i] = st_buf[1][i] = 0.0f;
	lt_tail0();
	lt_fxempty();
}
static float lt_root(float x) { return x > 1e-9f ? p2(0.5f * lg2(x)) : 0.0f; }
/* a dial's cuts, at a band: about */
static float lt_cutb(int b, float lp, float hp)
{
	float h = 1.0f;
	if (lp > 0.0f) {
		const float r = LT_HZ[b] / lp;
		h /= 1.0f + r * r * r * r;
	}
	return hp > 0.0f ? h * LT_HZ[b] * LT_HZ[b] / (LT_HZ[b] * LT_HZ[b] + hp * hp) : h;
}
static int lt_heard(int w) { return lt_fw[w & 1 ? FX_ROOM : FX_DLY][w >> 1] > 0.0f || (w > 3 && lt_fk[w & 1 ? FX_ROOM : FX_DLY] >= 2 && lt_fk[w & 1 ? FX_ROOM : FX_DLY] < 9); }
static int lt_ringing(void)
{
	if (lt_fmv)
		return 1;
	if (!lt_t.on)
		return 0;
	for (int w = 0; w < 6; w++)
		if (lt_heard(w))
			for (int b = 0; b < LT_B; b++)
				if (lt_rg[w][b] != lt_t.gt[w & 1][b])
					return 1;
	return 0;
}
#include "lt_gspace.h"
/* each sample: what each part sounds, by band, every other one */
static void lt_ear(int odd)
{
	if (!odd)
		return;
	for (int g = 0; g < LG_CH0; g++) {
		float *s = lt_t.s[g], x = 0.5f * lt_t.yy[g], was = 0.0f;
		LT_TAP(g, x);
		if (x == 0.0f && s[0] < 1e-9f && s[0] > -1e-9f)
			continue;
		lt_t.yy[g] = 0.0f;
		for (int b = 0; b < LT_B - 1; b++) {
			s[b] += LT_K24[b] * (x - s[b]);
			const float y = s[b] - was;
			lt_t.en[g][b] += 2.0f * y * y;
			was = s[b];
		}
		lt_t.en[g][LT_B - 1] += 2.0f * (x - was) * (x - was);
	}
}
/* each ms: how much of what comes back from the echo and the room is whose, and what it would be at the dials as they are now */
static void lt_tail(void)
{
	/* (about what each part sends to the echo, and to the room, squared: ll_synth.c) */
	static const float KD[LG_CH0] = {0.02f, 1.0f, 1.0f, 1.0f, 1.0f, 0.01f, 0.25f, 1.0f, 0.03f, 0.05f, 0.0f, 1.44f, 0.0f},
		KR[LG_CH0] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.015f, 0.5f, 1.0f, 0.04f, 0.1f, 0.36f, 0.09f, 1.0f};
	if (++lt_t.ms < 4)
		return;
	lt_t.ms = 0;
	const int ge = lt_fk[FX_DLY] == 2, gr = lt_fk[FX_ROOM] >= 2 && lt_fk[FX_ROOM] < 9;
	float gs[5] = {0};
	if (ge || gr)
		gs_tail(gs);
	const float fb = clampf(snd[S_DLY_FB] + 0.15f * env_slow + arr_fb + dub_fb, 0.0f, 0.85f), m = clampf(snd[S_DLY_MIX] + arr_dly, 0.0f, 1.0f);
	const int at = lt_t.at = (lt_t.at + 1) % LT_TN, d = (int)(ge ? gs[0] * 0.25f + 0.5f : dly_s * (1.0f / 192.0f) + 0.5f), h = ge ? (int)(gs[1] * 0.25f + 0.5f) : 0;
	const int il = (at + LT_TN - (d < 1 ? 1 : d > LT_TN - 1 ? LT_TN - 1 : d)) % LT_TN, ih = (at + LT_TN - (h < 1 ? 1 : h > LT_TN - 1 ? LT_TN - 1 : h)) % LT_TN;
	const float si = clampf(snd[S_VERB_SIZE] + 0.35f * env_slow, 0.0f, 1.0f), sz = 0.6f + 9.4f * si * si;
	const float keep = gr ? p2(-19.93f * 0.004f * 1.15f / (gs[4] > 0.1f ? gs[4] : 0.1f)) : p2(-9.9657843f * 384.0f / (sz * SR));
	const float f2 = ge ? gs[2] * gs[2] : fb * fb, m2 = ge && gr ? 0.0625f : ge ? 0.5f * gs[3] * gs[3] : 0.5f * m * m;
	for (int b = 0; b < LT_B; b++) {
		float o = 0.0f, da = 0.0f, ra = 0.0f, rn = 0.0f, a = lt_t.ya[b][il] + (ge ? lt_t.ya[b][ih] : 0.0f);
		for (int g = 0; g < LG_CH0; g++) {
			const float c = lt_slim[g] ? lt_cutb(b, lt_cl[g], lt_ch[g]) : 1.0f, w = lt_g[g] * lt_g[g] * c, u = w > 1e-4f ? lt_t.en[g][b] / w : 0.0f, now = lt_gt[g] * lt_gt[g] * c, y = lt_t.y[g][b][il] + (ge ? lt_t.y[g][b][ih] : 0.0f);
			const float e = lt_se[g] * lt_se[g], v = lt_sv[g] * lt_sv[g], eT = lt_seT[g] * lt_seT[g], vT = lt_svT[g] * lt_svT[g];
			o += y * now * eT;
			da += KD[g] * u * w * e;
			ra += KR[g] * u * w * v;
			lt_t.y[g][b][at] = KD[g] * u + f2 * lt_t.y[g][b][il];
			/* (into the room: straight, by its send; and by the echo) */
			lt_t.r[g][b] = lt_t.r[g][b] * keep + KR[g] * u;
			lt_t.re[g][b] = lt_t.re[g][b] * keep + m2 * y;
			rn += lt_t.r[g][b] * now * vT + lt_t.re[g][b] * now * eT;
			lt_t.en[g][b] = 0.0f;
		}
		const float x = a > 1e-12f ? o / a : 1.0f;
		/* (v23's own echo and the slim one: what is brought to the dials goes round again so) */
		lt_t.ya[b][at] = da + f2 * (ge ? lt_t.ya[b][il] : o);
		lt_t.ra[b] = lt_t.ra[b] * keep + ra + m2 * (ge && gr ? a : o);
		const float z = lt_t.ra[b] > 1e-12f ? rn / lt_t.ra[b] : 1.0f;
		lt_t.gt[0][b] = x > 0.985f && x < 1.015f ? 1.0f : lt_root(x > 9.0f ? 9.0f : x);
		lt_t.gt[1][b] = z > 0.985f && z < 1.015f ? 1.0f : lt_root(z > 9.0f ? 9.0f : z);
		lt_t.on |= lt_t.gt[0][b] != 1.0f || lt_t.gt[1][b] != 1.0f;
	}
}
/* after control(): what a part that is let go had sounding ends once it is silent; and what moves it, for who plays it instead */
static drum lt_ld;                      /* the last drum as it began, and its lane + 1; the last crackle */
static crackle lt_lc;
static int lt_ldn;
static void lt_ms(void)
{
	if (lt_dn1) {
		lt_ld = dr[lt_dn1 - 1];
		lt_ldn = lt_dn1;
		lt_dn1 = 0;
	}
	if (lt_cn1) {
		for (int k = 0; k < NCRK; k++)
			if (ck[k].on && ck[k].ramp == 16 && ck[k].env == 1.0f)
				lt_lc = ck[k];
		lt_cn1 = 0;
	}
	if (lt_any)
		for (int k = 0; k < NSLOT; k++)
			if (sl[k].on && lt_silent(LT_OF[sl[k].part]))
				sl[k].on = 0;
	if (lt_silent(LG_DRUMS)) {
		for (int k = 0; k < NDRUM; k++)
			dr[k].on = 0;
		stir_a = 0.0f;
	}
	if (lt_silent(LG_HATS))
		for (int k = 0; k < NCRK; k++)
			ck[k].on = 0;
	lt_flush();
	if (lt_look && !lt_mute)
		lt_tail();
	if (lt_look) {
		for (int k = 0; k < NSLOT; k++)
			lt_act[LT_OF[sl[k].part]] += sl[k].on && sl[k].wait <= 0;
		for (int k = 0; k < NDRUM; k++)
			lt_act[LG_DRUMS] += dr[k].on != 0;
		for (int k = 0; k < NCRK; k++)
			lt_act[LG_HATS] += ck[k].on && ck[k].wait <= 0;
		lt_act[LG_PAD] += cur[LP_BODY] * play_s > 0.0005f && !lt_silent(LG_PAD);
		lt_act[LG_WIND] += cur[LP_NOISE] * play_s > 0.0005f && !lt_silent(LG_WIND);
		lt_act[LG_SIREN] += sn_t > 0.0f;
		lt_act[LG_HAMMER] += hm_env > 1e-4f;
	}
	int moved = 0;
	for (int t = 0; t < PADT; t++)
		moved |= pad_ft[t] != lt_chord[t];
	if (moved && pad_have) {
		float n[PADT];
		for (int t = 0; t < PADT; t++) {
			lt_chord[t] = pad_ft[t];
			n[t] = 69.0f + 12.0f * lg2((pad_ft[t] > 8.0f ? pad_ft[t] : 8.0f) * (1.0f / 440.0f));
		}
		lt_event(LE_CHORD, LG_PAD, n[0], n[1], n[2], clampf(2.0f * snd[S_PAD_EXT], 0.0f, 1.0f) > 0.3f ? n[3] : 0.0f, 0.0f, 0.0f);
	}
	if (!lt_zz_)
		lt_slim_ms();
	if (lt_ms_ >= 10)
		return;
	float *c = &lt_ctl[LC_N * lt_ms_++];
	const float rn = clampf(snd[S_RAIN], 0.0f, 1.0f) * clampf((env_fast - 0.55f) * 3.0f, 0.0f, 1.0f) * play_s, fl = rn > 0.001f ? 1.0f - rn * (1.0f - rn_g) : 1.0f;
	c[LC_PAD] = clampf(cur[LP_BODY], 0.0f, 1.0f) * play_s * gate * swell * mg4[0] * arr_g[0] * (1.0f + 0.8f * snd[S_THICK] * env_slow) * fl;
	c[LC_PAD_OPEN] = lt_open;
	c[LC_PAD_TREM] = trem_d * sinv(trem_ph);
	if (lt_zz_ && cur[LP_NOISE] < 1e-4f)
		c[LC_WIND] = 0.0f, c[LC_WIND_LOW] = c[LC_WIND_BAND] = 0.5f, c[LC_WIND_HZ] = 600.0f;
	else {
		const float wlp = clampf(snd[S_WIND_LP], 0.0f, 1.0f), m = wind_m;
		c[LC_WIND] = clampf(cur[LP_NOISE], 0.0f, 1.0f) * play_s * 0.3f * gust_g * mg4[0] * (1.0f - 0.25f * m) * (1.0f - 0.55f * snd[S_THICK] * m) * (1.0f - 0.6f * wlp) * fl;
		c[LC_WIND_LOW] = 0.4f + 0.45f * m + 0.4f * wlp;
		c[LC_WIND_BAND] = (0.75f - 0.35f * m) * (1.0f - 0.7f * wlp);
		c[LC_WIND_HZ] = fc_base * 1.6f * p2(-2.5f * m - 1.5f * snd[S_THICK] * m - 2.0f * wlp);
	}
	float u = sn_t * sn_rate;
	u -= (float)(int)u;
	c[LC_SIREN] = sn_t > 0.0f ? sn_env * 0.007f * mg4[0] * play_s : 0.0f;
	c[LC_SIREN_HZ] = sn_t > 0.0f ? sn_f * p2(0.7f * u * u) : 0.0f;
	c[LC_LEAD] = mg4[1] * arr_g[1];
	c[LC_BASS] = mg4[2] * arr_g[2];
	c[LC_COMP] = mg4[3] * arr_g[4];
	c[LC_DRUMS] = mg4[3] * arr_g[3];
	c[LC_HATS] = mg4[3] * arr_g[3];
	c[LC_OPEN] = lg2(cutmul) + 2.5f * (clampf(cur[LP_MORPH], 0.0f, 1.0f) - 0.5f);
	c[LC_STIR] = stir_want;
	if (lt_zz_ && lt_ms_ > 1)
		return;
	lt_space[0] = clampf(snd[S_DLY_MIX] + arr_dly, 0.0f, 1.0f);
	lt_space[1] = clampf(snd[S_DLY_FB] + 0.15f * env_slow + arr_fb + dub_fb, 0.0f, 0.85f);
	lt_space[2] = dly_t / (SR * (grid > 0.01f ? grid : 0.25f));
	lt_space[3] = wet_g;
	lt_space[4] = clampf(snd[S_VERB_SIZE] + 0.35f * env_slow, 0.0f, 1.0f);
	lt_space[5] = 15.0f / (grid > 0.01f ? grid : 0.25f);
}
/* a millisecond with no sound to make: what the sample loop moves on, moved on */
static void lt_sleep(void)
{
	lt_zz = 1;
	control();
	lt_zz = 0;
	for (int k = 0; k < 4; k++) {
		mute_g[k] += (mute_t[k] - mute_g[k]) * 0.0015f * (float)SUB;
		wv_g[k] += (wv_t[k] - wv_g[k]) * (float)SUB * (0.0009f - 0.00075f * env_slow * snd[S_WEAVE]);
		mg4[k] = mute_g[k] * wv_g[k] * (k == 1 || k == 2 ? dens_g : 1.0f);
	}
	gate += ((chop_n > 0 ? 0.0f : 1.0f) - gate) * 0.38f;
	chop_n = chop_n > SUB ? chop_n - SUB : 0;
	trem_ph += trem_inc * (float)SUB;
	trem_ph -= (float)(int)trem_ph;
	if (sn_t > 0.0f) {
		sn_t += 0.001f;
		const float tgt = sn_t < sn_len ? 1.0f : 0.0f;
		sn_env += (tgt - sn_env) * (tgt > sn_env ? 0.019f : 0.0072f);
		if (sn_t > sn_len + 1.5f)
			sn_t = sn_env = 0.0f;
	}
	if ((rn_hold -= SUB) <= 0) {
		const float a = 0.5f + 0.5f * noise(), b = 0.5f + 0.5f * noise();
		rn_hold = (int)(SR * (0.02f + 0.07f * b));
		rn_t = a < 0.3f ? 0.3f : a < 0.5f ? 0.6f : 0.85f + 0.15f * b;
	}
	rn_g += (rn_t - rn_g) * 0.21f;
	since_step += SUB;
	hm_env = 0.0f;
	lt_mv = 0;
	lt_wp = 0;
	lt_fx = 1.0f;
	for (int g = 0; g < LG_N; g++)
		lt_g[g] = lt_gt[g];
	lt_fmv = 0;
	if (!lt_mute || lt_any)
		lt_any = 1;
	lt_zz_ = 1;
	lt_ms();
	lt_zz_ = 0;
}
/* and Lesnoto alone, as at the end of ls_render's loop */
static inline void lt_lesnoto(float *l, float *r)
{
	lg_w += (lg_wt - lg_w) * 0.0005f;
	*l = *r = 0.0f;
	if (lg_w > 1e-4f || lg_wt > 0.0f) {
		if (lg_away > (uint32_t)(30.0f * SR))
			lg_start();
		lg_away = 0;
		float ga, gb;
		lg_render(&ga, &gb, 1);
		const float gg = sinv(0.25f * lg_w) * vol_s * (1.0f / 0.7f);
		*l = ga * gg;
		*r = gb * gg;
	} else
		lg_away++;
}
/* a part that rests plays its last note again, at most a second and a half of it: so that a dial is heard then too (the page asks) */
int lt_hear(int g)
{
	if (g < 0 || g >= LG_CH0 || lt_out[g] || lt_mute)
		return 0;
	if (g == LG_HAMMER) {
		const float v = snd[S_HAMMER] * play_s;
		if (lt_hmf <= 0.0f || v < 0.02f || hm_env > 1e-3f)
			return 0;
		hm_env = 1.0f;
		hm_ph = hm_n = 0.0f;
		hm_f = lt_hmf;
		hm_vel = lt_hmv / v;
		return 1;
	}
	if (g == LG_DRUMS) {
		if (!lt_ldn || dr[lt_ldn - 1].on)
			return 0;
		dr[lt_ldn - 1] = lt_ld;
		dr_any = 1;
		return 1;
	}
	if (g == LG_HATS) {
		for (int i = 0; lt_lc.on && i < NCRK; i++)
			if (!ck[i].on) {
				ck[i] = lt_lc;
				ck[i].wait = 0;
				ck_any = 1;
				return 1;
			}
		return 0;
	}
	if (!lt_ln[g].on)
		return 0;
	for (int i = 0; i < NSLOT; i++)
		if (!sl[i].on) {
			sl[i] = lt_ln[g];
			sl[i].wait = 0;
			sl[i].age = age++;
			sl[i].gate = sl[i].gate > 72000 ? 72000 : sl[i].gate;
			sl_any = 1;
			return 1;
		}
	return 0;
}
