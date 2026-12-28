/* SPDX-License-Identifier: MIT
 * The Living LFO's rules on their own: what rules_v23.h (rules.py) has of v23, put together by hand. v23 with nobody at the sliders, in one harbor's
 * corner, at the rocker's stop; and none of its sound. What it decides goes to out_(): the notes, hits and chords, as v23 itself plays them
 * (../RULES.md), and moves_() is where its levels and filters stand. */
/*FIELDS
	ll_engine E;
	float ts_was, ts_root;          // the time as it was; its root
	struct { int on, g, wait, at; float midi, vel, len; } nt;      // the last note, until its level is known
	struct { float amp; uint32_t age; } sl[1];
	int now;                        // where in the tick (48 kHz)
	uint8_t two[NK], pad_new;
	int16_t pad_m[PADT];
	uint32_t gov_t;
	float tdx;                      // tide's filter, on its way
*/
/* ---- what v23 does at a harbor's corner: its tick (ll_tick), with nobody's hands on the sliders ---- */
static int govern(void);
static void tick_(ll_engine *e)
{
	const ll_config *c = &e->cfg;
	ll_out *o = &e->out;
	const float dt = 0.01f, ts = (o->harmony == 10 || o->harmony == 5) && o->time_scale < 0.25f ? 0.25f : o->time_scale;
	/* time */
	if (ts != R->ts_was) {
		R->ts_was = ts;
		R->ts_root = fsqrt(ts);
		o->tpos = flog2(clampf(ts, 0.125f, 8.0f));
	}
	{
		const float slow = clampf(-o->tpos * (1.0f / 3.0f), 0.0f, 1.0f), fast = clampf(o->tpos * (1.0f / 3.0f), 0.0f, 1.0f);
		o->every = slow < 0.3f ? 1 : slow < 0.6f ? 2 : slow < 0.9f ? 4 : 8;
		o->mutate = fast > 0.01f ? 1.0f - fast * 0.9f : 1.0f;
		const int fb = o->harmony == 15;
		int w = o->world;
		if (!fb)
			w = 0;
		else if (w != 1 && o->tpos <= -1.5f)
			w = 1;
		else if (w == 1 && o->tpos > -0.5f)
			w = 0;
		else if (w != 2 && o->tpos >= 1.5f)
			w = 2;
		else if (w == 2 && o->tpos < 0.5f)
			w = 0;
		int go = w != o->world && !fb;
		const int gl = o->harmony == 3 || o->harmony == 5 || o->harmony == 9;
		if (!fb && !gl) {
			o->wglue = 0;
			e->ev_held = 0;
		}
		if (gl) {
			const int want = o->every;
			if (e->ev_held == 0 || e->ev_harm != o->harmony) {
				e->ev_held = want;
				e->ev_harm = o->harmony;
				o->wglue = 0;
			}
			if (want == e->ev_held)
				o->wglue = 0;
			else {
				const uint32_t bl = 8u * (uint32_t)(e->ev_held < 2 ? e->ev_held : 2);
				if (e->step_n % bl == 0u && e->step_n != e->glue_seen) {
					e->glue_seen = e->step_n;
					if (o->wglue == 0 || o->wglue_to != 10 + want) {
						o->wglue = 3;
						o->wglue_to = 10 + want;
					} else if (--o->wglue == 0)
						e->ev_held = want;
				}
			}
			o->every = e->ev_held;
		}
		float tft = 1.0f;
		if (fb) {
			const uint32_t bl = (uint32_t)hbar(o, 15);
			const int line = e->step_n % bl == 0u && e->step_n != e->glue_seen;
			const float pace = fexp2(o->tpos * (o->tpos < 0.0f ? 0.12f : 0.08f));
			if (w == o->world || (o->wglue > 0 && w != o->wglue_to))
				o->wglue = 0;
			else if (line) {
				e->glue_seen = e->step_n;
				if (o->wglue == 0) {
					o->wglue = 3;
					o->wglue_to = w;
				} else if (--o->wglue == 0)
					go = 1;
			}
			if (go) {
				o->world = w;
				e->harm_due = 1;
				o->tf = 0.5f * (o->tf + (w == 1 ? 0.70f : pace));
			}
			o->every = 1;
			const float dk = o->world == 0 ? smoothstep((-o->tpos - 0.6f) * (1.0f / 0.9f)) : 0.0f;
			o->dusk += (dk - o->dusk) * dt * 0.5f;
			tft = o->world == 1 ? 0.70f : pace;
			if (o->wglue > 0) {
				const float to = o->wglue_to == 1 ? 0.70f : pace;
				tft += (to - tft) * (float)(4 - o->wglue) * 0.25f;
			}
		} else if (go)
			o->world = w;
		if (o->harmony == 3 && o->tpos > 0.0f) {
			const int t = (int)(2.0f * o->tpos + 0.5f);
			e->g_tier = t > 6 ? 6 : t;
		} else
			e->g_tier = 0;
		o->tier_next = e->g_tier;
		if (o->harmony != 3)
			o->tier = 0;
		o->tf += (tft - o->tf) * dt * (1.0f / 6.0f);
	}
	/* its four LFOs */
	for (int i = 0; i < LL_NV; i++) {
		const float d = clampf(0.5f + 0.5f * o->x[i], 0.0f, 1.0f);
		e->ph[i] += LFO_RATE[i] * (0.5f + o->x[i]) * ts * dt;
		if (e->ph[i] >= 1.0f)
			e->ph[i] -= 1.0f;
		const float sn = ll_sin_turns(e->ph[i]);
		switch (c->shape) {
		case LL_SHAPE_CHEB2:
			o->lfo[i] = d * (2.0f * sn * sn - 1.0f);
			break;
		case LL_SHAPE_CHEB3: {
			const float y = d * sn;
			o->lfo[i] = y * (4.0f * y * y - 3.0f);
			break;
		}
		case LL_SHAPE_FOLD:
			o->lfo[i] = d * ll_sin_turns((1.0f + 4.0f * o->x[i]) * sn * 0.15915494f);
			break;
		default:
			o->lfo[i] = d * sn;
			break;
		}
	}
	/* arriving, and every four minutes: what is dealt; where in the arc */
	if (o->latched < 0)
		latch(e, o->harbor);
	if (o->phrase <= 0.01f)
		e->ph_in = 0;
	if (e->deal_due && !e->harm_due) {
		e->deal_due = 0;
		deal_home(e);
		o->adventure = 0.0f;
	}
	e->m_arc_t += dt * R->ts_root;
	if (e->m_arc_t >= 240.0f) {
		e->m_arc_t -= 240.0f;
		arc_round(e);
	}
	{
		o->arc_pos = e->m_arc_t * (1.0f / 240.0f);
		const float at = e->m_arc_t, *AY = ARC_Y[e->d.arc < 3 ? e->d.arc : 0];
		int ak = 1;
		while (ak < 6 && at > ARC_X[ak])
			ak++;
		const float ax = smoothstep((at - ARC_X[ak - 1]) / (ARC_X[ak] - ARC_X[ak - 1]));
		const float y0 = ak == 1 && e->v_loop > 0 ? 0.45f : AY[ak - 1];
		const float ap = y0 + (AY[ak] - y0) * ax;
		const int mh = mel_harbor(o);
		const float fl = mh >= 0 ? MANNER[mh].floor * 0.01f : 0.2f;
		o->arc = fl + (1.0f - fl) * (0.8f * ap + 0.2f * (0.5f + 0.5f * o->lfo[1]));
		o->arc_p = ap;
	}
	/* what moves of the harbor by itself */
	{
		const float *b = LL_HARBOR[o->harbor];
		o->p[LP_MORPH] = clampf(b[LP_MORPH] + b[LP_SWEEP] * o->lfo[2], P_MIN[LP_MORPH], P_MAX[LP_MORPH]);
		o->p[LP_BODY] = clampf(b[LP_BODY] + 0.15f * b[LP_BODY] * o->lfo[0], P_MIN[LP_BODY], P_MAX[LP_BODY]);
		o->p[LP_ARP_PROB] = clampf(b[LP_ARP_PROB] + 0.1f * b[LP_ARP_PROB] * o->lfo[1], P_MIN[LP_ARP_PROB], P_MAX[LP_ARP_PROB]);
		o->p[LP_REVERB] = clampf(b[LP_REVERB] + 0.05f * o->lfo[3], P_MIN[LP_REVERB], P_MAX[LP_REVERB]);
	}
	e->chord_left -= dt * ts;
	if (e->chord_left <= 0.0f && !e->gact)
		e->chord_due = 1;
	o->chord = e->chord;
	/* the zeta source goes on along its line; how near a zero it is matters only when it plays */
	e->zeta_walk += c->zeta_speed * ts * dt;
	if (e->zeta_walk >= LL_ZETA_TMAX)
		e->zeta_walk -= LL_ZETA_TMAX;
	if (e->src_type == LL_SRC_ZETA) {
		float zt = o->x[1] * (LL_ZETA_TMAX - 10.0f) + e->zeta_walk, re, im;
		if (zt >= LL_ZETA_TMAX)
			zt -= LL_ZETA_TMAX;
		o->zeta_t = zt;
		zeta_at(zt, &re, &im);
		o->zeta_mag = fsqrt(re * re + im * im);
	}
	/* the grid */
	o->up = 0;
	for (int i = 0; i < LL_NV; i++)
		o->up += o->x[i] > c->spread_threshold;
	o->bar_len = o->harmony >= 0 ? hbar(o, o->harmony) : 8;
	o->bar_pos = (float)(e->step_n % (uint32_t)o->bar_len) / (float)o->bar_len;
	grid_arp(e, dt, (o->bar_len == 8 && o->harmony == 15 ? 2.0f : 1.0f) / (o->p[LP_ARP_RATE] * o->rit * o->tf));
	if (runi(&e->rng_crk) < c->crackle_hz * o->p[LP_CRACKLE] * dt * ts) {
		ll_event ev;
		ev_clear(&ev);
		ev.type = LL_EV_CRACKLE;
		ev.voice = 3;
		ev.vel = 0.3f + 0.7f * runi(&e->rng_crk);
		ev.length = 0.002f + 0.02f * runi(&e->rng_crk);
		at_time(e, &ev, runi(&e->rng_crk), 0.0f);
		q_push(e, &ev);
	}
	e->tick++;
}

/* ---- the synth's part: what it is told (ls_control), a note (note_on), a hit, a tick ---- */
static void flush(void)                 /* a note's level is set after note_on() returns: it is handed on when the next thing happens */
{
	if (!R->nt.on)
		return;
	R->nt.on = 0;
	const int now = R->now;
	R->now = R->nt.at;
	out_(LE_ON, R->nt.g, R->nt.midi, R->sl[0].amp, R->nt.len, R->nt.vel, R->sl[0].age, R->nt.wait);
	R->now = now;
}
static int note_on(int kind, float midi, float vel, float length, float pan, int wait, float bright)
{
	static const uint8_t OF[PN] = {LG_LOW, LG_ARP, LG_ARP, LG_ARP, LG_MEL, LG_ANS, LG_BASS, LG_COMP, LG_MORE};
	(void)pan, (void)bright;
	flush();
	const int part = R->part_next >= 0 ? R->part_next : kind == K_BASS ? P_BASS : kind == K_COMP ? P_COMP : kind == K_ARPBASS ? P_V0 : P_OTHER;
	R->part_next = -1;
	R->sl[0].age = R->age++;
	/* (which of two of Glag's voices, and where the vibes' motor stood: nobody hears it here, but the same numbers are drawn) */
	if (R->two[kind] && !(kind == K_LEAD && (R->shed >> LS_LY_LEAD2 & 1)))
		(void)noise();
	R->force_t = -1;
	(void)noise();
	if (kind != K_BASS && !R->pulse_n && R->env_slow <= 0.0f && R->env_fast > 0.0f && !R->r18_mel)
		length *= 1.0f - 0.55f * R->env_fast;
	R->pulse_n = 0;
	R->shp_arr = -1;
	R->shp_phr = 0;
	if (kind == K_LEAD)
		R->orn_next = -1;
	R->sl[0].amp = vel;
	R->nt.on = 1;
	R->nt.g = OF[part];
	R->nt.midi = midi;
	R->nt.vel = vel;
	R->nt.len = length;
	R->nt.wait = wait;
	R->nt.at = R->now;
	return 0;
}
static void damp(int i, uint32_t a)
{
	if (i < 0)
		return;
	flush();
	out_(LE_OFF, 0, 0.0f, 0.0f, 0.0f, 0.0f, a, 0);
}
static void drum_hit(int d, float vel)
{
	const int d0 = d;
	d = rot_lane(d);
	if (d != d0) {
		if (d0 == L_HAT)
			vel *= 0.6f;
		else if (d == L_HAT)
			vel *= 0.5f;
		else if (d0 == L_KICK)
			vel *= d == L_SNARE ? 0.7f : 0.8f;
	}
	if (d == L_RIDE && d0 != L_BRUSH) {
		if (R->E.out.harmony == 8) {
			vel *= 0.3f;
			if (noise() > 0.2f) {
				d = L_BRUSH;
				vel *= 1.6f;
			}
		} else if (R->E.out.harmony == 9 && R->pend_ms[L_RIDE] <= 0 && noise() > 0.6f) {
			R->pend_ms[L_RIDE] = (int)(R->grid * 1000.0f) > 1 ? (int)(R->grid * 1000.0f) : 1;
			R->pend_v[L_RIDE] = 0.7f * vel;
		}
	}
	if (R->rr_on && d < L_COMP)
		vel *= RR_V[R->rr_n[d]++ % 3];
	out_(LE_DRUM, LG_DRUMS, (float)d, vel, 0.0f, 0.0f, 0, 0);
}
static void crk_spawn(int wait, float amp, int hat, int ghost, float dec, float pan)
{
	(void)dec, (void)pan;
	out_(LE_HAT, LG_HATS, hat ? 0.0f : ghost ? 1.0f : 2.0f, amp, 0.0f, 0.0f, 0, wait);
}
static int crk_near(int w, int tol) { (void)w, (void)tol; return 0; }
static void hammer_hit(void)
{
	static const float ACC[3] = {1.0f, 0.62f, 0.75f};
	const float f = 72.0f + 10.0f * h01(R->cur_st, 383u + (uint32_t)R->hm_k);
	const float v = ACC[R->hm_k % 3] * (0.85f + 0.3f * h01(R->cur_st, 384u + (uint32_t)R->hm_k));
	R->hm_k++;
	out_(LE_HAMMER, LG_HAMMER, f, v * R->snd[S_HAMMER] * R->play_s, 0.0f, 0.0f, 0, 0);
}
/* the drone's notes, when they are others */
static void pad_targets(void)
{
	const ll_engine *e = &R->E;
	const int sus = e->out.harmony == 10 ? (int)(h01((uint32_t)(R->pad_cc + 1.0f), 978u) * 2.999f) : 2;
	for (int t = 0; t < PADT; t++) {
		const int m = ll_midi(e, R->pad_chord + (t == 2 ? (sus == 0 ? 3 : sus == 1 ? 1 : 2) : PAD_DEG[t]));
		if (m != R->pad_m[t])
			R->pad_new = 1;
		R->pad_m[t] = (int16_t)m;
	}
}
static void sounds(void)                /* the harbor's settings, and what of them is shed */
{
	const int h = R->E.out.harbor;
	for (int k = 0; k < S_N; k++)
		R->snd_t[k] = h != 15 ? LS_SOUND[h][k] : LS_SOUND[15][k] + R->fb_nw * (FB_NOIR[k] - LS_SOUND[15][k]) + R->fb_bw * (FB_BRIGHT[k] - LS_SOUND[15][k]);
}
static void ls_control(void)
{
	const ll_out *o = &R->E.out;
	R->env_slow_t = clampf(-o->tpos * (1.0f / 3.0f), 0.0f, 1.0f) * (o->harbor == 15 ? 0.35f : 1.0f);
	R->env_fast_t = clampf(o->tpos * (1.0f / 3.0f), 0.0f, 1.0f);
	R->env_slow += (R->env_slow_t - R->env_slow) * (R->first ? 1.0f : 0.01f);
	R->env_fast += (R->env_fast_t - R->env_fast) * (R->first ? 1.0f : 0.01f);
	R->play_t = 1.0f;
	R->fb_nw += ((o->world == 1 ? 1.0f : 0.0f) - R->fb_nw) * (R->first ? 1.0f : 0.005f);
	R->fb_bw += ((o->world == 2 ? 1.0f : 0.0f) - R->fb_bw) * (R->first ? 1.0f : 0.005f);
	sounds();
	if (R->first) {
		for (int k = 0; k < S_N; k++)
			R->snd[k] = R->snd_t[k];
		R->first = 0;
	}
	for (int k = 0; k < LL_NP; k++)
		R->tgt[k] = o->p[k];
	timbres();
	for (int k = 0; k < NK; k++) {
		int t1 = 0, t2 = -1;
		for (int t = 1; t < NT; t++)
			if (R->tw[k][t] > R->tw[k][t1])
				t1 = t;
		for (int t = 0; t < NT; t++)
			if (t != t1 && R->tw[k][t] > 0.0f && (t2 < 0 || R->tw[k][t] > R->tw[k][t2]))
				t2 = t;
		R->two[k] = t2 >= 0 && R->tw[k][t2] >= 0.25f && gv_is(t1, k) && gv_is(t2, k);
	}
	R->n_shed = govern();
	R->shed = 0;
	for (int k = 0; k < R->n_shed; k++)
		R->shed |= 1 << SHED_ORDER[k];
	if (R->shed & (1 << LS_LY_HISS))
		R->tgt[LP_NOISE] = 0.0f;
	if (R->shed & (1 << LS_LY_HATS))
		R->snd_t[S_CRK_VINYL] = 1.0f;
	if (R->shed & (1 << LS_LY_DRONE))
		R->tgt[LP_BODY] = 0.0f;
	if (R->shed & (1 << LS_LY_COMP))
		R->snd_t[S_CP_LVL] = 0.0f;
	song_control(o);
	if (!R->pad_have) {
		R->pad_chord = o->chord;
		R->pad_have = 1;
	}
	pad_targets();
}
/* which of its layers v23's governor kept silent, by the table the tuner has of it */
static int govern(void)
{
	const int h = R->E.out.harbor;
	R->gov_t++;
	const int k = (int)(R->E.out.tpos + 3.5f);
	const uint16_t *r = &LT_SHED[LT_SHED_AT[h & 15][k < 0 ? 0 : k > 6 ? 6 : k]];
	uint32_t at = (R->gov_t + 3400u) % 4000u;
	for (; r[1] && at >= (r[0] & 8191u); r++)
		at -= r[0] & 8191u;
	return r[0] >> 13;
}
/* a millisecond: what falls due in it */
static void ms_(void)
{
	const int hm = R->E.out.harmony;
	if (R->hm_left > 0 && --R->hm_next <= 0) {
		hammer_hit();
		R->hm_left--;
		R->hm_next = R->hm_iv + (R->hm_k % 3 == 2 && h01(R->cur_st, 385u) < 0.3f ? R->hm_iv / 2 : 0);
	}
	if (R->tw_cool > 0 && R->tw_left <= 0)
		R->tw_cool--;
	if (hm == 11 && R->snd[S_TWINKLE] > 0.05f && R->play_s > 0.01f && R->tw_left <= 0 && --R->tw_auto <= 0) {
		R->tw_cool = 0;
		tw_start(0);
		R->tw_auto = 6000 + (int)(8000.0f * (0.5f + 0.5f * noise()));
	}
	if (R->tw_left > 0 && --R->tw_next <= 0) {
		const int m = R->tw_note[R->tw_k & 7], last = R->tw_left == 1;
		R->force_t = T_MBOX;
		note_on(K_LEAD, (float)m, 0.45f, 1.0f, 0.0f, 0, 0.0f);
		R->sl[0].amp = (R->tw_box ? 0.2f : 0.12f * R->env_slow) * R->snd[S_TWINKLE] * (last ? 0.85f : 1.0f);
		R->tw_k++;
		R->tw_left--;
		R->tw_next = R->tw_box ? R->tw_iv + ((R->tw_k & 1) ? 40 : -40) :
			R->tw_iv * ((R->tw_k & 1) ? 1 : 2) / 2 + (int)(h01((uint32_t)R->tw_k, 387u) * (float)R->tw_iv * 0.8f);
	}
	for (int k = 0; k < NYQ; k++)
		if (R->ny_q[k].ms > 0 && --R->ny_q[k].ms == 0)
			bs_pluck(R->ny_q[k].kind, R->ny_q[k].m, R->ny_q[k].vel, R->ny_q[k].len, R->ny_q[k].pan, R->ny_q[k].br);
	if (R->fe_cool > 0)
		R->fe_cool--;
	if (R->rb_cool > 0)
		R->rb_cool--;
	if (R->gr_cool > 0)
		R->gr_cool--;
	for (int i = 0; i < EQN; i++)
		if (R->eq[i].ms > 0 && --R->eq[i].ms == 0 && R->play_s > 0.01f) {
			R->force_t = R->eq[i].t;
			const int kk = hm == 6 && R->eq[i].t == T_RIBBON ? K_COMP : K_LEAD;
			const float em = hm == 12 ? (float)ll_r7_fix(&R->E, (int)R->eq[i].m) : R->eq[i].m;
			note_on(kk, em, 0.55f, R->eq[i].len, R->eq[i].pan, 0, 1.0f);
			R->sl[0].amp = R->eq[i].vel;
		}
	for (int i = 0; i < FQN; i++)
		if (R->fq[i].ms > 0 && --R->fq[i].ms == 0)
			fq_fire(i);
	for (int d = 0; d < NDRUM; d++)
		if (R->pend_ms[d] > 0 && --R->pend_ms[d] == 0)
			drum_hit(d, R->pend_v[d]);
	if ((R->rn_hold -= 48) <= 0) {
		const float a = 0.5f + 0.5f * noise(), b = 0.5f + 0.5f * noise();
		R->rn_hold = (int)(48000.0f * (0.02f + 0.07f * b));
		R->rn_t = a < 0.3f ? 0.3f : a < 0.5f ? 0.6f : 0.85f + 0.15f * b;
	}
	R->since_step += 48;
	R->crk_fph += 1.0f / (26.0f * 1000.0f);        /* (room tone's room, that comes and goes) */
	if (R->crk_fph >= 1.0f)
		R->crk_fph -= 1.0f;
	if (R->swell_dn > 0) {                  /* the pad's swell, back in after each chord */
		R->swell_dn--;
		const int m8 = hm == 8 && R->env_slow > 0.05f;
		R->swell += ((m8 ? 0.6f : 0.12f) - R->swell) * (m8 ? 0.02f : 0.2f);
	} else {
		const float s = R->snd[S_PAD_SWELL] * (1.0f + 2.0f * R->env_slow) + 2.5f * R->env_slow;
		R->swell = s > 0.01f ? R->swell + (1.0f - R->swell) * (0.003f / s) : 1.0f;
	}
	R->rn_g += (R->rn_t - R->rn_g) * 0.21f;
	flush();
	if (R->pad_new && R->pad_have) {
		R->pad_new = 0;
		out_(LE_CHORD, LG_PAD, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0);
	}
}
static void glide(void);
/* one tick: 10 ms */
static void rules_tick(void)
{
	ll_engine *e = &R->E;
	R->now = 0;
	R->nt.at = 0;
	flush();
	tick_(e);
	ls_control();
	glide();
	int ms = 0, pos = 0;
	while (e->nq > 0 && e->q[0].tick < e->tick) {
		const ll_event ev = e->q[0];
		int at = (int)(ev.frac * 480.0f);
		at = at < pos ? pos : at > 479 ? 479 : at;
		for (; ms * 48 < at; ms++) {
			R->now = ms * 48;
			ms_();
		}
		R->now = pos = at;
		R->smp_clk = 480u * (e->tick - 1u) + (uint32_t)at;
		for (int i = 1; i < e->nq; i++)
			e->q[i - 1] = e->q[i];
		e->nq--;
		if (ev.type == LL_EV_CRACKLE)
			R->crk_fu = clampf(1.7f * (0.5f - 0.5f * sinv(R->crk_fph + 0.25f)) - 0.45f, 0.0f, 1.0f);
		if (ev.type == LL_EV_STEP)
			out_(LE_STEP, 0, 0.0f, 0.0f, 0.0f, 0.0f, e->step_n - 1u, 0);
		ls_event(&ev);
	}
	for (; ms < 10; ms++) {
		R->now = ms * 48;
		ms_();
	}
}
/* what glides, a tick on (v23 does it each ms) */
static void glide(void)
{
	const ll_out *o = &R->E.out;
	R->play_s += (R->play_t - R->play_s) * 0.03929f;
	for (int k = 0; k < S_N; k++)
		R->snd[k] += (R->snd_t[k] - R->snd[k]) * 0.2626f;
	for (int k = 0; k < LL_NP; k++)
		R->cur[k] += (R->tgt[k] - R->cur[k]) * 0.5656f;
	for (int k = 0; k < 5; k++)
		R->arr_g[k] += (R->arr_t[k] - R->arr_g[k]) * 0.1403f;
	R->arr_dly += (R->arr_dly_t - R->arr_dly) * 0.0393f;
	R->arr_wet += (R->arr_wet_t - R->arr_wet) * 0.0296f;
	R->arr_cut += (R->arr_cut_t - R->arr_cut) * 0.0956f;
	R->arr_fb += (R->arr_fb_t - R->arr_fb) * 0.0393f;
	R->dub_fb += (R->dub_fb_t - R->dub_fb) * 0.0198f;
	R->wind_m += (R->env_slow_t - R->wind_m) * 0.00996f;
	if (R->dub_spin_left > 0 && (R->dub_spin_left -= 10) <= 0) {
		R->dub_spin_left = 0;
		R->dub_spin = 1.0f;
	}
	if (R->snd[S_GUST] > 0.001f) {          /* wind's gust, once for every two chords */
		const float T = clampf(o->p[LP_CHORD], 1.0f, 120.0f) / p2(o->tpos);
		R->gust_t += 0.01f;
		if (R->gust_t > 7919.0f)
			R->gust_t -= 7919.0f;
		if (o->chord_count != R->gc_last) {
			if (R->gc_t > 0.5f && R->gc_last != 0xFFFFFFFFu)
				R->gc_per = R->gc_t;
			R->gc_last = o->chord_count;
			R->gc_t = 0.0f;
		}
		R->gc_t += 0.01f;
		const float tg = 0.5f * (float)(R->gc_last & 1023u) + 0.5f * clampf(R->gc_t / (R->gc_per > 0.5f ? R->gc_per : T), 0.0f, 1.0f), d = tg - R->gph;
		R->gph = d > 256.0f || d < -256.0f ? tg : R->gph + 0.0198f * d;
		const float u = R->gph - (float)(int)R->gph, c1 = sinv(u + 0.25f), c2 = sinv(2.0f * u + 0.3f * sinv(R->gust_t * (1.0f / 37.0f)));
		const float c3 = sinv(3.0f * u + 0.2f * sinv(R->gust_t * (1.0f / 23.0f)) + 0.25f), v3 = 3.0f * u - (float)(int)(3.0f * u), pa = 8.0f * v3 * (1.0f - v3) - 1.0f;
		const float g = clampf(0.5f - 0.5f * (0.6f * c1 + 0.2f * c1 * c2 + 0.12f * c3 + 0.12f * pa), 0.0f, 1.0f);
		const float gs = R->snd[S_GUST], gt = 1.0f + (0.35f + 1.1f * g * fsqrt(g) - 1.0f) * (1.0f - 0.6f * R->env_fast), gw = 1.0f - gs + gs * gt;
		R->gust_g = gw > R->gust_g + 0.01f ? R->gust_g + 0.01f : gw;
	}
	if (R->snd[S_SWEEP_X] > 0.01f) {        /* tide's filter, on tangled waves */
		R->tdx_t += 0.01f * clampf(p2(o->tpos), 0.25f, 4.0f);
		if (R->tdx_t > 7919.0f)
			R->tdx_t -= 7919.0f;
		float u = R->tdx_t * (1.0f / 11.3f);
		u -= (float)(int)u;
		const int set = (int)(R->tdx_t * (1.0f / 31.0f));
		if (set != R->tdx_set) {
			R->tdx_set = set;
			R->tdx_hold = h01((uint32_t)set, 977u) * 2.0f - 1.0f;
		}
		R->tdx_sh += (R->tdx_hold - R->tdx_sh) * 0.004f;
		R->tdx = 1.8f * R->snd[S_SWEEP_X] * (0.4f * sinv(R->tdx_t * (1.0f / 19.0f)) + 0.25f * sinv(R->tdx_t * (1.0f / 7.3f) + 0.35f * sinv(R->tdx_t * (1.0f / 41.0f))) +
			0.15f * (8.0f * u * (1.0f - u) - 1.0f) + 0.3f * R->tdx_sh);
	}
	R->um_ph += 1.0f / 1900.0f;
	R->um_ph -= (float)(int)R->um_ph;
}
/* where they stand: v23's own numbers for them (lt.h), and from 16 its echo's level and feedback, its length in steps, the room's level */
static float moves_(int s)
{
	const float morph = clampf(R->cur[LP_MORPH], 0.0f, 1.0f), cut = clampf(R->snd[S_CUT] + R->arr_cut, -4.0f, 3.0f), th = R->snd[S_THICK];
	const float rn = clampf(R->snd[S_RAIN], 0.0f, 1.0f) * clampf((R->env_fast - 0.55f) * 3.0f, 0.0f, 1.0f) * R->play_s, fl = 1.0f - rn * (1.0f - R->rn_g);
	const float wlp = clampf(R->snd[S_WIND_LP], 0.0f, 1.0f), m = R->wind_m;
	switch (s) {
	case 0:
		return clampf(R->cur[LP_BODY], 0.0f, 1.0f) * R->play_s * R->swell * R->arr_g[0] * (1.0f + 0.8f * th * R->env_slow) * fl;
	case 1:
		return 1.0f + 5.0f * morph + 1.5f * th * R->env_slow + R->tdx + cut + flog2(0.35f + 0.65f * R->swell);
	case 3:
		return clampf(R->cur[LP_NOISE], 0.0f, 1.0f) * R->play_s * 0.3f * R->gust_g * (1.0f - 0.25f * m) * (1.0f - 0.55f * th * m) * (1.0f - 0.6f * wlp) * fl;
	case 4: {
		const float tri = R->um_ph < 0.5f ? 2.0f * R->um_ph : 2.0f - 2.0f * R->um_ph;
		return 240.0f * p2(5.0f * morph + cut - 2.5f * m - 1.5f * th * m - 2.0f * wlp + (R->E.out.harbor == 4 ? 0.3f - 2.0f * tri * tri : 0.0f));
	}
	case 5:
		return 0.4f + 0.45f * m + 0.4f * wlp;
	case 6:
		return (0.75f - 0.35f * m) * (1.0f - 0.7f * wlp);
	case 9:
		return R->arr_g[1];
	case 10:
		return R->arr_g[2];
	case 11:
		return R->arr_g[4];
	case 12:
	case 13:
		return R->arr_g[3];
	case 14:
		return cut + 2.5f * (morph - 0.5f);
	case 16:
		return clampf(R->snd[S_DLY_MIX] + R->arr_dly, 0.0f, 1.0f);
	case 17:
		return clampf(R->snd[S_DLY_FB] + 0.15f * R->env_slow + R->arr_fb + R->dub_fb, 0.0f, 0.85f);
	case 18: {
		const int hm = R->E.out.harmony;
		float dt = (hm == 5 || hm == 13) && R->dub_mode >= 0 ? DUB_STEPS[R->dub_mode] * R->grid : clampf((float)roundi(R->snd[S_DLY_STEPS]), 1.0f, 8.0f) * R->grid;
		while (dt > 1.3f)
			dt *= 0.5f;
		dt *= R->E.out.harbor == 5 ? R->dub_spin : 1.0f;
		while (dt > 1.3f)
			dt *= 0.5f;
		return dt / (R->grid > 0.01f ? R->grid : 0.25f);
	}
	case 19:
		return 0.9f * clampf(R->cur[LP_REVERB] + R->arr_wet + 0.35f * R->snd[S_CRK_FORM] * clampf(1.7f * (0.5f - 0.5f * sinv(R->crk_fph + 0.25f)) - 0.45f, 0.0f, 1.0f), 0.0f, 1.0f);
	default:
		return 0.0f;
	}
}
static void ls_first(void)
{
	R->drop_bar = R->hush_bar = R->dub_mode = R->dub_ride = R->turn_now = R->bass_slot = R->ph_cc = -1;
	for (int i = 0; i < 4; i++)
		R->comp_slot[i] = -1;
	R->tw_auto = 3000;
	R->lc_cc = R->nb_seen = R->nc_seen = R->r18_cc = R->bs_seen = 0xFFFFFFFFu;
	R->r18_dlast = R->r18_doff = 99;
	R->rn_g = R->rn_t = R->swell = R->gust_g = 1.0f;
	R->gc_last = 0xFFFFFFFFu;
	R->tdx_set = -1;
	R->pad_cc = -1.0f;
	R->grid = R->fill_step = 0.25f;
	R->first = 1;
	R->tgt[LP_DETUNE] = R->cur[LP_DETUNE] = 1.0f;
	song_reset();
}
static void rules_begin(int h, uint32_t seed, float ts)
{
	uint8_t *p = (uint8_t *)R;
	for (unsigned i = 0; i < sizeof *R; i++)
		p[i] = 0;
	ll_config c;
	ll_config_default(&c);
	c.harbor_modes = 2;
	c.latch_s = 16.0f;
	c.roll = c.time_shapes = c.grid_lock = c.phrasing = c.gchords = c.melody = c.dyads = 1;
	c.shape = c.gapgen = c.lambda_mode = c.family = c.source_shared = 0;
	c.scale = 1;
	c.key = 50;
	c.spread_threshold = 0.85f;
	for (int i = 0; i <= LL_NV; i++)
		c.spread_rule[i] = LL_SPREAD_PRESET[0][i];
	ll_engine *e = &R->E;
	ll_init(e, &c, seed);
	e->src_type = 0;
	e->out.time_scale = ts;
	e->out.harbor = h;
	e->out.wt[h] = 1.0f;
	for (int i = 0; i < LL_NV; i++)
		e->out.x[i] = (float)(h >> (3 - i) & 1);
	e->out.lambda = LL_LAMBDA_LO;
	e->out.phrase = LL_HARBOR_PHRASE[h];
	e->out.melody = LL_HARBOR_MELODY[h];
	for (int k = 0; k < LL_NP; k++)
		e->out.p[k] = clampf(LL_HARBOR[h][k], P_MIN[k], P_MAX[k]);
	R->ts_was = -1.0f;
	/* as ls_init() */
	seed ^= 0xA5A5A5A5u;
	rules_first();
	ls_first();
	R->rng = seed ? seed : 0x1234567u;
	R->hseed = R->hseed0 = seed * 0x2545F491u + 0x9E3779B9u;
	for (int k = 0; k < PADT * PADV + 6 + 6; k++)
		(void)noise();
}
