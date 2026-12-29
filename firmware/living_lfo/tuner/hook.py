#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""hook.py IN OUT: v23's ll_synth.c with side C's hooks in it (lt.h). Every line put in is one of these; none is taken out or changed without LL_TUNE."""
import sys
s = open(sys.argv[1]).read()
def put(old, new, n=1):
    global s
    assert s.count(old) == n, (s.count(old), old)
    s = s.replace(old, new)
put("static slot sl[NSLOT];", "static slot sl[NSLOT + 1];                       /* (the last: a note that is handed on, lt.h) */")
put("	float gbuf[48], ghb[11];\n} slot;\n", "	float gbuf[48], ghb[11];\n	int sli;                            /* (its slim copy's cycles, lt_slim.h; how much of it is heard, and on its way; its phase) */\n	float slw, sld, slp, lfc;           /* (which of its cycles; its filter, Hz) */\n	uint32_t slq;\n} slot;\n")
# the state it needs is all declared by here
put("/* ---- drums ---- */\ntypedef struct {", "#include \"lt_in.h\"\n/* ---- drums ---- */\ntypedef struct {")
# a note
put("""	const int i = grab(kind);
	slot *s = &sl[i];
	const int part_was = part_next;
""", """	lt_flush();
	const int part_was = part_next, lt_own = part_was >= 0 ? part_was : kind == K_BASS ? P_BASS : kind == K_COMP ? P_COMP : kind == K_ARPBASS ? P_V0 : P_OTHER;
	const int i = lt_gone(lt_own) ? NSLOT : grab(kind);
	slot *s = &sl[i];
""")
put("""#ifdef LL_LEAN
	if (lg_midi_mode())                              /* (v22: Glag plays it""", """	if (lt_note(i, s->part, midi, vel, length, wait)) {
		s->on = 0;
		return i;
	}
#ifdef LL_LEAN
	if (lg_midi_mode())                              /* (v22: Glag plays it""")
put("""static void damp(int i, uint32_t a)
{
""", """static void damp(int i, uint32_t a)
{
	if (i >= 0)
		lt_damp(a);
""")
# the kit, the crackles, the hammer
put("""		vel *= RR_V[rr];
	}
	drum *k = &dr[d];
""", """		vel *= RR_V[rr];
	}
	if (lt_drum(d, vel))
		return;
	drum *k = &dr[d];
""")
put("""		return;
#endif
	int best = 0;
	for (int i = 0; i < NCRK; i++)
""", """		return;
#endif
	if (lt_hat(wait, amp, hat, ghost))
		return;
	int best = 0;
	for (int i = 0; i < NCRK; i++)
""")
put("""	hm_vel = ACC[hm_k % 3] * (0.85f + 0.3f * h01(cur_st, 384u + (uint32_t)hm_k));
	hm_k++;
""", """	hm_vel = ACC[hm_k % 3] * (0.85f + 0.3f * h01(cur_st, 384u + (uint32_t)hm_k));
	hm_k++;
	if (lt_knock(hm_f, hm_vel * snd[S_HAMMER] * play_s))
		hm_env = 0.0f;
""")
# how far the drone's filter is open: octaves over its root
put("""		(0.35f + 0.65f * swell),
		2.0f - 1.3f * res);
""", """		(0.35f + 0.65f * swell),
		2.0f - 1.3f * res);
	lt_open = 1.0f + 5.0f * morph + 1.5f * snd[S_THICK] * env_slow + tdx + lg2(cutmul * (0.35f + 0.65f * swell));
""")
# how far each note's filter is open
put("			svf_set(&s->fc, s->f0 * key_track", "			svf_set(&s->fc, s->lfc = s->f0 * key_track")
put("			svf_set(&s->fc, s->f0 * (2.5f + 5.0f * s->env)", "			svf_set(&s->fc, s->lfc = s->f0 * (2.5f + 5.0f * s->env)")
put("			svf_set(&s->fc, s->f0 * (2.0f + 3.0f * s->env)", "			svf_set(&s->fc, s->lfc = s->f0 * (2.0f + 3.0f * s->env)")
put("			s->hk = 1.0f - p2(-9.0647f * fc * (1.0f / SR));", "			s->lfc = fc;\n			s->hk = 1.0f - p2(-9.0647f * fc * (1.0f / SR));")
put("						tr = 1.0f - (0.15f + 0.4f * u) * 0.5f * (1.0f + sinv(s->trem));\n", "						tr = LT_TR(1.0f - (0.15f + 0.4f * u) * 0.5f * (1.0f + sinv(s->trem)));\n")
# a sample
put("""	smp_clk += (uint32_t)n;
	for (int i = 0; i < n; i++) {
		if (subpos == 0) {
			control();
""", """	smp_clk += (uint32_t)n;
	if (lt_asleep()) {
		if (!lt_slept) {                        /* (its echo and room do not wait for it) */
			lt_slept = 1;
			lt_empty();
		}
		for (int i = 0; i < n; i++) {
			if (subpos == 0) {
				lt_now = lt_base + i;
				lt_sleep();
			}
			subpos = subpos + 1 == SUB ? 0 : subpos + 1;
			lt_lesnoto(&L[i], &R[i]);
		}
		lt_now = lt_base += n;
		return;
	}
	lt_slept = 0;
	for (int i = 0; i < n; i++) {
		if (lt_mv | lt_wp)
			lt_move();
		if (lt_fmv)
			lt_fade();
		if (subpos == 0) {
			lt_now = lt_base + i;
			control();
			lt_ms();
""")
put("void ls_render(float *L, float *R, int n)\n#endif\n{\n", "void ls_render(float *L, float *R, int n)\n#endif\n{\n")
put("""#else
		if (body > 0.0005f) {
#endif
""", """#else
		if (body > 0.0005f && !lt_silent(LG_PAD)) {
#endif
""")
put("			const float a = pad_as;\n", "			const float a = pad_as * lt_level(LG_PAD), pw = lt_sw[LG_PAD];\n")
put("			float pl = 0.0f, pr = 0.0f;\n			for (int t = 0; t < PADT; t++)\n", "			float pl = 0.0f, pr = 0.0f;\n			if (lt_sw[LG_PAD] < 1.0f)\n			for (int t = 0; t < PADT; t++)\n")
put("			const float dl = (svf_run(&pad_sl, &pad_c, pl, g_lp, g_bp, g_hp) * (1.0f - 0.3f * td) +\n				0.45f * td * thk_l + sb) * a", "			const float dl = LT_PADX(0, svf_run(&pad_sl, &pad_c, pl, g_lp, g_bp, g_hp) * (1.0f - 0.3f * td) +\n				0.45f * td * thk_l + sb) * a")
put("			const float drr = (svf_run(&pad_sr, &pad_c, pr, g_lp, g_bp, g_hp) * (1.0f - 0.3f * td) +\n				0.45f * td * thk_r + sb) * a", "			const float drr = LT_PADX(1, svf_run(&pad_sr, &pad_c, pr, g_lp, g_bp, g_hp) * (1.0f - 0.3f * td) +\n				0.45f * td * thk_r + sb) * a")
put("			send += 0.5f * (dl + drr);\n			dsend += 0.3f * snd[S_CRK_FORM] * (dl + drr);", "			send += 0.5f * (dl + drr) * lt_sv[LG_PAD];\n			dsend += 0.3f * snd[S_CRK_FORM] * (dl + drr) * lt_se[LG_PAD];")
put("				const float z = tsub_lp[1] * a * tsub_w * 0.13f;\n", "				const float z = (pw <= 0.0f ? tsub_lp[1] : pw * lt_p48[2][sp] + (1.0f - pw) * tsub_lp[1]) * a * tsub_w * 0.13f;\n")
put("			const float ch = clampf(snd[S_PAD_CHORUS], 0.0f, 1.0f);\n			l += dl * (1.0f - 0.5f * ch);\n", "			const float ch = clampf(snd[S_PAD_CHORUS], 0.0f, 1.0f);\n			lt_see(LG_PAD, dl);\n			l += dl * (1.0f - 0.5f * ch);\n")
put("		if (wind > 0.0005f) {\n", "		const float ww = lt_sw[LG_WIND];\n		if (ww > 0.0f) {\n			LT_MK(60);\n			const float a = lt_level(LG_WIND) * ww, wl = a * lt_w48[0][sp], wr = a * lt_w48[1][sp];\n			lt_see(LG_WIND, wl);\n			l += wl;\n			r += wr;\n			send += 0.3f * lt_sv[LG_WIND] * (wl + wr);\n			dsend += (lt_se[LG_WIND] - 1.0f > 0.0f ? lt_se[LG_WIND] - 1.0f : 0.0f) * 0.3f * (wl + wr);\n		}\n		if (wind > 0.0005f && !lt_silent(LG_WIND) && ww < 1.0f) {\n")
put("a = wind * 0.3f * gust_g * mg4[0] * (1.0f - 0.25f * m) *\n", "a = lt_level(LG_WIND) * (1.0f - ww) * wind * 0.3f * gust_g * mg4[0] * (1.0f - 0.25f * m) *\n")
put("			l += wl;\n			r += wr;\n			send += 0.3f * (wl + wr);\n", "			lt_see(LG_WIND, wl);\n			l += wl;\n			r += wr;\n			send += 0.3f * (wl + wr);\n")
put("* sn_env * 0.007f * mg4[0] * play_s;   /* (v17: 80 % quieter, asked) */\n", "* sn_env * 0.007f * mg4[0] * play_s * lt_level(LG_SIREN);   /* (v17: 80 % quieter, asked) */\n			lt_see(LG_SIREN, y);\n")
put("		if (sn_t > 0.0f) {\n			sn_t += 1.0f / SR;\n", """		if (lt_ar.si) {
			LT_MK(60);
			const float y = lt_y48[0][sp] * lt_level(LG_SIREN);
			lt_see(LG_SIREN, y);
			l += 0.6f * y;
			r += 0.4f * y;
			dsend += 1.2f * lt_se[LG_SIREN] * y;
			send += 0.3f * lt_sv[LG_SIREN] * y;
		} else if (sn_t > 0.0f) {
			sn_t += 1.0f / SR;
""")
put("				hm_vel * snd[S_HAMMER] * play_s;\n", "				hm_vel * snd[S_HAMMER] * play_s * lt_level(LG_HAMMER);\n			lt_see(LG_HAMMER, 0.3f * y);\n")
put("		if (hm_env > 1e-4f) {\n			hm_ph += ", """		if (lt_ar.hm) {
			LT_MK(60);
			const float y = lt_y48[1][sp] * lt_level(LG_HAMMER);
			lt_see(LG_HAMMER, 0.3f * y);
			l += 0.025f * y;
			r += 0.02f * y;
			send += 0.3f * lt_sv[LG_HAMMER] * y;
			dsend += (lt_se[LG_HAMMER] > 1.0f ? lt_se[LG_HAMMER] - 1.0f : 0.0f) * 0.3f * y;
		} else if (hm_env > 1e-4f) {
			hm_ph += """)
put("				const float mg = c->hat ? mg4[3] * arr_g[3] : mg4[3];   /* (v12b: the ghosts and vinyl too go with the groove's mute) */\n",
    "				const float mg = c->hat ? mg4[3] * arr_g[3] : mg4[3];   /* (v12b: the ghosts and vinyl too go with the groove's mute) */\n				if (lt_any)\n					y *= lt_g[LG_HATS];\n				lt_see(LG_HATS, y * mg);\n")
put("""				arr_g[s->kind == K_LEAD ? 1 : s->kind == K_COMP ? 4 : 2];
""", """				arr_g[s->kind == K_LEAD ? 1 : s->kind == K_COMP ? 4 : 2];
			if (lt_any)
				y *= lt_g[LT_OF[s->part]];
			lt_see(LT_OF[s->part], y);
""")
put("""	const float lv = snd[S_DR_LVL] * 0.6f * mg4[3] * arr_g[3];
""", """	const float lv = snd[S_DR_LVL] * 0.6f * mg4[3] * arr_g[3] * lt_level(LG_DRUMS);
	lt_see(LG_DRUMS, dl * lv);
""")
put("		if (ck_any) {\n			int hats = 0;", "		const float ha_[4] = {l, r, send, dsend};\n		if (lt_sw[LG_HATS] > 0.0f)\n			lt_four(1, sp, lt_h48, lt_level(LG_HATS), lt_sv[LG_HATS], lt_se[LG_HATS], &l, &r, &send, &dsend);\n		else if (ck_any) {\n			int hats = 0;")
put("		/* notes */\n		vib_ph", "		lt_join(1, ha_, &l, &r, &send, &dsend);\n		/* notes */\n		vib_ph")
put("		if (dr_any)\n			drums(&l, &r, &send, &dsend);\n", "		const float da_[4] = {l, r, send, dsend};\n		if (lt_sw[LG_DRUMS] > 0.0f)\n			lt_four(0, sp, lt_d48, lt_level(LG_DRUMS), lt_sv[LG_DRUMS], lt_se[LG_DRUMS], &l, &r, &send, &dsend);\n		else if (dr_any)\n			drums(&l, &r, &send, &dsend);\n		lt_join(0, da_, &l, &r, &send, &dsend);\n		if (lt_look)\n			lt_ear(sp & 1);\n")
put("			s->menv *= s->mdec;\n			float inc = s->inc * s->orr;\n			s->n++;\n", "			s->menv *= s->mdec;\n			if (s->sli) {\n				s->slw = clampf(s->slw + s->sld, 0.0f, 1.0f);\n				if (s->slw >= 1.0f) {               /* (its slim copy, by itself) */\n					s->n++;\n					y = s->gbuf[sp];\n					goto shaped;\n				}\n				if (s->slw <= 0.0f && s->sld < 0.0f) {\n					s->sli = 0;\n					s->sld = 0.0f;\n				}\n			}\n			float inc = s->inc * s->orr;\n			s->n++;\n")
put("			y *= (s->sq ? s->env * s->env : s->env) * s->amp * s->shg", "			if (s->sli)\n				y += s->slw * (s->gbuf[sp] - y);\n		shaped:\n			LT_SHAPE(k, s, y);\n			y *= (s->sq ? s->env * s->env : s->env) * s->amp * s->shg")
put("			l += dl;\n			r += dr;\n			cl += kc * yl;\n", "			ks *= lt_sv[LT_OF[s->part]];\n			kd *= lt_se[LT_OF[s->part]];\n			l += dl;\n			r += dr;\n			cl += kc * yl;\n")
# the effects: v23's own of each while it is wanted, the others beside it (lt_slim.h)
put("""		cho_buf[0][cho_pos] = cl;
		cho_buf[1][cho_pos] = cr;
""", """		if (lt_fw[FX_CHO][0] > 0.0f) {
		cho_buf[0][cho_pos] = cl;
		cho_buf[1][cho_pos] = cr;
""")
put("			const float ol = rd_frac(cho_buf[0], CHO_N, cho_pos, d0);\n			const float orr = rd_frac(cho_buf[1], CHO_N, cho_pos, d1);\n", "			const float ol = rd_frac(cho_buf[0], CHO_N, cho_pos, d0) * lt_fx * lt_fw[FX_CHO][0];\n			const float orr = rd_frac(cho_buf[1], CHO_N, cho_pos, d1) * lt_fx * lt_fw[FX_CHO][0];\n")
put("		cho_pos = cho_pos + 1 == CHO_N ? 0 : cho_pos + 1;\n", "		cho_pos = cho_pos + 1 == CHO_N ? 0 : cho_pos + 1;\n		}\n		if (!lt_plain)\n			lt_chorus(sp, cl, cr, &l, &r, &send);\n")
put("""		/* delay: ping-pong, darkened and saturated in the loop */
		{
			dly_s""", """		/* delay: ping-pong, darkened and saturated in the loop */
		const float dsend_ = dsend;
		if (lt_fw[FX_DLY][0] > 0.0f) {
			dly_s""")
put("			const float ol = rd_frac(dly_buf[0], DLY_N, dly_pos, dly_s);\n			const float orr = rd_frac(dly_buf[1], DLY_N, dly_pos, dly_s);\n",
    "			const float ol = lt_ret(0, 0, rd_frac(dly_buf[0], DLY_N, dly_pos, dly_s));\n			const float orr = lt_ret(0, 1, rd_frac(dly_buf[1], DLY_N, dly_pos, dly_s));\n")
put("			const float m = clampf(snd[S_DLY_MIX] + arr_dly, 0.0f, 1.0f);\n			l += m * ol;\n			r += m * orr;\n			send += 0.5f * m * (ol + orr);\n		}\n",
    "			const float m = clampf(snd[S_DLY_MIX] + arr_dly, 0.0f, 1.0f) * lt_am[0] * lt_fw[FX_DLY][0];\n			l += m * ol;\n			r += m * orr;\n			send += 0.5f * m * (ol + orr);\n		}\n		if (!lt_plain)\n			lt_echo(sp, dsend_, &l, &r, &send);\n")
put("		pre_buf[pre_pos] = send * 0.35f;\n", "		float wl = 0.0f, wr = 0.0f;\n		if (lt_fw[FX_ROOM][0] > 0.0f) {\n		pre_buf[pre_pos] = send * 0.35f;\n")
put("		const float wl = (y[0] - y[2] + y[4] - y[6]) * 0.5f;\n		const float wr = (y[1] - y[3] + y[5] - y[7]) * 0.5f;\n		l = l * dry_g + wl * wet_g;\n		r = r * dry_g + wr * wet_g;\n",
    "		wl = lt_ret(1, 0, (y[0] - y[2] + y[4] - y[6]) * 0.5f);\n		wr = lt_ret(1, 1, (y[1] - y[3] + y[5] - y[7]) * 0.5f);\n		}\n		if (!lt_plain)\n			lt_rooms(sp, send, &wl, &wr);\n		l = l * dry_g + wl * wet_g * lt_am[1];\n		r = r * dry_g + wr * wet_g * lt_am[1];\n")
put("""		wow_buf[0][wow_pos] = l;
		wow_buf[1][wow_pos] = r;
		{
""", """		const float dry_[2] = {l, r};
		if (lt_fw[FX_TAPE][0] > 0.0f) {
		if (lt_fill & 1) {
			lt_fill &= ~1;
			for (int i = 0; i < WOW_N; i++) {
				wow_buf[0][i] = l;
				wow_buf[1][i] = r;
			}
		}
		wow_buf[0][wow_pos] = l;
		wow_buf[1][wow_pos] = r;
		{
""")
put("		wow_pos = wow_pos + 1 == WOW_N ? 0 : wow_pos + 1;\n\n		post_dry(&l, &r);\n", """		wow_pos = wow_pos + 1 == WOW_N ? 0 : wow_pos + 1;
		}

		if (lt_plain)
			post_dry(&l, &r);
		else {
			lt_dry(FX_TAPE, sp, dry_[0], dry_[1], lt_fw[FX_TAPE][9], &l, &r);
			lt_post(sp, &l, &r);
		}
""")
put("/* drive */\n	{\n", "/* drive */\n	if (lt_split != 2) {\n")
put("	/* lo-fi: fewer samples, fewer bits, darker */\n	{\n", "	/* lo-fi: fewer samples, fewer bits, darker */\n	if (lt_split != 2) {\n")
put("	 * let back over 1.5 s, darker while it is; unity everywhere else */\n	{\n", "	 * let back over 1.5 s, darker while it is; unity everywhere else */\n	if (lt_split != 1) {\n")
put("	 * control()'s, gliding across the millisecond */\n	{\n", "	 * control()'s, gliding across the millisecond */\n	if (lt_split != 1) {\n")
put("static void post_dry(float *pl, float *pr);\n#endif\n#ifdef LL_LEAN\nstatic void ls_core", "static void post_dry(float *pl, float *pr);\n#endif\n#include \"lt_slim.h\"\n#define LT_PADX(c, own) (pw <= 0.0f ? (own) : pw >= 1.0f ? lt_p48[c][sp] : pw * lt_p48[c][sp] + (1.0f - pw) * (own))\n#ifdef LL_LEAN\nstatic void ls_core")
# Lesnoto, by itself: the end of the sample loop, for when the rest is asleep
put("		} else {\n			lg_away++;\n			L[i] = o2[0];\n			R[i] = o2[1];\n		}\n	}\n}", "		} else {\n			lg_away++;\n			L[i] = o2[0];\n			R[i] = o2[1];\n		}\n	}\n	lt_now = lt_base += n;\n}")
put("/* ---- once a millisecond ---- */\nstatic void control(void)\n{\n", "/* ---- once a millisecond ---- */\nstatic void control(void);\n#include \"lt_ms.h\"\nstatic void control(void)\n{\n")
put("	lg_start();                          /* (v19: Lesnoto Brass from its first sample) */\n", "	lg_start();                          /* (v19: Lesnoto Brass from its first sample) */\n	lt_start();\n")
put("	n_shed = !gov_on ? 0 : need > keep ? need : keep;\n", "	n_shed = !gov_on ? 0 : need > keep ? need : keep;\n	n_shed = lt_govern(n_shed, eng->out.harbor, eng->out.tpos);\n")
# asleep (every part let go): what only sets v23's own sounds and effects is not worked out
put("	if (!mmc) {\n	/* drone: tones glide to the chord; the detune sets how many oscillators sound */\n", "	if (!mmc) {\n	if (!lt_zz) {\n	/* drone: tones glide to the chord; the detune sets how many oscillators sound */\n")
put("	for (int t = 0; t < PADT; t++)\n		for (int j = 0; j < PADV; j++) {\n", "	static int pt_;\n	pt_ = pt_ + 1 >= PADT ? 0 : pt_ + 1;\n	for (int t = lt_all ? pt_ : 0; t < (!lt_all ? PADT : cur[LP_BODY] * play_s > 0.0005f ? pt_ + 1 : 0); t++)      /* (all slim: one a millisecond) */\n		for (int j = 0; j < PADV; j++) {\n")
put("	sub_g = 0.75f * clampf(snd[S_PAD_SUB], 0.0f, 1.0f);\n	/* the swell:", "	sub_g = 0.75f * clampf(snd[S_PAD_SUB], 0.0f, 1.0f);\n	}\n	/* the swell:")
put("	svf_set(&pad_c, pad_f[0]", "	if (!lt_zz)\n	svf_set(&pad_c, lt_pfc = pad_f[0]")
put("	svf_set(&wind_c, fc_base", "	if (!lt_zz)\n	svf_set(&wind_c, fc_base")
put("	if (!mmc)\n		for (int i = 0; i < 8; i++)\n			fdn_g[i]", "	if (!mmc && !lt_zz && !lt_all)\n		for (int i = 0; i < 8; i++)\n			fdn_g[i]")
put("	/* Glag's glue: its gain from the peak, once a millisecond */\n	{", "	/* Glag's glue: its gain from the peak, once a millisecond */\n	if (!lt_zz && !lt_all) {")
put("	for (int k = 0; k < LL_NP; k++)\n		cur[k] += (tgt[k] - cur[k]) * 0.08f;\n", "	if (lt_zz || lt_all) {                  /* (a quarter of the values each millisecond, four times as far) */\n		static int q;\n		q = (q + 1) & 3;\n		for (int k = q; k < LL_NP; k += 4)\n			cur[k] += (tgt[k] - cur[k]) * 0.2836f;\n		for (int k = q; k < S_N; k += 4)\n			snd[k] += (snd_t[k] - snd[k]) * 0.1147f;\n	} else\n	for (int k = 0; k < LL_NP; k++)\n		cur[k] += (tgt[k] - cur[k]) * 0.08f;\n")
put("#else\n	for (int k = 0; k < S_N; k++)\n		snd[k] += (snd_t[k] - snd[k]) * 0.03f;\n#endif", "#else\n	if (!lt_zz && !lt_all)\n	for (int k = 0; k < S_N; k++)\n		snd[k] += (snd_t[k] - snd[k]) * 0.03f;\n#endif")
put("	gv_vib += 5.1f * GV_DT;\n", "	if (!lt_zz) {\n	gv_vib += 5.1f * GV_DT;\n")
put("	gv_l0 = sinv(gv_les);\n", "	gv_l0 = sinv(gv_les);\n	}\n")
put("		float u = gph - (float)(int)gph;\n		const float c1", "		if (lt_zz && gs < 0.001f && gust_g > 0.999f) {\n			gust_g = 1.0f;\n			goto still;\n		}\n		float u = gph - (float)(int)gph;\n		const float c1")
put("		gust_g = gw > gust_g ? (gw - gust_g > 0.001f ? gust_g + 0.001f : gw) : gw;\n	}\n", "		gust_g = gw > gust_g ? (gw - gust_g > 0.001f ? gust_g + 0.001f : gw) : gw;\n	still:;\n	}\n")
# (Glag's voices inside v23: their part's cuts while it is slim, before they are brought up to 48 kHz. A copy of ll_gv.h with that in it)
import os
g = open(os.path.join(os.path.dirname(sys.argv[1]), "ll_gv.h")).read()
assert g.count("	gv_up(s, x);") == 1
open(os.path.join(os.path.dirname(os.path.abspath(sys.argv[2])), "lt_gv.h"), "w").write(g.replace("	gv_up(s, x);", "	lt_gcut(s, x);\n	gv_up(s, x);"))
put('#include "ll_gv.h"', 'static void lt_gcut(slot *s, float *x);    /* (lt_slim.h) */\n#include "lt_gv.h"')
put("			} else if (!gv_block(s, s->amp, i)) {\n", "			} else if (!lt_gvb(s, i)) {\n")
open(sys.argv[2], "w").write(s)
