/* SPDX-License-Identifier: MIT
 * lt.h: inside ll_synth.c, after control(). */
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
}
/* after control(): what a part that is let go had sounding ends once it is silent; and what moves it, for who plays it instead */
static void lt_ms(void)
{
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
