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
put("static int part_next = -1;\n", "static int part_next = -1;\n")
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
		if (lt_mv | lt_wp | lt_t.on)
			lt_move();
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
put("			const float a = pad_as;\n", "			const float a = pad_as * lt_level(LG_PAD);\n")
put("			const float ch = clampf(snd[S_PAD_CHORUS], 0.0f, 1.0f);\n			l += dl * (1.0f - 0.5f * ch);\n", "			const float ch = clampf(snd[S_PAD_CHORUS], 0.0f, 1.0f);\n			lt_see(LG_PAD, dl);\n			l += dl * (1.0f - 0.5f * ch);\n")
put("		if (wind > 0.0005f) {\n", "		if (wind > 0.0005f && !lt_silent(LG_WIND)) {\n")
put("a = wind * 0.3f * gust_g * mg4[0] * (1.0f - 0.25f * m) *\n", "a = lt_level(LG_WIND) * wind * 0.3f * gust_g * mg4[0] * (1.0f - 0.25f * m) *\n")
put("			l += wl;\n			r += wr;\n			send += 0.3f * (wl + wr);\n", "			lt_see(LG_WIND, wl);\n			l += wl;\n			r += wr;\n			send += 0.3f * (wl + wr);\n")
put("* sn_env * 0.007f * mg4[0] * play_s;   /* (v17: 80 % quieter, asked) */\n", "* sn_env * 0.007f * mg4[0] * play_s * lt_level(LG_SIREN);   /* (v17: 80 % quieter, asked) */\n			lt_see(LG_SIREN, y);\n")
put("				hm_vel * snd[S_HAMMER] * play_s;\n", "				hm_vel * snd[S_HAMMER] * play_s * lt_level(LG_HAMMER);\n			lt_see(LG_HAMMER, 0.3f * y);\n")
put("				const float mg = c->hat ? mg4[3] * arr_g[3] : mg4[3];   /* (v12b: the ghosts and vinyl too go with the groove's mute) */\n",
    "				const float mg = c->hat ? mg4[3] * arr_g[3] : mg4[3];   /* (v12b: the ghosts and vinyl too go with the groove's mute) */\n				if (lt_any)\n					y *= lt_g[LG_HATS];\n				lt_see(LG_HATS, y * mg);\n")
put("""				arr_g[s->kind == K_LEAD ? 1 : s->kind == K_COMP ? 4 : 2];
""", """				arr_g[s->kind == K_LEAD ? 1 : s->kind == K_COMP ? 4 : 2];
			if (lt_any)
				y *= lt_g[LT_OF[s->part]];
			lt_see(LT_OF[s->part], y);
			LT_CAP(k, s, y);
""")
put("""	const float lv = snd[S_DR_LVL] * 0.6f * mg4[3] * arr_g[3];
""", """	const float lv = snd[S_DR_LVL] * 0.6f * mg4[3] * arr_g[3] * lt_level(LG_DRUMS);
	lt_see(LG_DRUMS, dl * lv);
""")
# the effects
put("""			const float orr = rd_frac(cho_buf[1], CHO_N, cho_pos, d1);
			l += ol;
""", """			const float orr = rd_frac(cho_buf[1], CHO_N, cho_pos, d1) * lt_fx;
			l += ol;
""")
put("			const float ol = rd_frac(cho_buf[0], CHO_N, cho_pos, d0);\n", "			const float ol = rd_frac(cho_buf[0], CHO_N, cho_pos, d0) * lt_fx;\n")
put("			const float ol = rd_frac(dly_buf[0], DLY_N, dly_pos, dly_s);\n			const float orr = rd_frac(dly_buf[1], DLY_N, dly_pos, dly_s);\n",
    "			const float ol = rd_frac(dly_buf[0], DLY_N, dly_pos, dly_s) * lt_fd;\n			const float orr = rd_frac(dly_buf[1], DLY_N, dly_pos, dly_s) * lt_fd;\n")
put("		const float wl = (y[0] - y[2] + y[4] - y[6]) * 0.5f;\n		const float wr = (y[1] - y[3] + y[5] - y[7]) * 0.5f;\n",
    "		const float wl = (y[0] - y[2] + y[4] - y[6]) * 0.5f * lt_fr;\n		const float wr = (y[1] - y[3] + y[5] - y[7]) * 0.5f * lt_fr;\n")
# Lesnoto, by itself: the end of the sample loop, for when the rest is asleep
put("		} else {\n			lg_away++;\n			L[i] = o2[0];\n			R[i] = o2[1];\n		}\n	}\n}", "		} else {\n			lg_away++;\n			L[i] = o2[0];\n			R[i] = o2[1];\n		}\n	}\n	lt_now = lt_base += n;\n}")
put("/* ---- once a millisecond ---- */\nstatic void control(void)\n{\n", "/* ---- once a millisecond ---- */\nstatic void control(void);\n#include \"lt_ms.h\"\nstatic void control(void)\n{\n")
put("	lg_start();                          /* (v19: Lesnoto Brass from its first sample) */\n", "	lg_start();                          /* (v19: Lesnoto Brass from its first sample) */\n	lt_start();\n")
put("	n_shed = !gov_on ? 0 : need > keep ? need : keep;\n", "	n_shed = !gov_on ? 0 : need > keep ? need : keep;\n	n_shed = lt_govern(n_shed, eng->out.harbor, eng->out.tpos);\n")
# asleep (every part let go): what only sets v23's own sounds and effects is not worked out
put("	if (!mmc) {\n	/* drone: tones glide to the chord; the detune sets how many oscillators sound */\n", "	if (!mmc) {\n	if (!lt_zz) {\n	/* drone: tones glide to the chord; the detune sets how many oscillators sound */\n")
put("	sub_g = 0.75f * clampf(snd[S_PAD_SUB], 0.0f, 1.0f);\n	/* the swell:", "	sub_g = 0.75f * clampf(snd[S_PAD_SUB], 0.0f, 1.0f);\n	}\n	/* the swell:")
put("	svf_set(&pad_c, pad_f[0]", "	if (!lt_zz)\n	svf_set(&pad_c, pad_f[0]")
put("	svf_set(&wind_c, fc_base", "	if (!lt_zz)\n	svf_set(&wind_c, fc_base")
put("	if (!mmc)\n		for (int i = 0; i < 8; i++)\n			fdn_g[i]", "	if (!mmc && !lt_zz)\n		for (int i = 0; i < 8; i++)\n			fdn_g[i]")
put("	/* Glag's glue: its gain from the peak, once a millisecond */\n	{", "	/* Glag's glue: its gain from the peak, once a millisecond */\n	if (!lt_zz) {")
put("	for (int k = 0; k < LL_NP; k++)\n		cur[k] += (tgt[k] - cur[k]) * 0.08f;\n", "	if (lt_zz) {                            /* (a quarter of the values each millisecond, four times as far) */\n		static int q;\n		q = (q + 1) & 3;\n		for (int k = q; k < LL_NP; k += 4)\n			cur[k] += (tgt[k] - cur[k]) * 0.2836f;\n		for (int k = q; k < S_N; k += 4)\n			snd[k] += (snd_t[k] - snd[k]) * 0.1147f;\n	} else\n	for (int k = 0; k < LL_NP; k++)\n		cur[k] += (tgt[k] - cur[k]) * 0.08f;\n")
put("#else\n	for (int k = 0; k < S_N; k++)\n		snd[k] += (snd_t[k] - snd[k]) * 0.03f;\n#endif", "#else\n	if (!lt_zz)\n	for (int k = 0; k < S_N; k++)\n		snd[k] += (snd_t[k] - snd[k]) * 0.03f;\n#endif")
put("	gv_vib += 5.1f * GV_DT;\n", "	if (!lt_zz) {\n	gv_vib += 5.1f * GV_DT;\n")
put("	gv_l0 = sinv(gv_les);\n", "	gv_l0 = sinv(gv_les);\n	}\n")
put("		float u = gph - (float)(int)gph;\n		const float c1", "		if (lt_zz && gs < 0.001f && gust_g > 0.999f) {\n			gust_g = 1.0f;\n			goto still;\n		}\n		float u = gph - (float)(int)gph;\n		const float c1")
put("		gust_g = gw > gust_g ? (gw - gust_g > 0.001f ? gust_g + 0.001f : gw) : gw;\n	}\n", "		gust_g = gw > gust_g ? (gw - gust_g > 0.001f ? gust_g + 0.001f : gw) : gw;\n	still:;\n	}\n")
open(sys.argv[2], "w").write(s)
