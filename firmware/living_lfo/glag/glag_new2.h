/* SPDX-License-Identifier: MIT
 * Glag: more audition voices (after the nine of glag_new.h; appended to the enum, so no piece
 * changes). Included into glag_engine.c after glag_new.h; uses its helpers (nb_saw, nb_noise,
 * res_set, band_set). Costs are estimates, not measured.
 *
 * After AMB-1: the melodic ones don't solo. Each channel keeps a phrase on a loop of its own
 * length (19, 23, 29 or 31 beats, by channel), one to three long notes from the scale; the loops
 * drift against each other as Music for Airports' tapes do, and now and then a note moves a step.
 *
 *   Muted Trumpet  a saw, a slow swell, well low-passed, a Harmon mute's nasal band (CHARACTER: cup
 *                  .. harmon), its own late vibrato (est. 1)
 *   Timpani        two struck membrane modes from a mallet's pulse (CHARACTER: felt .. wood) (est. 1)
 *   Sax            a saw through a low-pass that opens slowly with the breath, breath noise riding
 *                  the reed (CHARACTER: how breathy), a late vibrato (est. 1)
 *   Cello          one bowed saw: a slow bow that swells and fades within a bow's length, a body,
 *                  darker as it climbs (CHARACTER: sul tasto .. ponticello) (est. 1.5)
 *   Upright        as AMB-1's bass: a sine and its octave (which carries on small speakers) and a
 *                  little twelfth, plucked: a finger's thump, the brightness falling away, a long
 *                  decay; the chord's root, slowly (CHARACTER: roots .. fifths .. passing notes) (est. 0.5)
 *   Haze           grains of the reverb's tail (audition builds only) (est. 1)
 *   Vibes          a vibraphone: a sine and its fourth harmonic (the bar's second mode) dying first,
 *                  a motor's tremolo (CHARACTER: off .. slow .. fast and deep), the pedal (LENGTH);
 *                  played on the bells' four loops of 13, 17, 23 and 29 beats (est. 1)
 *   Brushes        soft brushwork: circular sweeps, taps on two and four, a quiet ride, a felt
 *                  kick (ACTIVITY adds them in that order; CHARACTER the ride) (est. 0.5)
 */

/* (the noir side's phrasing and its arc, defined below; the brushes follow it) */
static uint8_t ph_style, ph_piece;
/* city pop's D take (gl_citypop_style 3): its phrases in sixteenths (dotted values, runs and turns,
 * pickups into the bar, starts on the e and the a), each player a steady touch behind the beat (its
 * runs nearer it), a phrase's notes slurred (one breath, the pitch gliding to the next), the horns'
 * and the cello's attack quick for a short note. ph_slur_now: the note being fired is slurred
 * (both declared in glag_engine.c, with the clock's side of it: the Ribbon is before this file) */
/* shaped, a lead cut off by its next note lets go over 0.6 s, not in a snap */
#define ESH_LETGO(t) (ESH_LIVE ? 0.6f : (t))
static float c_int(void);

/* ---- the phrase loops (horns, cello). A channel's loop is in its bells' memory (a voice that is
 * not the Bells): the degree at each beat in loop[0..1] (-1: none), its length in beats in
 * loop[2..3]; lpos[0] the beat ---- */
static const uint8_t LINE_LEN[GL_NCH] = {19, 23, 29, 31};
static int8_t *line_deg(chan *c) { return &c->loop[0][0]; }
static int8_t *line_dur(chan *c) { return &c->loop[2][0]; }
static void line_fill(chan *c, int ch)
{
	const int len = LINE_LEN[ch];
	int8_t *dg = line_deg(c), *du = line_dur(c);
	const int cello = c->voice == GV_CELLO;
	int have = 0;
	for (int s = 0; s < len; s++)
		have += dg[s] >= 0;
	const int want = (int)clampf(1.0f + P.ch[ch][CP_ACTIVITY] * 2.4f * (1.0f + 0.5f * arc) + 0.3f * rnd(), 1.0f, 3.0f);
	for (int tries = 0; have < want && tries < 16; tries++) {
		const int s = rndi(len);
		const int d = cello ? 4 + 2 * rndi(3) : 2 + rndi(4);        /* beats: cello 4, 6, 8; horns 2 to 5 */
		int clear = 1;                                 /* room: no other note within it, either way */
		for (int k = -6; k <= d + 1 && clear; k++)
			clear = dg[(s + k + len) % len] < 0;
		if (!clear)
			continue;
		/* near the last one placed: a step or two away in the scale */
		int prev = -100;
		for (int k = 1; k < len && prev == -100; k++)
			if (dg[(s - k + len) % len] >= 0)
				prev = dg[(s - k + len) % len];
		int deg = prev == -100 ? 2 + rndi(scale_n) : prev + (rnd() < 0.5f ? -1 : 1) * (1 + rndi(2));
		deg = deg < 0 ? 1 : deg > scale_n + 4 ? scale_n + 2 : deg;
		dg[s] = (int8_t)deg;
		du[s] = (int8_t)d;
		have++;
	}
	while (have > want) {
		const int s = rndi(len);
		if (dg[s] >= 0) {
			dg[s] = -1;
			have--;
		}
	}
}
static int line_note(int base, int deg)
{
	const int oct = deg / scale_n, k = deg % scale_n;
	int note = base + 12 * oct + ((scale_pc[k] - root_pc + 12) % 12) + root_pc % 12;
	while (note < base)
		note += 12;
	return note;
}
static void line_fire(chan *c, int ch, int note, float vel, float hold, float emph);
static void ph_range(int voice, int base, int *lo, int *hi);
static void line_step(chan *c, int ch, uint32_t step, int base)
{
	if (step & 3u)
		return;                                   /* on the beat */
	const int len = LINE_LEN[ch];
	int8_t *dg = line_deg(c), *du = line_dur(c);
	if (c->lpos[0] >= len)
		c->lpos[0] = 0;
	if (c->lpos[0] == 0)
		line_fill(c, ch);
	const int s = c->lpos[0];
	if (dg[s] >= 0 && rnd() < 0.7f + 0.3f * eff_activity(ch)) {
		const float beat = 60.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
		float hold = (float)du[s] * beat * (0.55f + 0.5f * P.ch[ch][CP_LENGTH]);
		if (c->voice == GV_CELLO && hold > 6.0f)
			hold = 6.0f;                          /* a bow is only so long */
		int note = line_note(base, dg[s]), lo, hi;
		ph_range(c->voice, base, &lo, &hi);               /* the instrument's middle only: nothing shrill */
		while (note > hi)
			note -= 12;
		while (note < lo)
			note += 12;
		line_fire(c, ch, note, 0.5f + 0.25f * rnd(), hold, hold >= 3.0f ? 1.0f : 0.0f);
	}
	if (++c->lpos[0] >= len) {
		c->lpos[0] = 0;
		/* now and then a note moves a step (MOTION) */
		if (rnd() < 0.12f + 0.5f * P.g[GP_MOTION]) {
			const int k = rndi(len);
			if (dg[k] >= 0)
				dg[k] = (int8_t)clampf((float)(dg[k] + (rnd() < 0.5f ? -1 : 1)), 0.0f, (float)(scale_n + 4));
		}
	}
}
/* a line's note: one voice at a time. The same note again carries on in the same voice (a bow
 * change, no second saw beating against the first); another lets the last one go quickly */
static void esh_note(int c, int note, float vel, float hold);
static void line_fire(chan *c, int ch, int note, float vel, float hold, float emph)
{
	esh_note(ch, note, vel, hold);                  /* (the shaped envelopes, if on: its contour) */
	if (ph_slur_now) {
		/* D: slurred from the note sounding, one breath: its pitch glides on to this one */
		nvoice *w = 0;
		for (int i = 0; i < 3; i++) {
			nvoice *u = &c->v[i];
			if (sounding(u) && !u->mnote && (u->stage == ST_ATT || u->stage == ST_DEC) && (!w || u->t < w->t))
				w = u;
		}
		if (w && (int)(w->note + 0.5f) == note)
			w = 0;                                      /* (the same note again: tongued, not tied) */
		if (w) {
#ifdef GL_NOTE_TRACE
			note_trace(ch, (float)note, vel, 1);
#endif
#ifdef GL_HOST_CROSS
			if (xc_on && gl_cross_hook)
				gl_cross_hook(ch, (float)note, vel);
#endif
			const float d = w->note + w->gli - (float)note, lim = cp2_c ? 2.0f : c->voice == GV_CELLO ? 7.0f : 4.0f;   /* (C: a glide only across a step) */
			w->gli = d <= lim && d >= -lim ? d : 0.0f;      /* (a wide one changes clean: no smear across it) */
			w->note = (float)note;
			w->hold = hold;
			w->vel = vel;
			w->ratio = emph;
			w->t = w->t < 0.25f ? w->t : 0.25f;      /* (its scoop long gone; the vibrato and the lean anew) */
			c->glow = vel;
			return;
		}
	}
	nvoice *same = 0;
	for (int i = 0; i < 3; i++) {
		nvoice *v = &c->v[i];
		if (!sounding(v))
			continue;
		if ((int)(v->note + 0.5f) == note && !v->mnote)
			same = v;
		else if (!v->mnote) {
			if (ESH_LIVE) {                       /* (shaped: a legato crossfade, the last note held a */
				if (v->stage != ST_REL && v->hold > 0.25f)   /* moment as the next swells in, then let go as written) */
					v->hold = 0.25f;
				continue;
			}
			v->hold = -1.0f;                      /* (a quick release: the bow leaves it) */
			if (v->stage != ST_IDLE)
				v->stage = ST_REL;
		}
	}
	nvoice *v = same;
	if (!v) {
		v = alloc(c, 3);
		if (!sounding(v))
			make_room(v);
		nv_trigger(v, (float)note, vel, emph, 0);   /* (ratio: its emphasis) */
		v->gli = 0.0f;
	} else {
		v->stage = ST_ATT;
		v->t = 0.0f;
		v->vel = vel;
		v->ratio = emph;
	}
	v->hold = hold;
	c->glow = vel;
}

/* a voice's own vibrato, as players use it: for emphasis. Only a note given it (ratio, its
 * emphasis: the long tones a phrase leans into; a key held), and only late in it: from half way
 * through the note (no sooner than 0.9 s; a held key after 1.2 s), growing over a second and a half
 * from nothing, its rate easing up from 4.2 to 5.3 Hz as it grows. Short notes are straight */
static float own_vib(nvoice *v, int i, float sdt, float depth)
{
	float on;
	if (v->mnote)
		on = 1.2f;
	else {
		const float whole = v->t + (v->hold > 0.0f ? v->hold : 0.0f);
		on = whole * 0.5f > 0.9f ? whole * 0.5f : 0.9f;
	}
	const float g = v->ratio * clampf((v->t - on) * 0.65f, 0.0f, 1.0f);
	if (g <= 0.0f)
		return 1.0f;
	v->pm2 += (uint32_t)(sdt * (4.2f + 1.1f * g + 0.12f * (float)i) * 4294967296.0f);
	return 1.0f + depth * g * sin_u(v->pm2);
}
/* the long tone leaned into: a gentle swell up and back over the note (emphasis), held keys flat */
static inline float lean(const nvoice *v)
{
	if (v->mnote || v->ratio <= 0.0f || v->hold <= 0.0f)
		return 0.0f;
	const float x = v->t / (v->t + v->hold);
	return v->ratio * sin_u((uint32_t)(x * 2147483648.0f));
}
/* key tracking for the low-passes: 1 at C3, falling an octave's worth for every two octaves up */
static inline float kt_dark(float note) { return clampf(fexp2(-(note - 48.0f) * (1.0f / 24.0f)), 0.35f, 1.3f); }

/* a phrase's note waiting its moment (a little behind the beat): echo_at the seconds left,
 * echo_note, echo_vel, hq_dt its hold, hq_vel its emphasis */
static void ph_pending(chan *c, int ch, float sdt);

/* D: a short note's attack: quick enough that a sixteenth speaks (as a player tongues it), a long
 * tone's still the slow swell */
static inline float d_att(float att, const nvoice *v)
{
	const float a = 0.03f + 0.3f * (v->t + (v->hold > 0.0f ? v->hold : 0.0f));
	return a < att ? a : att;
}
/* ---- the horns (Trumpet, Sax): f1 f2 a low-pass's states, fk its coefficient; the trumpet's
 * mute: idx2 menv2 a band's states, fq fb its a and b, idx its gain; hold: seconds left before
 * the breath stops (-1: let go quickly); t: seconds since the note began; ratio its emphasis.
 * The trumpet's CHARACTER: open and dark (Chet Baker's) to a gentle Harmon (Miles's) ---- */
static void horn_control(chan *c, int ch, float dt)
{
	const int tpt = c->voice == GV_TRUMPET;
	const float chr = P.ch[ch][CP_CHAR], tone = eff_tone(ch), len = P.ch[ch][CP_LENGTH];
	const float sdt = dt * speed;
	ph_pending(c, ch, sdt);
	/* a slow swell in: a quarter to two thirds of a second (TONE quicker) */
	const float att = (tpt ? 0.22f : 0.28f) + 0.4f * (1.0f - tone), rel = (0.45f + 1.0f * len) * (ESH_LIVE ? 2.0f : 1.0f);   /* (shaped: the end of a phrase let go as gently as written: the level is the breath squared) */
	for (int i = 0; i < 3; i++) {
		nvoice *v = &c->v[i];
		if (v->stage == ST_IDLE && v->amp <= 0.0f) {
			v->ainc = 0.0f;
			continue;
		}
		v->t += sdt;
		if (v->stage == ST_ATT) {
			v->env += sdt / (ph_d ? d_att(att, v) : att);
			if (v->env >= 1.0f) {
				v->env = 1.0f;
				v->stage = ST_DEC;
			}
		} else if (v->stage == ST_DEC) {
			v->env += (0.8f + 0.15f * lean(v) - v->env) * (1.0f - dcoef(0.5f, sdt));
			v->hold -= sdt;
			if (v->hold <= 0.0f && !v->mnote)
				v->stage = ST_REL;
		} else if (v->stage == ST_REL) {
			v->env *= dcoef(v->hold < -0.5f ? ESH_LETGO(0.15f) : rel, sdt);
			if (v->env < 0.0005f) {
				v->env = 0.0f;
				v->stage = ST_IDLE;
			}
		}
		const float e2 = v->env * v->env;           /* (the swell eased in: no edge on the start) */
		/* a breath of a scoop into the note; the vibrato only on a note leaned into, late */
		const float scoop = (cp2_c ? (tpt ? -0.05f : -0.1f) : tpt ? -0.12f : -0.3f) * fexp2(-v->t * 9.0f);   /* (C: a lighter scoop, in tune at once) */
		if (v->gli != 0.0f)                           /* (D: a slur, the pitch gliding on: a sax's quick, a trumpet's quicker) */
			v->gli = v->gli < 0.003f && v->gli > -0.003f ? 0.0f : v->gli * dcoef(cp2_c ? 0.025f : tpt ? 0.035f : 0.05f, sdt);
		const float hz = mtof(v->note + scoop + v->gli) * speed * pbend * own_vib(v, i, sdt, tpt ? 0.0016f : 0.0028f);
		v->ic = hz_inc(hz);
		/* the low-pass opens with the breath and never far: one to three harmonics in (TONE),
		 * fewer as it climbs, and under 0.95 to 2 kHz whatever the note: nothing shrill */
		const float bright = e2 * (0.6f + 0.4f * v->vel) * (1.0f + 0.15f * lean(v));
		float fc = hz * (1.05f + (0.8f + 2.2f * tone) * bright) * kt_dark(v->note);
		const float cap = (tpt ? 950.0f : 900.0f) + (tpt ? 1100.0f : 1200.0f) * tone;
		fc = clampf(fc < cap ? fc : cap, 60.0f, 3000.0f);
		v->fk = 1.0f - fexp2(-1.4427f * 6.2832f * fc / VSR);
		if (tpt) {
			/* toward the Harmon: a soft nasal hump at 0.9 to 1.3 kHz, wide, never a whistle */
			const float fm = 900.0f + 400.0f * chr;
			float g;
			band_set(fm, fm * 0.9f, &v->fq, &v->fb, &g);
			v->idx = g * 0.9f * chr * (0.4f + 0.6f * bright);
			v->bend = 1.0f - 0.35f * chr;          /* (the open horn's share) */
		} else
			v->idx = chr;                         /* the sax: how breathy */
		const float a = e2 * v->vel * (tpt ? 1.6f : 1.9f);
		v->ainc = (a - v->amp) * ctl_inv;
		if (a <= 0.0f && v->amp < 0.0002f)
			v->amp = v->ainc = 0.0f;
	}
}
static int horn_render(chan *c, float *A)
{
	int any = 0;
	const int tpt = c->voice == GV_TRUMPET;
	for (int i = 0; i < 3; i++) {
		nvoice *v = &c->v[i];
		if (v->amp <= 0.0f && v->ainc <= 0.0f)
			continue;
		any = 1;
		uint32_t pc = v->pc;
		const uint32_t ic = v->ic;
		float amp = v->amp, y1 = v->f1, y2 = v->f2;
		const float k = v->fk, ai = v->ainc;
		if (tpt) {
			float z1 = v->idx2, z2 = v->menv2;
			const float ba = v->fq, bb = v->fb, bg = v->idx, op = v->bend;
			GL_UNROLL_X
			for (uint32_t j = 0; j < VSUB; j++) {
				const float s = nb_saw(pc, ic);
				y1 += k * (s - y1);
				y2 += k * (y1 - y2);
				const float z = ba * z1 - bb * z2 + bg * y2;
				z2 = z1; z1 = z;
				A[j] += (op * y2 + z) * amp;
				pc += ic;
				amp += ai;
			}
			v->idx2 = z1; v->menv2 = z2;
		} else {
			/* the breath: less of it, and what comes out past the reed itself low-passed (~1.6 kHz,
			 * idx2 its state): straight out it was white noise, a hiss over the tone */
			const float br = v->idx * 0.36f;
			float nl = v->idx2;
			for (uint32_t j = 0; j < VSUB; j++) {
				const float s = nb_saw(pc, ic);
				const float n = nb_noise(&v->pm) * br * (0.6f + 0.4f * s);   /* breath riding the reed */
				nl += 0.35f * (n - nl);
				y1 += k * (s + n - y1);
				y2 += k * (y1 - y2);
				A[j] += (y2 + 0.2f * nl * k) * amp;
				pc += ic;
				amp += ai;
			}
			v->idx2 = nl;
		}
		v->pc = pc; v->amp = amp; v->f1 = y1; v->f2 = y2;
	}
	return any;
}

/* ---- Timpani: per voice, two modes: f1 f2 the first's states, fk fq its a b, ratio its gain;
 * idx2 menv2 the second's, hold fb its a b, bend its gain; menv the mallet's pulse, iinc its decay
 * a sample, idx the hard mallet's noise. A roll waits in hq_n (strikes left), hq_t, hq_dt, hq_vel ---- */
static void timp_strike(chan *c, int ch, int note, float vel)
{
	nvoice *v = &c->v[c->vnext++ % 3u];
	const float keep_f1 = v->f1, keep_f2 = v->f2, keep_z1 = v->idx2, keep_z2 = v->menv2;
	const int same = v->stage != ST_IDLE && (int)v->note == note;
	nv_trigger(v, (float)note, vel, 1.0f, 0);
	if (same) {                                   /* struck again while it rings: it adds */
		v->f1 = keep_f1; v->f2 = keep_f2; v->idx2 = keep_z1; v->menv2 = keep_z2;
	} else
		v->f1 = v->f2 = v->idx2 = v->menv2 = 0.0f;
	(void)ch;
	c->glow = vel;
}
static void timp_control(chan *c, int ch, float dt)
{
	const float chr = P.ch[ch][CP_CHAR], len = P.ch[ch][CP_LENGTH];
	const float sdt = dt * speed;
	if (c->hq_n) {                                /* a roll: strikes every ~45 ms, growing */
		c->hq_t -= sdt;
		if (c->hq_t <= 0.0f) {
			timp_strike(c, ch, c->last_note, c->hq_vel);
			c->hq_vel = clampf(c->hq_vel * 1.07f, 0.0f, 0.9f);
			c->hq_t += c->hq_dt * (0.85f + 0.3f * rnd());
			c->hq_n--;
		}
	}
	const float t60 = 1.2f + 3.5f * len;
	for (int i = 0; i < 3; i++) {
		nvoice *v = &c->v[i];
		if (v->stage == ST_IDLE && v->amp <= 0.0f)
			continue;
		if (v->stage == ST_ATT) {
			v->stage = ST_DEC;
			v->t = 0.0f;
			v->menv = 0.4f + 0.6f * v->vel;
		}
		v->t += sdt;
		/* a hard hit starts a little sharp and settles */
		const float hz = mtof(v->note + 0.25f * v->vel * chr * fexp2(-v->t * 12.0f)) * speed * pbend;
		float g1, g2;
		res_set(hz, t60, &v->fk, &v->fq, &g1);
		res_set(hz * 1.504f, t60 * 0.45f, &v->hold, &v->fb, &g2);
		v->ratio = g1;
		v->bend = g2 * (0.25f + 0.5f * chr);
		/* the mallet: its pulse dies in 6 ms (felt) to 1 ms (wood) */
		v->iinc = fexp2(-9.9658f / ((0.006f - 0.005f * chr) * VSR));
		v->idx = 0.35f * chr;
		if (v->t > t60 * 1.2f)
			v->stage = ST_IDLE;
		const float a = v->stage == ST_IDLE ? 0.0f : 0.9f;
		v->ainc = (a - v->amp) * ctl_inv;
		if (a <= 0.0f && v->amp < 0.0002f)
			v->amp = v->ainc = 0.0f;
	}
}
static int timp_render(chan *c, float *A)
{
	int any = 0;
	for (int i = 0; i < 3; i++) {
		nvoice *v = &c->v[i];
		if (v->amp <= 0.0f && v->ainc <= 0.0f)
			continue;
		any = 1;
		float y1 = v->f1, y2 = v->f2, z1 = v->idx2, z2 = v->menv2, amp = v->amp, m = v->menv;
		const float a1 = v->fk, b1 = v->fq, g1 = v->ratio, a2 = v->hold, b2 = v->fb, g2 = v->bend;
		const float mk = v->iinc, nz = v->idx, ai = v->ainc;
		const float xs = (1.0f - mk) * 0.8f;          /* (the pulse's area: the same strike whatever the mallet) */
		for (uint32_t j = 0; j < VSUB; j++) {
			const float x = m * xs * (1.0f + nz * nb_noise(&v->pm));
			m *= mk;
			const float n1 = a1 * y1 - b1 * y2 + g1 * x;
			const float n2 = a2 * z1 - b2 * z2 + g2 * x;
			y2 = y1; y1 = n1;
			z2 = z1; z1 = n2;
			A[j] += (n1 + n2) * amp;
			amp += ai;
		}
		v->f1 = y1; v->f2 = y2; v->idx2 = z1; v->menv2 = z2; v->amp = amp; v->menv = m;
	}
	return any;
}
static void timp_step(chan *c, int ch, uint32_t step, float act, int base)
{
	const int s64 = (int)(step % 64u);
	if ((step & 15u) == 0u && (c->seen_chord != chord_count || rnd() < 0.3f * act)) {
		c->seen_chord = chord_count;
		c->hq_n = 0;                              /* (a roll lands here) */
		c->last_note = place(chord_pc[0], (float)base, base - 5, base + 7);
		timp_strike(c, ch, c->last_note, 0.85f + 0.1f * rnd());
		return;
	}
	if ((step & 15u) == 8u && rnd() < 0.5f * act) {       /* the fifth, below, on beat three */
		const int n = place((chord_pc[0] + 7) % 12, (float)(base - 4), base - 9, base + 3);
		timp_strike(c, ch, n, 0.5f + 0.2f * rnd());
		return;
	}
	if (s64 == 56 && act > 0.45f && rnd() < act) {        /* a roll into the next phrase */
		c->hq_n = (uint8_t)(0.5f * 60.0f / gl_tempo_bpm(P.g[GP_TEMPO]) * 2.0f / 0.045f);
		c->hq_n = c->hq_n > 60 ? 60 : c->hq_n;
		c->hq_t = 0.0f;
		c->hq_dt = 0.045f;
		c->hq_vel = 0.2f;
	}
}

/* ---- Cello: one bowed saw; f1 f2 the low-pass's states, fk its coefficient; the body:
 * idx2 menv2 its states, fq fb its a b, idx its gain; hold, t as the horns'. A bow swells in over
 * most of a second and fades again before it runs out (held by MIDI past a bow's length, the bow
 * changes: a dip, and on) ---- */
static void cello_control(chan *c, int ch, float dt)
{
	const float chr = P.ch[ch][CP_CHAR], tone = eff_tone(ch), len = P.ch[ch][CP_LENGTH];
	const float sdt = dt * speed;
	const float att = 0.7f + 0.8f * (1.0f - tone), rel = 0.9f + 1.0f * len;
	ph_pending(c, ch, sdt);
	for (int i = 0; i < 3; i++) {
		nvoice *v = &c->v[i];
		if (v->stage == ST_IDLE && v->amp <= 0.0f) {
			v->ainc = 0.0f;
			continue;
		}
		v->t += sdt;
		if (v->stage == ST_ATT) {
			v->env += sdt / (ph_d ? d_att(att, v) : att);
			if (v->env >= 1.0f) {
				v->env = 1.0f;
				v->stage = ST_DEC;
			}
		} else if (v->stage == ST_DEC) {
			/* the bow: a slow fall through its length; a bow change (dip) every 5 s held */
			const float bp = v->mnote ? v->t - 5.0f * (float)(int)(v->t * 0.2f) : 1.0f;
			const float want = v->mnote && v->t > 2.0f && bp < 0.4f ? 0.55f : 0.78f + 0.15f * lean(v);
			v->env += (want - v->env) * (1.0f - dcoef(v->mnote ? 0.15f : 1.5f, sdt));
			v->hold -= sdt;
			if (v->hold <= 0.0f && !v->mnote)
				v->stage = ST_REL;
		} else if (v->stage == ST_REL) {
			v->env *= dcoef(v->hold < -0.5f ? ESH_LETGO(0.25f) : rel, sdt);
			if (v->env < 0.0005f) {
				v->env = 0.0f;
				v->stage = ST_IDLE;
			}
		}
		const float e2 = v->env * v->env;
		if (v->gli != 0.0f)                           /* (D: a slur, the finger sliding up the string: a cellist's portamento) */
			v->gli = v->gli < 0.003f && v->gli > -0.003f ? 0.0f : v->gli * dcoef(cp2_c ? 0.05f : 0.14f, sdt);
		const float hz = mtof(v->note + v->gli) * speed * pbend * own_vib(v, i, sdt, 0.0026f);
		v->ic = hz_inc(hz);
		/* the low-pass: with the bow's pressure, three to eight harmonics, and fewer as it
		 * climbs (an octave's worth darker for every two up from C3); never past 2.5 kHz */
		float fc = hz * (1.6f + (1.5f + 5.0f * (0.3f + 0.7f * chr) * (0.4f + 0.6f * tone)) * e2) * kt_dark(v->note);
		fc = clampf(fc, 80.0f, 1000.0f + 1500.0f * chr);
		v->fk = 1.0f - fexp2(-1.4427f * 6.2832f * fc / VSR);
		float g;
		/* the body: a wide hump (tasto) or the bridge's edge (ponticello); wide, so a vibrato
		 * doesn't swing the level */
		const float fb = 450.0f + 1200.0f * chr;
		band_set(fb, 500.0f + 700.0f * chr, &v->fq, &v->fb, &g);
		v->idx = g * 1.2f;
		const float a = e2 * v->vel * 0.9f;
		v->ainc = (a - v->amp) * ctl_inv;
		if (a <= 0.0f && v->amp < 0.0002f)
			v->amp = v->ainc = 0.0f;
	}
}
static int cello_render(chan *c, float *A, int ch)
{
	int any = 0;
	const float ros = 0.015f + 0.03f * P.ch[ch][CP_CHAR];
	for (int i = 0; i < 3; i++) {
		nvoice *v = &c->v[i];
		if (v->amp <= 0.0f && v->ainc <= 0.0f)
			continue;
		any = 1;
		uint32_t pc = v->pc;
		const uint32_t ic = v->ic;
		float amp = v->amp, y1 = v->f1, y2 = v->f2, z1 = v->idx2, z2 = v->menv2;
		const float k = v->fk, ba = v->fq, bb = v->fb, bg = v->idx, ai = v->ainc;
		for (uint32_t j = 0; j < VSUB; j++) {
			const float s = nb_saw(pc, ic) + ros * nb_noise(&v->pm);
			y1 += k * (s - y1);
			y2 += k * (y1 - y2);
			const float z = ba * z1 - bb * z2 + bg * y2;
			z2 = z1; z1 = z;
			A[j] += (0.75f * y2 + z) * amp;
			pc += ic;
			amp += ai;
		}
		v->pc = pc; v->amp = amp; v->f1 = y1; v->f2 = y2; v->idx2 = z1; v->menv2 = z2;
	}
	return any;
}

/* ---- Upright, as AMB-1's bass: per voice a sine and its octave and twelfth (one phase, pc);
 * menv the pluck's brightness (falling over ~0.3 s), menv2 the finger's thump, f1 its low-pass
 * state; hold: seconds before the finger lets go (-1 now) ---- */
static nvoice *upright_note(chan *c, int ch, int note, float vel, float hold)
{
	(void)ch;
	for (int i = 0; i < 2; i++)                    /* the last note stopped by the finger */
		if (sounding(&c->v[i]) && !c->v[i].mnote) {
			c->v[i].hold = -1.0f;
			c->v[i].stage = ST_REL;
		}
	nvoice *v = alloc(c, 2);
	if (!sounding(v))
		make_room(v);
	nv_trigger(v, (float)note, vel, 1.0f, 0);
	v->hold = hold;
	v->menv2 = 1.0f;
	c->last_note = note;
	c->glow = vel;
	return v;
}
static void upright_control(chan *c, int ch, float dt)
{
	const float tone = eff_tone(ch), len = P.ch[ch][CP_LENGTH];
	const float sdt = dt * speed, T = expmap(len, 1.2f, 5.0f);
	for (int i = 0; i < 2; i++) {
		nvoice *v = &c->v[i];
		if (v->stage == ST_IDLE && v->amp <= 0.0f) {
			v->ainc = 0.0f;
			continue;
		}
		v->t += sdt;
		if (v->stage == ST_ATT) {
			v->env += sdt / 0.008f;
			if (v->env >= 1.0f) {
				v->env = 1.0f;
				v->stage = ST_DEC;
			}
		} else if (v->stage == ST_DEC) {
			v->env *= dcoef(T, sdt);
			v->hold -= sdt;
			if ((v->hold <= 0.0f && !v->mnote) || v->env < 0.0005f)
				v->stage = ST_REL;
		} else if (v->stage == ST_REL) {
			v->env *= dcoef(v->hold < -0.5f ? 0.08f : 0.25f, sdt);
			if (v->env < 0.0005f) {
				v->env = 0.0f;
				v->stage = ST_IDLE;
			}
		}
		v->menv *= dcoef(0.25f + 0.3f * tone, sdt);   /* the pluck's brightness */
		/* a string plucked hard sits a little sharp for a moment */
		v->ic = hz_inc(mtof(v->note + 0.12f * v->vel * fexp2(-v->t * 18.0f)) * speed * pbend);
		v->fk = 0.42f + 0.25f * tone;               /* the octave: always there (it carries the note) */
		v->fq = (0.08f + 0.35f * tone) * (0.3f + 0.7f * v->menv);   /* the twelfth: mostly the pluck */
		v->bend = 1.0f - fexp2(-1.4427f * 6.2832f * 500.0f / VSR);   /* the thump's low-pass */
		const float a = v->env * v->vel * 0.62f;
		v->ainc = (a - v->amp) * ctl_inv;
		if (a <= 0.0f && v->amp < 0.0002f)
			v->amp = v->ainc = 0.0f;
	}
}
static int upright_render(chan *c, float *A)
{
	int any = 0;
	for (int i = 0; i < 2; i++) {
		nvoice *v = &c->v[i];
		if (v->amp <= 0.0f && v->ainc <= 0.0f)
			continue;
		any = 1;
		uint32_t pc = v->pc;
		const uint32_t ic = v->ic;
		float amp = v->amp, th = v->menv2, y = v->f1;
		const float h2 = v->fk, h3 = v->fq, k = v->bend, ai = v->ainc;
#ifdef GL_HOST_CROSS
		if (xc_on && th < 1e-5f && y < 1e-5f && y > -1e-5f) {   /* (the thump is over, 100 dB down: the tone alone) */
			GL_UNROLL_X
			for (uint32_t j = 0; j < VSUB; j++) {
				A[j] += (sin_u(pc) + h2 * sin_u(2u * pc) + h3 * sin_u(3u * pc)) * amp;
				pc += ic;
				amp += ai;
			}
			v->pc = pc; v->amp = amp;
			continue;
		}
#endif
		for (uint32_t j = 0; j < VSUB; j++) {
			y += k * (nb_noise(&v->pm) * th - y);
			th *= 0.996f;                          /* (the thump: ~20 ms) */
			A[j] += (sin_u(pc) + h2 * sin_u(2u * pc) + h3 * sin_u(3u * pc) + 1.5f * y) * amp;
			pc += ic;
			amp += ai;
		}
		v->pc = pc; v->amp = amp; v->menv2 = th; v->f1 = y;
	}
	return any;
}
/* AMB-1's bass, plucked: the chord's root on a new chord, held; more ACTIVITY, the bar's root
 * again and then the half bar; CHARACTER brings in the fifth, then a passing note now and then */
static int f2_upright_solo(chan *c, int ch, int b, int base, float beat);
static uint8_t f2_wn;                                  /* (City Pop II's shift presets: in the noir world now; the upright in two there) */
static void upright_step(chan *c, int ch, uint32_t step, float act, int base)
{
	const int b = (int)(step & 15u);
	const int lo = base - 5, hi = base + 7;
	const float chr = P.ch[ch][CP_CHAR];
	const float beat = 60.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
	if (f2_upright_solo(c, ch, b, base, beat))
		return;                                        /* (C's bass solo) */
	if (b == 0 && (c->seen_chord != chord_count || rnd() < act * act || f2_wn)) {
		c->seen_chord = chord_count;
		upright_note(c, ch, place(chord_pc[0], (float)base, lo, hi), 0.75f + 0.15f * rnd(), 3.6f * beat);
	} else if (b == 8 && ((act > 0.45f && rnd() < act) || (f2_wn && rnd() < 0.85f))) {
		int note;
		if (rnd() < chr * 0.6f)
			note = place((chord_pc[0] + 7) % 12, (float)c->last_note, lo, hi);       /* the fifth */
		else if (rnd() < chr * 0.3f)
			note = pick_note(c, c->last_note - 3, c->last_note + 3, 0.4f);          /* a passing note */
		else
			note = place(chord_pc[0], (float)c->last_note, lo, hi);
		upright_note(c, ch, note, 0.55f + 0.15f * rnd(), 1.8f * beat);
	}
}

/* ---- Haze: grains of the reverb's tail. Its last four seconds at 8 kHz (written from the space,
 * only while a channel plays Haze, only in the audition builds). Per grain as the Grains': pc its
 * place, fk the fraction, fq its rate (negative: reversed), t its window, hold the window's step ---- */
#if defined(GL_DEMO_PIECES) && !defined(GL_NO_HAZE_RAM)
#define HZ_N 32768u
static float hz_ring[HZ_N];
static uint32_t hz_ph;
static float hz_acc;
#else
#define HZ_N 1u
static float hz_ring[HZ_N];
#endif
static uint32_t hz_w;
static void haze_write(const float *L, const float *R, uint32_t n)
{
#if defined(GL_DEMO_PIECES) && !defined(GL_NO_HAZE_RAM)
	if (CH[0].voice != GV_HAZE && CH[1].voice != GV_HAZE && CH[2].voice != GV_HAZE && CH[3].voice != GV_HAZE)
		return;
	for (uint32_t j = 0; j < n; j++) {
		hz_acc += L[j] + R[j];
		if (++hz_ph >= 3u) {                       /* 24 kHz to 8: three averaged */
			hz_ph = 0;
			hz_ring[++hz_w & (HZ_N - 1u)] = hz_acc * (1.0f / 6.0f);
			hz_acc = 0.0f;
		}
	}
#else
	(void)L; (void)R; (void)n;
#endif
}
#if defined(GL_NO_HAZE_RAM)
/* (on the device there is no room for the tail's four seconds: Haze reads the echo's tape, the same
 * size and rate, and keeps its own way of reading it, long, slow, low and reversed) */
static float haze_read(uint32_t i, float f) { return grain_read(i, f); }
#define HZ_W() grain_w()
#else
static float haze_read(uint32_t i, float f)
{
	const float a = hz_ring[i & (HZ_N - 1u)], b = hz_ring[(i + 1u) & (HZ_N - 1u)];
	return a + (b - a) * f;
}
#define HZ_W() hz_w
#endif
static void haze_grain(chan *c, int ch, float r, float vel)
{
	const float chr = P.ch[ch][CP_CHAR], len = P.ch[ch][CP_LENGTH];
	int k = 0;
	for (int i = 0; i < 4; i++)
		if (c->v[i].stage == ST_IDLE) {
			k = i;
			break;
		} else if (c->v[i].t > c->v[k].t)
			k = i;
	nvoice *v = &c->v[k];
	const float dur = expmap(len, 0.25f, 1.6f);
	const float span = dur * 8000.0f * (r < 0.0f ? -r : r);
	float back = (0.3f + 3.0f * chr * rnd()) * 8000.0f;
	if (r > 1.0f && back < dur * 8000.0f * (r - 1.0f) + 200.0f)
		back = dur * 8000.0f * (r - 1.0f) + 200.0f;      /* a fast grain must not overtake the head */
	if (back + span > 31000.0f)
		back = 31000.0f - span;
	if (back < 200.0f)
		back = 200.0f;
	v->pc = HZ_W() - (uint32_t)back;
	v->fk = 0.0f;
	v->fq = r * (8000.0f / VSR);
	v->t = 0.0f;
	v->hold = 1.0f / (dur * VSR);
	v->vel = vel;
	v->side = (uint8_t)(rnd32() & 1u);
	v->stage = ST_DEC;
	notes_fired++;
	c->glow = vel * 0.5f;
}
static void haze_step(chan *c, int ch, uint32_t step)
{
	(void)step;
	const float act = eff_activity(ch), chr = P.ch[ch][CP_CHAR];
	if (rnd() >= act * act * 0.35f)
		return;
	/* as it is, an octave down, reversed, and (stranger) a fifth up or reversed an octave down */
	static const float R[5] = {1.0f, 0.5f, -1.0f, 1.5f, -0.5f};
	const int ri = rnd() < 1.0f - chr ? (rnd() < 0.5f ? 0 : 1) : rndi(5);
	haze_grain(c, ch, R[ri], 0.6f + 0.4f * rnd());
}
static void haze_note(chan *c, int ch, int note, float vel)
{
	haze_grain(c, ch, clampf(fexp2((float)(note - 60) * (1.0f / 12.0f)), 0.25f, 2.0f), 0.5f + 0.5f * vel);
}
static int haze_render(chan *c, float *A, float *B)
{
	int any = 0;
	for (int i = 0; i < 4; i++) {
		nvoice *v = &c->v[i];
		if (v->stage == ST_IDLE)
			continue;
		any = 1;
		uint32_t p = v->pc;
		float f = v->fk, t = v->t;
		const float r = v->fq, dt = v->hold, g = v->vel * 3.0f;
		float *out = v->side ? B : A;
		for (uint32_t j = 0; j < VSUB && t < 1.0f; j++) {
			const float s = sin_u((uint32_t)(t * 2147483648.0f));
			out[j] += haze_read(p, f) * s * s * g;
			f += r;
			const int32_t w = (int32_t)(f >= 0.0f ? f : f - 1.0f);   /* (floor: reversed grains step back) */
			p += (uint32_t)w;
			f -= (float)w;
			t += dt;
		}
		v->pc = p; v->fk = f; v->t = t;
		if (t >= 1.0f)
			v->stage = ST_IDLE;
	}
	return any;
}

/* ---- Vibes: per voice a sine and its fourth harmonic (pc, pc2), menv the fourth's life; the
 * motor's tremolo for the whole channel in lfo2. Played on the bells' loops (bells_beat; its
 * pending notes land through chan_control) ---- */
static void vibes_control(chan *c, int ch, float dt)
{
	const float chr = P.ch[ch][CP_CHAR], tone = eff_tone(ch), len = P.ch[ch][CP_LENGTH];
	const float sdt = dt * speed;
	/* the motor: off below a fifth of CHARACTER, then 3 to 7 Hz, deeper as it goes */
	const float rate = chr < 0.2f ? 0.0f : 3.0f + 4.0f * (chr - 0.2f) / 0.8f;
	c->lfo2 += (uint32_t)(sdt * rate * 4294967296.0f);
	c->swell = chr < 0.2f ? 0.0f : 0.15f + 0.4f * (chr - 0.2f) / 0.8f;   /* (its depth, kept for render) */
	ph_pending(c, ch, sdt);
	for (int i = 0; i < 4; i++) {
		nvoice *v = &c->v[i];
		if (v->stage == ST_IDLE && v->amp <= 0.0f) {
			v->ainc = 0.0f;
			continue;
		}
		if (c->bp_fade & (1u << i))
			v->env *= dcoef(0.012f, dt);         /* making way for the next bar */
		/* a soft mallet (5 ms), the pedal down: 1.5 to 7 s, low bars longer */
		const float ring = clampf(1.0f + (60.0f - v->note) * 0.012f, 0.6f, 1.4f);
		nv_perc(v, 0.005f, expmap(len, 1.5f, 7.0f) * ring / speed, 0.35f / speed, 0.0f, dt);
		const float hz = mtof(v->note) * speed * pbend;
		v->ic = hz_inc(hz);
		v->ic2 = hz_inc(hz * 4.0f);
		v->fk = (0.08f + 0.3f * tone) * clampf(fexp2(-(v->note - 60.0f) * (1.0f / 18.0f)), 0.15f, 1.0f);
		v->hold = clampf(1.0f - (v->note - 64.0f) * 0.02f, 0.6f, 1.0f);   /* high bars a little softer */
	}
}
static int vibes_render(chan *c, float *A, float *B)
{
	int any = 0;
	const float tr = 1.0f - c->swell * 0.5f * (1.0f + sin_u(c->lfo2));
	for (int i = 0; i < 4; i++) {
		nvoice *v = &c->v[i];
		if (v->amp <= 0.0f && v->ainc <= 0.0f)
			continue;
		any = 1;
		uint32_t p1 = v->pc, p2 = v->pc2;
		const uint32_t i1 = v->ic, i2 = v->ic2;
		float amp = v->amp;
		const float l2 = v->menv * v->fk, ai = v->ainc, g = tr * v->hold * 0.8f;
		float *out = v->side ? B : A;
		for (uint32_t j = 0; j < VSUB; j++) {
			out[j] += (sin_u(p1) + l2 * sin_u(p2)) * amp * g;
			p1 += i1; p2 += i2;
			amp += ai;
		}
		v->pc = p1; v->pc2 = p2; v->amp = amp;
	}
	return any;
}

/* ---- Brushes: in the Kit's room. The sweep is the brush going round the head: as it circles it
 * crosses the stereo field and back, its colour rises and falls (nearer the rim, brighter), and
 * the pressure swells twice a circle; each circle a little different in speed, colour and where
 * it starts. A tap is the brush laid on the head, then dragged off it (a soft tail). Busier, a
 * faint stir carries on underneath, wandering in level. A quiet ride; a felt kick, barely there ---- */
typedef struct {
	float sw_ph, sw_dt, sw_a, sw_fc, sw_p0, sw_y1, sw_y2, sw_ba, sw_bb, sw_bg;   /* the sweep */
	float tp_a, tp_k, dr_a, dr_k, tp_y1, tp_y2, tp_ba, tp_bb, tp_bg;            /* the tap and its drag */
	float rd_a, rd_k, rd_y1, rd_y2, rd_z1, rd_z2;                               /* the ride: two narrow bands */
	float rd_aa, rd_ab, rd_ag, rd_ba, rd_bb, rd_bg;
	float kk_ph, kk_f, kk_a, kk_k;                                              /* the felt kick */
	float st_a, st_want, st_y;                                                  /* the stir */
	uint32_t rng;
} br_state;
_Static_assert(sizeof(br_state) <= sizeof(kit_state), "the Brushes live in the Kit's room");
#define BR(c) ((br_state *)(void *)&(c)->kt)
enum { BR_SWEEP = 1, BR_TAP = 2, BR_RIDE = 4, BR_KICK = 8 };
static float br_rnd(br_state *S) { return 0.5f + 0.5f * nb_noise(&S->rng); }
static void br_fire(chan *c, int ch, int m, float vel)
{
	br_state *S = BR(c);
	const float tone = eff_tone(ch), len = P.ch[ch][CP_LENGTH];
	const float beat = 60.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
	if (S->rng == 0u)
		S->rng = 0x9E3779B9u;
	if (m & BR_SWEEP) {                           /* a circle of the brush: about two beats */
		S->sw_ph = 0.0f;
		S->sw_dt = 1.0f / ((1.6f + 0.5f * br_rnd(S)) * beat * VSR);
		S->sw_a = vel * (0.2f + 0.12f * tone) * (0.8f + 0.4f * br_rnd(S));
		S->sw_fc = (1500.0f + 1300.0f * tone) * (0.85f + 0.3f * br_rnd(S));
		S->sw_p0 = br_rnd(S);
	}
	if (m & BR_TAP) {                             /* laid on the head, then dragged off it */
		S->tp_a = vel * 0.32f;
		S->tp_k = fexp2(-9.9658f / ((0.05f + 0.08f * len) * VSR));
		S->dr_a = vel * 0.12f;
		S->dr_k = fexp2(-9.9658f / ((0.18f + 0.15f * len) * VSR));
		band_set(1700.0f + 1100.0f * tone, 2000.0f, &S->tp_ba, &S->tp_bb, &S->tp_bg);
	}
	if (m & BR_RIDE) {
		S->rd_a = vel * 0.08f;
		S->rd_k = fexp2(-9.9658f / ((0.8f + 1.4f * len) * VSR));
		band_set(4000.0f + 700.0f * tone, 500.0f, &S->rd_aa, &S->rd_ab, &S->rd_ag);
		band_set(5600.0f + 900.0f * tone, 700.0f, &S->rd_ba, &S->rd_bb, &S->rd_bg);
	}
	if (m & BR_KICK) {
		S->kk_ph = 0.0f;
		S->kk_f = 70.0f;
		S->kk_a = vel * 0.5f;
		S->kk_k = fexp2(-9.9658f / (0.35f * VSR));
	}
	notes_fired++;
#ifdef GL_NOTE_LOG
	if (m & BR_SWEEP)
		nl_drum(ch, 40, vel);                      /* (the lab's note log: a sweep, a tap, the felt kick) */
	if (m & BR_TAP)
		nl_drum(ch, 38, vel);
	if (m & BR_KICK)
		nl_drum(ch, 36, vel);
#endif
	c->glow = vel * 0.6f;
}
static void br_step(chan *c, int ch, uint32_t step)
{
	br_state *S = BR(c);
	float act = eff_activity(ch);
	const float chr = P.ch[ch][CP_CHAR];
	if (ph_style == 2 && ph_piece) {
		/* C: the brushes with the arc: taps coming in as it fills, fading almost out at its
		 * sparest and coming back */
		const float p = c_int();
		act *= 0.6f + 1.0f * p;
		const float want = 0.15f + 0.85f * clampf((p - 0.15f) * 2.2f, 0.0f, 1.0f);
		arc_d[ch] += (want - arc_d[ch]) * 0.02f;
	} else
		arc_d[ch] = 1.0f;
	const int s16 = (int)(step & 15u);
	int m = 0;
	float vel = 0.8f + 0.2f * rnd();
	if ((s16 == 0 || s16 == 8) && act > 0.08f)
		m |= BR_SWEEP;
	if ((s16 == 4 || s16 == 12) && act > 0.3f && rnd() < 0.6f + act)
		m |= BR_TAP;
	(void)chr;                                     /* (the ride is gone: its narrow bands sang like a kettle) */
	if (s16 == 0 && act > 0.7f && rnd() < 0.5f)
		m |= BR_KICK;
	const int acc = cp2_on && cp2_dplus;               /* (City Pop II's D+: the brushes' accents, below) */
	if (!m && act > 0.4f && (s16 & 1) && rnd() < (acc ? (s16 == 7 || s16 == 15 ? 0.22f : 0.05f) : 0.03f) * act) {
		m = BR_TAP;
		vel = acc ? 0.2f + 0.06f * (float)(s16 == 15) : 0.3f;   /* (D+: ghosts, more on the and-a of 2 and 4, softer) */
	} else if (acc && m) {
		/* D+: the sweep on 1 leaning, on 3 back; the tap on 4 over the one on 2; each phrase's bars
		 * rising and falling */
		const uint32_t b = (step >> 4) & 3u;
		vel *= (b == 0u ? 1.0f : b == 1u ? 0.86f : b == 2u ? 0.94f : 0.9f) *
		       (s16 == 0 ? 1.1f : s16 == 8 ? 0.8f : s16 == 12 ? 1.06f : s16 == 4 ? 0.82f : 1.0f);
	}
	if ((s16 & 3) == 0)                            /* the stir: busier, a faint bed, wandering */
		S->st_want = act > 0.55f ? (act - 0.55f) * 0.05f * (0.4f + 0.6f * rnd()) : 0.0f;
	if (m)
		br_fire(c, ch, m, vel);
}
static int br_render(chan *c, float *A, float *B)
{
	br_state *S = BR(c);
	if (S->sw_ph >= 1.0f && S->tp_a < 1e-4f && S->dr_a < 1e-4f && S->rd_a < 1e-4f && S->kk_a < 1e-4f &&
	    S->st_a < 1e-5f && S->st_want <= 0.0f)
		return 0;
	/* the sweep's place in its circle, for this block: colour, pressure, where it is across */
	float swe = 0.0f, pan = 0.5f;
	if (S->sw_ph < 1.0f) {
		const uint32_t ph = (uint32_t)(S->sw_ph * 4294967296.0f);
		const uint32_t p0 = (uint32_t)(S->sw_p0 * 4294967296.0f);
		const float half = sin_u(ph >> 1);           /* 0 .. 1 .. 0 over the circle */
		swe = half * half * (0.72f + 0.28f * sin_u(2u * ph + 0x40000000u)) * S->sw_a;
		pan = 0.5f + 0.26f * sin_u(ph + p0);
		band_set(S->sw_fc * (1.0f + 0.3f * sin_u(ph + p0 + 0x40000000u)), S->sw_fc * 0.9f, &S->sw_ba, &S->sw_bb, &S->sw_bg);
	}
	S->st_a += (S->st_want - S->st_a) * 0.01f;
	const float gl = 1.3f * (1.0f - pan), gr = 1.3f * pan;
#ifdef GL_HOST_CROSS
	/* (the same, a part at a time, each with its state in registers; the noise from a quicker generator) */
	float n[VSUB];
	uint32_t q = S->rng;
	GL_UNROLL_X
	for (uint32_t j = 0; j < VSUB; j++) {
		q = q * 1664525u + 1013904223u;
		n[j] = (float)(int32_t)q * (1.0f / 2147483648.0f);
	}
	S->rng = q;
	if (swe > 0.0f) {
		const float a = S->sw_ba, b = S->sw_bb, g = S->sw_bg * swe;
		float y1 = S->sw_y1, y2 = S->sw_y2;
		GL_UNROLL_X
		for (uint32_t j = 0; j < VSUB; j++) {
			const float y = a * y1 - b * y2 + g * n[j];
			y2 = y1; y1 = y;
			A[j] += y * gl;
			B[j] += y * gr;
		}
		S->sw_y1 = y1; S->sw_y2 = y2;
	}
	if (S->tp_a > 1e-4f || S->dr_a > 1e-4f) {
		const float a = S->tp_ba, b = S->tp_bb, g = S->tp_bg, tk = S->tp_k, dk = S->dr_k;
		float y1 = S->tp_y1, y2 = S->tp_y2, t = S->tp_a, d = S->dr_a;
		GL_UNROLL_X
		for (uint32_t j = 0; j < VSUB; j++) {
			const float y = a * y1 - b * y2 + g * n[j] * (t + d);
			y2 = y1; y1 = y;
			A[j] += y;
			B[j] += y;
			t *= tk;
			d *= dk;
		}
		S->tp_y1 = y1; S->tp_y2 = y2; S->tp_a = t; S->dr_a = d;
	}
	if (S->rd_a > 1e-4f) {
		const float a = S->rd_aa, b = S->rd_ab, g = S->rd_ag * S->rd_a, a2 = S->rd_ba, b2 = S->rd_bb, g2 = S->rd_bg * S->rd_a;
		float y1 = S->rd_y1, y2 = S->rd_y2, z1 = S->rd_z1, z2 = S->rd_z2;
		GL_UNROLL_X
		for (uint32_t j = 0; j < VSUB; j++) {
			const float y = a * y1 - b * y2 + g * n[j], z = a2 * z1 - b2 * z2 + g2 * n[j];
			y2 = y1; y1 = y;
			z2 = z1; z1 = z;
			A[j] += 0.9f * (y + z);
			B[j] += 1.5f * (y + z);
		}
		S->rd_y1 = y1; S->rd_y2 = y2; S->rd_z1 = z1; S->rd_z2 = z2;
	}
	if (S->kk_a > 1e-4f) {
		float ph = S->kk_ph, f = S->kk_f, k = S->kk_a;
		const float kk = S->kk_k;
		GL_UNROLL_X
		for (uint32_t j = 0; j < VSUB; j++) {
			const float x = k * sin_u((uint32_t)(ph * 4294967296.0f));
			ph += f * (1.0f / VSR);
			ph -= ph >= 1.0f ? 1.0f : 0.0f;
			f += (46.0f - f) * 0.0006f;
			k *= kk;
			A[j] += x;
			B[j] += x;
		}
		S->kk_ph = ph; S->kk_f = f; S->kk_a = k;
	}
	if (S->st_a > 1e-5f) {
		float y = S->st_y;
		const float s = S->st_a;
		GL_UNROLL_X
		for (uint32_t j = 0; j < VSUB; j++) {
			y += 0.2f * (n[j] - y);
			A[j] += y * s;
			B[j] += y * s;
		}
		S->st_y = y;
	}
#else
	for (uint32_t j = 0; j < VSUB; j++) {
		const float n = nb_noise(&S->rng);
		float x = 0.0f, l = 0.0f, r = 0.0f;
		if (swe > 0.0f) {
			const float y = S->sw_ba * S->sw_y1 - S->sw_bb * S->sw_y2 + S->sw_bg * n * swe;
			S->sw_y2 = S->sw_y1; S->sw_y1 = y;
			l += y * gl;
			r += y * gr;
		}
		if (S->tp_a > 1e-4f || S->dr_a > 1e-4f) {
			const float y = S->tp_ba * S->tp_y1 - S->tp_bb * S->tp_y2 + S->tp_bg * n * (S->tp_a + S->dr_a);
			S->tp_y2 = S->tp_y1; S->tp_y1 = y;
			x += y;
			S->tp_a *= S->tp_k;
			S->dr_a *= S->dr_k;
		}
		if (S->rd_a > 1e-4f) {
			const float y = S->rd_aa * S->rd_y1 - S->rd_ab * S->rd_y2 + S->rd_ag * n * S->rd_a;
			const float z = S->rd_ba * S->rd_z1 - S->rd_bb * S->rd_z2 + S->rd_bg * n * S->rd_a;
			S->rd_y2 = S->rd_y1; S->rd_y1 = y;
			S->rd_z2 = S->rd_z1; S->rd_z1 = z;
			l += 0.9f * (y + z);
			r += 1.5f * (y + z);                       /* (the ride a little to the right) */
		}
		if (S->kk_a > 1e-4f) {
			x += S->kk_a * sin_u((uint32_t)(S->kk_ph * 4294967296.0f));
			S->kk_ph += S->kk_f * (1.0f / VSR);
			S->kk_ph -= S->kk_ph >= 1.0f ? 1.0f : 0.0f;
			S->kk_f += (46.0f - S->kk_f) * 0.0006f;
			S->kk_a *= S->kk_k;
		}
		S->st_y += 0.2f * (n - S->st_y);                /* the stir: soft, low-passed */
		x += S->st_y * S->st_a;
		A[j] += x + l;
		B[j] += x + r;
	}
#endif
	if (S->sw_ph < 1.0f)
		S->sw_ph += S->sw_dt * (float)VSUB;
	return 1;
}

/* ================================================================ the noir side's harmony */
/* A progression's chord: its root in semitones above the key's, its notes above its root (up to
 * four), its colour tones (bits above its root: 2 the ninth, 5 the eleventh, 6 the sharp eleventh,
 * 9 the thirteenth, 11 the major seventh, 1 the flat ninth), and its bars. These follow what the
 * scores and the players' own accounts show, as approximations, with no one's melody in them */
typedef struct { int8_t root; uint8_t n; int8_t iv[4]; uint16_t col; uint8_t bars; } prog_step;
#define C9 (1u << 2)
#define C11 (1u << 5)
#define CS11 (1u << 6)
#define C13 (1u << 9)
#define CM7 (1u << 11)
#define CB9 (1u << 1)
/* 1 Ascenseur pour l'echafaud: the session as Pierre Michelot recalled it, D minor and C7, four
 * bars each, ad lib (in the key's Dorian: i m7, bVII7) */
static const prog_step PG_LIFT[] = {
	{0, 4, {0, 3, 7, 10}, C9 | C11, 4}, {10, 4, {0, 4, 7, 10}, C9 | C13, 4}};
/* 2 Blade Runner's love theme (after a transcription's reading): IV and I for eight bars, then
 * ii, III7, vi, vi dim, bVII, V7 and home */
static const prog_step PG_RAIN[] = {
	{5, 4, {0, 4, 7, 11}, C9 | CS11, 2}, {0, 4, {0, 4, 7, 11}, C9 | C13, 2},
	{5, 4, {0, 4, 7, 11}, C9 | CS11, 2}, {0, 4, {0, 4, 7, 11}, C9 | C13, 2},
	{2, 4, {0, 3, 7, 10}, C9 | C11, 1}, {4, 4, {0, 4, 7, 10}, CB9, 1}, {9, 4, {0, 3, 7, 10}, C9, 1},
	{9, 4, {0, 3, 6, 9}, 0, 1}, {10, 4, {0, 4, 7, 11}, C9, 1}, {7, 4, {0, 4, 7, 10}, C9 | C13, 1},
	{0, 4, {0, 4, 7, 11}, C9 | C13, 2}};
/* 3 Badalamenti: the Twin Peaks theme's own few chords (I, vi, IV, V, diatonic), coloured and
 * slowed: Imaj7, vi9, IVmaj7 with its sharp eleventh, V suspended, then V */
static const prog_step PG_PINES[] = {
	{0, 4, {0, 4, 7, 11}, C9, 2}, {9, 4, {0, 3, 7, 10}, C9, 2}, {5, 4, {0, 4, 7, 11}, C9 | CS11, 2},
	{7, 4, {0, 5, 7, 10}, C9, 1}, {7, 3, {0, 4, 7}, C9, 1}};
/* 4 Bohren: a few minor chords turning over like pages, each moving to a distant minor (i, the
 * minor bVI, iv, the minor v), four bars each */
static const prog_step PG_DOOM[] = {
	{0, 3, {0, 3, 7}, C9, 4}, {8, 3, {0, 3, 7}, C9, 4}, {5, 4, {0, 3, 7, 10}, C9, 4}, {7, 3, {0, 3, 7}, C9 | C11, 4}};
/* 5 the noir line cliche: the minor chord with its inner line falling a semitone at a time (root,
 * major seventh, seventh, sixth), then iv and V7 */
static const prog_step PG_CLICHE[] = {
	{0, 3, {0, 3, 7}, C9, 2}, {0, 4, {0, 3, 7, 11}, C9, 2}, {0, 4, {0, 3, 7, 10}, C9, 2}, {0, 4, {0, 3, 7, 9}, C9, 2},
	{5, 4, {0, 3, 7, 10}, C9, 2}, {7, 4, {0, 4, 7, 10}, CB9, 2}};
/* 6 Subterraneans: major and minor on the same ground, slow (I, bVI, bVII, i, iv) */
static const prog_step PG_WALL[] = {
	{0, 3, {0, 4, 7}, C9 | CM7, 4}, {8, 3, {0, 4, 7}, C9 | CM7, 4}, {10, 3, {0, 4, 7}, C9, 4},
	{0, 3, {0, 3, 7}, C9, 4}, {5, 3, {0, 3, 7}, C9, 4}};
/* 7 a ballad's changes, as Chet Baker played them: Imaj7, vi7, ii7, V7, then iii7, VI7, ii7, V7 */
static const prog_step PG_BALLAD[] = {
	{0, 4, {0, 4, 7, 11}, C9 | C13, 2}, {9, 4, {0, 3, 7, 10}, C9, 2}, {2, 4, {0, 3, 7, 10}, C9 | C11, 2},
	{7, 4, {0, 4, 7, 10}, C9 | C13, 2}, {4, 4, {0, 3, 7, 10}, C11, 2}, {9, 4, {0, 4, 7, 10}, C9, 2},
	{2, 4, {0, 3, 7, 10}, C9 | C11, 2}, {7, 4, {0, 4, 7, 10}, C9 | C13, 2}};
/* 8 (B) the line cliche once, then away from it: i held, bVI, iv and V before it comes round again */
static const prog_step PG_CLICHE2[] = {
	{0, 3, {0, 3, 7}, C9, 2}, {0, 4, {0, 3, 7, 11}, C9, 2}, {0, 4, {0, 3, 7, 10}, C9, 2}, {0, 4, {0, 3, 7, 9}, C9, 2},
	{5, 4, {0, 3, 7, 10}, C9, 2}, {7, 4, {0, 4, 7, 10}, CB9, 2},
	{0, 4, {0, 3, 7, 10}, C9 | C11, 4}, {8, 4, {0, 4, 7, 11}, C9, 4}, {5, 4, {0, 3, 7, 10}, C9, 2}, {7, 3, {0, 4, 7}, C9, 2}};
/* ---- city pop (155 on): the progressions of Japan's late-70s and 80s city pop, as the players and
 * the theory books name them; the chords as written in countless songs, no one's song in them ---- */
/* 9 the royal road (oudou shinkou): IVmaj7, V7, iii7, vi7, the progression Yumi Arai brought in */
static const prog_step PG_ROYAL[] = {
	{5, 4, {0, 4, 7, 11}, C9, 2}, {7, 4, {0, 4, 7, 10}, C9 | C13, 2}, {4, 4, {0, 3, 7, 10}, C11, 2}, {9, 4, {0, 3, 7, 10}, C9, 2}};
/* 10 the Just the Two of Us progression (marusa shinkou): IVmaj7, III7, vi7, then v7 and I7 turning
 * back to IV */
static const prog_step PG_MARUSA[] = {
	{5, 4, {0, 4, 7, 11}, C9, 2}, {4, 4, {0, 4, 7, 10}, CB9, 2}, {9, 4, {0, 3, 7, 10}, C9 | C11, 2},
	{7, 4, {0, 3, 7, 10}, C9, 1}, {0, 4, {0, 4, 7, 10}, C9 | C13, 1}};
/* 11 the turnaround: Imaj9, VI7 with its flat ninth, ii9, V13 */
static const prog_step PG_TURN[] = {
	{0, 4, {0, 4, 7, 11}, C9, 2}, {9, 4, {0, 4, 7, 10}, CB9, 2}, {2, 4, {0, 3, 7, 10}, C9 | C11, 2}, {7, 4, {0, 4, 7, 10}, C9 | C13, 2}};
/* 12 the Dorian vamp: i m9 and IV9, two bars each, a funk band's night drive */
static const prog_step PG_VAMP[] = {
	{0, 4, {0, 3, 7, 10}, C9 | C11, 2}, {5, 4, {0, 4, 7, 10}, C9 | C13, 2}};
/* 13 the coast: Imaj7 with its sharp eleventh and bVIImaj7 (bright, borrowed), then IVmaj7 and a
 * suspended V */
static const prog_step PG_COAST[] = {
	{0, 4, {0, 4, 7, 11}, C9 | CS11, 2}, {10, 4, {0, 4, 7, 11}, C9, 2}, {5, 4, {0, 4, 7, 11}, C9 | C13, 2}, {7, 4, {0, 5, 7, 10}, C9, 2}};
/* 14 the ballad: Imaj7, iii7, IVmaj7, then the minor iv (the wistful one), iii7, VI7, ii9, V13 */
static const prog_step PG_LETTER[] = {
	{0, 4, {0, 4, 7, 11}, C9, 2}, {4, 4, {0, 3, 7, 10}, C11, 2}, {5, 4, {0, 4, 7, 11}, C9, 2}, {5, 4, {0, 3, 7, 9}, C9, 2},
	{4, 4, {0, 3, 7, 10}, C9, 1}, {9, 4, {0, 4, 7, 10}, CB9, 1}, {2, 4, {0, 3, 7, 10}, C9 | C11, 2}, {7, 4, {0, 4, 7, 10}, C9 | C13, 2}};
/* 15 the fall: IVmaj7, iii7, VI7, ii7, V7 suspended, Imaj7, each pulled to the next by a fifth */
static const prog_step PG_FALL[] = {
	{5, 4, {0, 4, 7, 11}, C9, 2}, {4, 4, {0, 3, 7, 10}, C11, 2}, {9, 4, {0, 4, 7, 10}, CB9, 2},
	{2, 4, {0, 3, 7, 10}, C9, 2}, {7, 4, {0, 5, 7, 10}, C9, 2}, {0, 4, {0, 4, 7, 11}, C9 | C13, 2}};
/* 16 the minor circle: iv m9, bVII13, bIIImaj7, bVImaj7, ii half-diminished, V7 flat nine, i m9 */
static const prog_step PG_CIRCLE[] = {
	{5, 4, {0, 3, 7, 10}, C9, 2}, {10, 4, {0, 4, 7, 10}, C9 | C13, 2}, {3, 4, {0, 4, 7, 11}, C9, 2}, {8, 4, {0, 4, 7, 11}, C9 | CS11, 2},
	{2, 4, {0, 3, 6, 10}, 0, 1}, {7, 4, {0, 4, 7, 10}, CB9, 1}, {0, 4, {0, 3, 7, 10}, C9 | C11, 2}};
/* ---- city pop, version B (gl_citypop_style): after the chord sheets of particular songs, their
 * moves and colours, no song's sequence ---- */
/* 17 after Plastic Love's moves: the 2-5-3-6 (ii9, V9, iii7, vi9), then the IV made a dominant
 * seventh, a borrowed bVIImaj7, iii7 and VI7 leading back to ii */
static const prog_step PG_TWOFIVE[] = {
	{2, 4, {0, 3, 7, 10}, C9, 2}, {7, 4, {0, 4, 7, 10}, C9, 2}, {4, 4, {0, 3, 7, 10}, C11, 2}, {9, 4, {0, 3, 7, 10}, C9, 2},
	{5, 4, {0, 4, 7, 10}, C9, 2}, {10, 4, {0, 4, 7, 11}, C9, 2}, {4, 4, {0, 3, 7, 10}, C9, 1}, {9, 4, {0, 4, 7, 10}, CB9, 1}};
/* 18 after YMO and Sakamoto: a minor pentatonic over bVImaj13, a plain bVII and the minor home held
 * (in a minor key: the melody's pentatonic set by the piece's mode) */
static const prog_step PG_TECHNO[] = {
	{8, 4, {0, 4, 7, 11}, C9 | C13, 2}, {10, 3, {0, 4, 7}, C9, 2}, {0, 4, {0, 3, 7, 10}, C9 | C11, 4}};
/* 19 the diminished ballad (city pop's jazz: passing diminished chords): Imaj7, #i dim7, ii9, V13,
 * iii7, biii dim7, ii9, V7 suspended */
static const prog_step PG_DIMBALLAD[] = {
	{0, 4, {0, 4, 7, 11}, C9, 2}, {1, 4, {0, 3, 6, 9}, 0, 2}, {2, 4, {0, 3, 7, 10}, C9, 2}, {7, 4, {0, 4, 7, 10}, C9 | C13, 2},
	{4, 4, {0, 3, 7, 10}, C11, 2}, {3, 4, {0, 3, 6, 9}, 0, 2}, {2, 4, {0, 3, 7, 10}, C9 | C11, 2}, {7, 4, {0, 5, 7, 10}, C9, 2}};
/* 20 the walk down (a boogie's IVmaj7, iii7, ii9, Imaj9, stepping home), as in 80s city pop's
 * laid-back grooves */
static const prog_step PG_WALKDOWN[] = {
	{5, 4, {0, 4, 7, 11}, C9, 2}, {4, 4, {0, 3, 7, 10}, C11, 2}, {2, 4, {0, 3, 7, 10}, C9, 2}, {0, 4, {0, 4, 7, 11}, C9 | C13, 2}};
/* ---- City Pop II: the guide's progressions (as starting points, its own words: Imaj9-vi9-ii9-V13;
 * the secondary dominants travelling; IVmaj9-III7-vi9-ii9; the borrowed minor iv; the Just the Two
 * of Us family extended; its blueprint in A), pre-choruses climbing to the chorus, bridges on
 * borrowed chords, the minor and Dorian ones, and the last chord left ringing. Lengths in whole
 * bars, fitting the sections (four or eight) ---- */
#define MJ7 {0, 4, 7, 11}
#define DM7 {0, 4, 7, 10}
#define MN7 {0, 3, 7, 10}
/* 21 sophisticated: Imaj9, vi9, ii9, V13 */
static const prog_step PG_SOPH[] = {{0, 4, MJ7, C9, 1}, {9, 4, MN7, C9, 1}, {2, 4, MN7, C9, 1}, {7, 4, DM7, C9 | C13, 1}};
/* 22 travelling: Imaj9, VII7(b9), iii9, VI7, ii9, V13 */
static const prog_step PG_TRAVEL[] = {{0, 4, MJ7, C9, 2}, {11, 4, DM7, CB9, 1}, {4, 4, MN7, C9, 1}, {9, 4, DM7, 0, 1}, {2, 4, MN7, C9, 1}, {7, 4, DM7, C9 | C13, 2}};
/* 23 wistful: IVmaj9, III7(b9), vi9, ii9 */
static const prog_step PG_WIST[] = {{5, 4, MJ7, C9, 1}, {4, 4, DM7, CB9, 1}, {9, 4, MN7, C9, 1}, {2, 4, MN7, C9, 1}};
/* 24 the interchange: Imaj9, IVmaj9, iv m6, Imaj9 */
static const prog_step PG_INTER[] = {{0, 4, MJ7, C9, 1}, {5, 4, MJ7, C9, 1}, {5, 4, {0, 3, 7, 9}, C9, 1}, {0, 4, MJ7, C9 | C13, 1}};
/* 25 the Just the Two of Us family: IVmaj9, III7(b9), vi9, ii9, V13, Imaj9 */
static const prog_step PG_JTTOX[] = {{5, 4, MJ7, C9, 1}, {4, 4, DM7, CB9, 1}, {9, 4, MN7, C9, 1}, {2, 4, MN7, C9, 1}, {7, 4, DM7, C9 | C13, 2}, {0, 4, MJ7, C9, 2}};
/* 26 the guide's blueprint: Imaj9, III7(b9), vi9, II13, ii9, V13, Imaj9, vi7 */
static const prog_step PG_RECIPE[] = {{0, 4, MJ7, C9, 1}, {4, 4, DM7, CB9, 1}, {9, 4, MN7, C9, 1}, {2, 4, DM7, C9 | C13, 1},
                                      {2, 4, MN7, C9, 1}, {7, 4, DM7, C9 | C13, 1}, {0, 4, MJ7, C9, 1}, {9, 4, MN7, 0, 1}};
/* 27 a pre-chorus climbing: ii9, iii7, IVmaj9, V9sus4 */
static const prog_step PG_PRE1[] = {{2, 4, MN7, C9, 1}, {4, 4, MN7, C11, 1}, {5, 4, MJ7, C9, 1}, {7, 4, {0, 5, 7, 10}, C9, 1}};
/* 28 a chain of dominants: iii7, VI7(b9), ii9, V7(b9) */
static const prog_step PG_PRE2[] = {{4, 4, MN7, C11, 1}, {9, 4, DM7, CB9, 1}, {2, 4, MN7, C9, 1}, {7, 4, DM7, CB9, 1}};
/* 29 the diminished passing: IVmaj9, #iv dim7, V13, V9sus4 */
static const prog_step PG_PRE3[] = {{5, 4, MJ7, C9, 1}, {6, 4, {0, 3, 6, 9}, 0, 1}, {7, 4, DM7, C13, 1}, {7, 4, {0, 5, 7, 10}, C9, 1}};
/* 30 a bridge on borrowed chords: bVImaj9, bVII9, iii7, VI7(b9) */
static const prog_step PG_BR1[] = {{8, 4, MJ7, C9, 2}, {10, 4, DM7, C9, 2}, {4, 4, MN7, C11, 2}, {9, 4, DM7, CB9, 2}};
/* 31 the minor iv and an altered dominant: iv m9, bVII13, bIIImaj9, V7(#5 #9) */
static const prog_step PG_BR2[] = {{5, 4, MN7, C9, 2}, {10, 4, DM7, C9 | C13, 2}, {3, 4, MJ7, C9, 2}, {7, 4, {0, 4, 8, 10}, (1u << 3), 2}};
/* 32 minor: i m11, iv m9, bVII13, bIIImaj9 */
static const prog_step PG_MINV[] = {{0, 4, MN7, C9 | C11, 1}, {5, 4, MN7, C9, 1}, {10, 4, DM7, C9 | C13, 1}, {3, 4, MJ7, C9, 1}};
/* 33 minor chorus: bVImaj9, bVII9, v m7, i m9 */
static const prog_step PG_MINC[] = {{8, 4, MJ7, C9, 1}, {10, 4, DM7, C9, 1}, {7, 4, MN7, C11, 1}, {0, 4, MN7, C9, 1}};
/* 34 minor pre-chorus: ii half-diminished, V7(b9) */
static const prog_step PG_MINP[] = {{2, 4, {0, 3, 6, 10}, 0, 2}, {7, 4, DM7, CB9, 2}};
/* 35, 36 the last chord left ringing: Imaj9(13), i m11 */
static const prog_step PG_HOME[] = {{0, 4, MJ7, C9 | C13, 4}};
static const prog_step PG_HOMEM[] = {{0, 4, MN7, C9 | C11, 4}};
/* 37 a minor ballad: i m9, bVImaj9, iv m9, V7(b9) */
static const prog_step PG_MINB[] = {{0, 4, MN7, C9, 1}, {8, 4, MJ7, C9, 1}, {5, 4, MN7, C9, 1}, {7, 4, DM7, CB9, 1}};
/* 38 its chorus: bIIImaj9, bVImaj9(#11), ii half-diminished, V7(b9) */
static const prog_step PG_MINC2[] = {{3, 4, MJ7, C9, 1}, {8, 4, MJ7, C9 | CS11, 1}, {2, 4, {0, 3, 6, 10}, 0, 1}, {7, 4, DM7, CB9, 1}};
/* 39 Dorian's chorus, a 2-5-3-6 of the major a tone down: i m9, IV13, ii m11, v m9 */
static const prog_step PG_DORC[] = {{0, 4, MN7, C9, 1}, {5, 4, DM7, C9 | C13, 1}, {2, 4, MN7, C11, 1}, {7, 4, MN7, C9, 1}};
/* 40 its pre-chorus: bIIImaj9, IV13, v m11 */
static const prog_step PG_DORP[] = {{3, 4, MJ7, C9, 1}, {5, 4, DM7, C13, 1}, {7, 4, MN7, C11, 2}};
/* 41 its bridge: bVImaj9(#11), bVII9, i m9 */
static const prog_step PG_DORB[] = {{8, 4, MJ7, C9 | CS11, 2}, {10, 4, DM7, C9, 2}, {0, 4, MN7, C9, 4}};
#undef MJ7
#undef DM7
#undef MN7
/* 42 (C+'s key change) ii m9 and V7(b9) of the key a whole step up: from the old key, iii and VI */
static const prog_step PG_KEYUP[] = {{4, 4, {0, 3, 7, 10}, 1u << 2, 1}, {9, 4, {0, 4, 7, 10}, 1u << 1, 1}};   /* (C9, CB9) */
/* 43..48 the city-to-noir presets' pivots, two chords a bar each, named from the key they leave:
 * (two bars a chord: the pivot, played as dub space, four bars long)
 * 43 vi m9, III7(b9): the relative minor's i and V; 44 iv m9 (borrowed), V7(b9): the parallel minor;
 * 45 ii m11, III7(b9): the secondary dominant as the relative minor's V; 46 vii dim7, V7(b9) of the
 * parallel minor: the diminished seventh both keys share; 47 bVI maj9, bVII13: the relative major's IV
 * and V; 48 iv m9, V13: the dominant the parallel major shares */
static const prog_step PG_PIV1[] = {{9, 4, {0, 3, 7, 10}, 1u << 2, 2}, {4, 4, {0, 4, 7, 10}, 1u << 1, 2}};
static const prog_step PG_PIV2[] = {{5, 4, {0, 3, 7, 10}, 1u << 2, 2}, {7, 4, {0, 4, 7, 10}, 1u << 1, 2}};
static const prog_step PG_PIV3[] = {{2, 4, {0, 3, 7, 10}, (1u << 2) | (1u << 5), 2}, {4, 4, {0, 4, 7, 10}, 1u << 1, 2}};
static const prog_step PG_PIV4[] = {{11, 4, {0, 3, 6, 9}, 0, 2}, {7, 4, {0, 4, 7, 10}, 1u << 1, 2}};
static const prog_step PG_PIV5[] = {{8, 4, {0, 4, 7, 11}, 1u << 2, 2}, {10, 4, {0, 4, 7, 10}, (1u << 2) | (1u << 9), 2}};
static const prog_step PG_PIV6[] = {{5, 4, {0, 3, 7, 10}, 1u << 2, 2}, {7, 4, {0, 4, 7, 10}, (1u << 2) | (1u << 9), 2}};
/* ---- the giallo and girl-group pieces (171 on, audition): chords as the period's records and scores
 * use them, as approximations, with no one's song in them ----
 * 49 the lullaby turned: i(add9), the line cliche's first step (i with its major seventh), bVImaj7,
 * the minor iv with its sixth, ii half-diminished, V augmented (the sweet song with the floor gone) */
static const prog_step PG_LULLABY[] = {{0, 3, {0, 3, 7}, 1u << 2, 2}, {0, 4, {0, 3, 7, 11}, 0, 2}, {8, 4, {0, 4, 7, 11}, 1u << 2, 2},
                                       {5, 4, {0, 3, 7, 9}, 0, 2}, {2, 4, {0, 3, 6, 10}, 0, 1}, {7, 3, {0, 4, 8}, 0, 1}};
/* 50 prog-rock giallo: i, bVI, the Neapolitan bIImaj7, V7(b9), under an ostinato */
static const prog_step PG_PROFONDO[] = {{0, 3, {0, 3, 7}, 1u << 2, 2}, {8, 3, {0, 4, 7}, 0, 2}, {1, 4, {0, 4, 7, 11}, 0, 2}, {7, 4, {0, 4, 7, 10}, 1u << 1, 2}};
/* 51 vertigo: the minor chord with its major seventh sliding down a semitone at a time (i, vii, bvii),
 * then a diminished seventh, an augmented bVI and V7(b9): a staircase falling a fourth, E to B */
static const prog_step PG_VERTIGO[] = {{0, 4, {0, 3, 7, 11}, 1u << 2, 2}, {11, 4, {0, 3, 7, 11}, 0, 2}, {10, 4, {0, 3, 7, 11}, 0, 2},
                                       {9, 4, {0, 3, 6, 9}, 0, 2}, {8, 3, {0, 4, 8}, 0, 2}, {7, 4, {0, 4, 7, 10}, 1u << 1, 2}};
/* 52 lounge giallo, a minor bossa: i m6(9), iv m9, bVII13, bIIImaj9, bVImaj7(#11), ii half-diminished,
 * V7(b9), and home to the minor chord with its major seventh (the spy chord) */
static const prog_step PG_BOSSA[] = {{0, 4, {0, 3, 7, 9}, 1u << 2, 2}, {5, 4, {0, 3, 7, 10}, 1u << 2, 2}, {10, 4, {0, 4, 7, 10}, (1u << 2) | (1u << 9), 1},
                                     {3, 4, {0, 4, 7, 11}, 1u << 2, 1}, {8, 4, {0, 4, 7, 11}, 1u << 6, 2}, {2, 4, {0, 3, 6, 10}, 0, 1},
                                     {7, 4, {0, 4, 7, 10}, 1u << 1, 1}, {0, 4, {0, 3, 7, 11}, 1u << 2, 2}};
/* 53 the fifties progression of doo-wop and the girl groups: I, vi, IV, V7, plain triads */
static const prog_step PG_FIFTIES[] = {{0, 3, {0, 4, 7}, 0, 2}, {9, 3, {0, 3, 7}, 0, 2}, {5, 3, {0, 4, 7}, 0, 2}, {7, 4, {0, 4, 7, 10}, 0, 2}};
/* 54 a 12/8 ballad: the major line rising (I, I augmented, I6, I7) into IV, the minor iv, I and V7 */
static const prog_step PG_DOOWOP[] = {{0, 3, {0, 4, 7}, 1u << 2, 1}, {0, 3, {0, 4, 8}, 0, 1}, {0, 4, {0, 4, 7, 9}, 0, 1}, {0, 4, {0, 4, 7, 10}, 0, 1},
                                      {5, 3, {0, 4, 7}, 1u << 2, 1}, {5, 3, {0, 3, 7}, 0, 1}, {0, 3, {0, 4, 7}, 0, 1}, {7, 4, {0, 4, 7, 10}, 0, 1}};
/* 55 the teen melodrama's minor: i, bVI, bVII (the Aeolian turn), i, iv, V7(b9) */
static const prog_step PG_LAMENT[] = {{0, 3, {0, 3, 7}, 0, 2}, {8, 3, {0, 4, 7}, 0, 2}, {10, 3, {0, 4, 7}, 0, 2}, {0, 3, {0, 3, 7}, 0, 2},
                                      {5, 3, {0, 3, 7}, 0, 2}, {7, 4, {0, 4, 7, 10}, 1u << 1, 2}};
/* 56 pop's secondary dominants: I, III7 (lifting into vi), vi, IV, the minor iv, I, VI7 (into ii), ii7, V7 */
static const prog_step PG_BEAUTY[] = {{0, 3, {0, 4, 7}, 1u << 2, 2}, {4, 4, {0, 4, 7, 10}, 0, 2}, {9, 3, {0, 3, 7}, 0, 2}, {5, 3, {0, 4, 7}, 1u << 2, 1},
                                      {5, 3, {0, 3, 7}, 0, 1}, {0, 3, {0, 4, 7}, 0, 1}, {9, 4, {0, 4, 7, 10}, 0, 1}, {2, 4, {0, 3, 7, 10}, 0, 1},
                                      {7, 4, {0, 4, 7, 10}, 0, 1}};
/* ---- the world pieces (179 on, glag_wm.h): their bars are cycles of the piece's meter ---- */
/* 57 Afrobeat's vamp: i7 held, IV7, i7 again */
static const prog_step PG_LAGOS[] = {{0, 4, {0, 3, 7, 10}, 1u << 2 | 1u << 5, 4}, {5, 4, {0, 4, 7, 10}, 1u << 2, 2}, {0, 4, {0, 3, 7, 10}, 1u << 2, 2}};
/* 58 Ethio-jazz in the tizita: i, bVImaj7, i */
static const prog_step PG_ADDIS[] = {{0, 3, {0, 3, 7}, 1u << 2, 2}, {8, 4, {0, 4, 7, 11}, 0, 1}, {0, 3, {0, 3, 7}, 1u << 2, 1}};
/* 59 the mbira's cycle of four phrases: I, I, IV, ii */
static const prog_step PG_MBIRA[] = {{0, 3, {0, 4, 7}, 1u << 2, 2}, {5, 3, {0, 4, 7}, 0, 1}, {2, 3, {0, 3, 7}, 0, 1}};
/* 60 the Gnawa's one chord */
static const prog_step PG_GNAWA[] = {{0, 3, {0, 3, 7}, 1u << 5, 8}};
/* 61 soukous: I, IV, V, IV */
static const prog_step PG_SEBENE[] = {{0, 3, {0, 4, 7}, 0, 1}, {5, 3, {0, 4, 7}, 0, 1}, {7, 3, {0, 4, 7}, 0, 1}, {5, 3, {0, 4, 7}, 0, 1}};
/* 62 the kora's two chords in Lydian: I and II */
static const prog_step PG_KORA[] = {{0, 3, {0, 4, 7}, 1u << 11, 1}, {2, 3, {0, 4, 7}, 0, 1}};
/* 63 the lesnoto's minor: i, iv, V7 */
static const prog_step PG_LESNOTO[] = {{0, 3, {0, 3, 7}, 0, 2}, {5, 3, {0, 3, 7}, 0, 1}, {7, 4, {0, 4, 7, 10}, 0, 1}};
/* 64 the kopanitsa: i, the bright II7, i */
static const prog_step PG_KOPAN[] = {{0, 3, {0, 3, 7}, 0, 2}, {2, 4, {0, 4, 7, 10}, 0, 1}, {0, 3, {0, 3, 7}, 0, 1}};
/* 65 Hijaz: I, bII, I */
static const prog_step PG_HIJAZ[] = {{0, 3, {0, 4, 7}, 0, 2}, {1, 3, {0, 4, 7}, 0, 1}, {0, 3, {0, 4, 7}, 0, 1}};
/* 66 the raga's drone: one chord, the tonic and its fifth */
static const prog_step PG_RAGA[] = {{0, 3, {0, 4, 7}, 0, 8}};
/* 67 pelog: one, the gong's */
static const prog_step PG_PELOG[] = {{0, 3, {0, 3, 7}, 0, 8}};
/* 68 cumbia's minor: i, iv, V7 */
static const prog_step PG_CHICHA[] = {{0, 3, {0, 3, 7}, 0, 2}, {5, 3, {0, 3, 7}, 0, 1}, {7, 4, {0, 4, 7, 10}, 0, 1}};
/* (World II's own: the bridges and the second sections, 69 on) */
/* 69 Lagos' bridge: IV7, bVII, IV7, i7, two bars each */
static const prog_step PG_LAGOS_B[] = {{5, 4, {0, 4, 7, 10}, 0, 2}, {10, 3, {0, 4, 7}, 0, 2}, {5, 4, {0, 4, 7, 10}, 0, 2}, {0, 4, {0, 3, 7, 10}, 0, 2}};
/* 70 Addis' bridge: bVImaj7, i, V7 */
static const prog_step PG_ADDIS_B[] = {{8, 4, {0, 4, 7, 11}, 0, 2}, {0, 3, {0, 3, 7}, 0, 1}, {7, 4, {0, 4, 7, 10}, 0, 1}};
/* 71 the mbira's other cycle: IV, I, ii, I */
static const prog_step PG_MBIRA_B[] = {{5, 3, {0, 4, 7}, 0, 1}, {0, 3, {0, 4, 7}, 0, 1}, {2, 3, {0, 3, 7}, 0, 1}, {0, 3, {0, 4, 7}, 0, 1}};
/* 72 the lila's lift: bVII, i */
static const prog_step PG_GNAWA_B[] = {{10, 3, {0, 4, 7}, 0, 2}, {0, 3, {0, 3, 7}, 1u << 5, 2}};
/* 73 the rumba: I, IV, V7 */
static const prog_step PG_RUMBA[] = {{0, 3, {0, 4, 7}, 0, 2}, {5, 3, {0, 4, 7}, 0, 1}, {7, 4, {0, 4, 7, 10}, 0, 1}};
/* 74 the kora's turn: iii, II, I */
static const prog_step PG_KORA_B[] = {{4, 3, {0, 3, 7}, 0, 1}, {2, 3, {0, 4, 7}, 0, 1}, {0, 3, {0, 4, 7}, 1u << 11, 2}};
/* 75 the lesnoto's bridge: III, VII, i, V7 */
static const prog_step PG_LESNOTO_B[] = {{3, 3, {0, 4, 7}, 0, 1}, {10, 3, {0, 4, 7}, 0, 1}, {0, 3, {0, 3, 7}, 0, 1}, {7, 4, {0, 4, 7, 10}, 0, 1}};
/* 76 the kopanitsa's bridge: III, i, II7, i */
static const prog_step PG_KOPAN_B[] = {{3, 3, {0, 4, 7}, 0, 1}, {0, 3, {0, 3, 7}, 0, 1}, {2, 4, {0, 4, 7, 10}, 0, 1}, {0, 3, {0, 3, 7}, 0, 1}};
/* 77 Hijaz's bridge: iv, bVII, bII */
static const prog_step PG_HIJAZ_B[] = {{5, 3, {0, 3, 7}, 0, 2}, {10, 3, {0, 3, 7}, 0, 1}, {1, 3, {0, 4, 7}, 0, 1}};
/* 78 the cumbia's bridge: III, VII, i, V7 */
static const prog_step PG_CHICHA_B[] = {{3, 3, {0, 4, 7}, 0, 1}, {10, 3, {0, 4, 7}, 0, 1}, {0, 3, {0, 3, 7}, 0, 1}, {7, 4, {0, 4, 7, 10}, 0, 1}};
#ifdef GL_HOST_DESCENTS
#include "../../quadrants/ds_progs.h"
static const struct { const prog_step *s; uint8_t n; } PROGS[85] = {
#else
#define DS_PROGS
static const struct { const prog_step *s; uint8_t n; } PROGS[78] = {
#endif
	{PG_LIFT, 2}, {PG_RAIN, 11}, {PG_PINES, 5}, {PG_DOOM, 4}, {PG_CLICHE, 6}, {PG_WALL, 5}, {PG_BALLAD, 8}, {PG_CLICHE2, 10},
	{PG_ROYAL, 4}, {PG_MARUSA, 5}, {PG_TURN, 4}, {PG_VAMP, 2}, {PG_COAST, 4}, {PG_LETTER, 8}, {PG_FALL, 6}, {PG_CIRCLE, 7},
	{PG_TWOFIVE, 8}, {PG_TECHNO, 3}, {PG_DIMBALLAD, 8}, {PG_WALKDOWN, 4},
	{PG_SOPH, 4}, {PG_TRAVEL, 6}, {PG_WIST, 4}, {PG_INTER, 4}, {PG_JTTOX, 6}, {PG_RECIPE, 8}, {PG_PRE1, 4}, {PG_PRE2, 4},
	{PG_PRE3, 4}, {PG_BR1, 4}, {PG_BR2, 4}, {PG_MINV, 4}, {PG_MINC, 4}, {PG_MINP, 2}, {PG_HOME, 1}, {PG_HOMEM, 1},
	{PG_MINB, 4}, {PG_MINC2, 4}, {PG_DORC, 4}, {PG_DORP, 3}, {PG_DORB, 3}, {PG_KEYUP, 2},
	{PG_PIV1, 2}, {PG_PIV2, 2}, {PG_PIV3, 2}, {PG_PIV4, 2}, {PG_PIV5, 2}, {PG_PIV6, 2},
	{PG_LULLABY, 6}, {PG_PROFONDO, 4}, {PG_VERTIGO, 6}, {PG_BOSSA, 8}, {PG_FIFTIES, 4}, {PG_DOOWOP, 8}, {PG_LAMENT, 6}, {PG_BEAUTY, 9},
	{PG_LAGOS, 3}, {PG_ADDIS, 3}, {PG_MBIRA, 3}, {PG_GNAWA, 1}, {PG_SEBENE, 4}, {PG_KORA, 2}, {PG_LESNOTO, 3}, {PG_KOPAN, 3},
	{PG_HIJAZ, 3}, {PG_RAGA, 1}, {PG_PELOG, 1}, {PG_CHICHA, 3},
	{PG_LAGOS_B, 4}, {PG_ADDIS_B, 3}, {PG_MBIRA_B, 4}, {PG_GNAWA_B, 2}, {PG_RUMBA, 3}, {PG_KORA_B, 3}, {PG_LESNOTO_B, 4}, {PG_KOPAN_B, 4},
	{PG_HIJAZ_B, 3}, {PG_CHICHA_B, 4}, DS_PROGS};
static uint8_t ph_style = 1;                       /* the phrasing: 0 A (as first written), 1 B (after the listening notes) */
static uint8_t ph_piece;                           /* the noir piece playing (1..7, 138 on), for its manner */
void gl_phrase_style(int st) { ph_style = (uint8_t)st; }
static int prog_eff(void) { return prog_force ? prog_force : ph_style && prog_x == 5 ? 8 : prog_x; }
/* the noir pieces (138 on) and their progressions */
static const uint8_t PIECE_PROG[7] = {4, 1, 3, 2, 7, 6, 5};
static int prog_len(void) { return prog_x ? PROGS[prog_eff() - 1].n : 1; }
/* the step of the piece's progression playing now (-1: none) */
int gl_prog_step(void) { return prog_x ? (int)(prog_i % prog_len()) : -1; }
static int prog_bars_of(void) { return prog_x ? PROGS[prog_eff() - 1].s[prog_i % PROGS[prog_eff() - 1].n].bars : 4; }
static void prog_chord(void)
{
	const prog_step *st = &PROGS[prog_eff() - 1].s[prog_i % PROGS[prog_eff() - 1].n];
	const int r = (root_pc + st->root) % 12;
	chord_n = st->n;
	chord_mask = 0;
	for (int k = 0; k < chord_n; k++) {
		chord_pc[k] = (r + st->iv[k]) % 12;
		chord_mask |= (uint16_t)(1u << chord_pc[k]);
	}
	colour_mask = 0;
	for (int b = 0; b < 12; b++)
		if (st->col & (1u << b))
			colour_mask |= (uint16_t)(1u << ((r + b) % 12));
	/* the melody's notes: the scale, the chord's own and its colours in place of whatever sits a
	 * semitone from them */
	uint16_t m = scale_mask;
	const uint16_t keep = chord_mask | colour_mask;
	for (int pc = 0; pc < 12; pc++)
		if ((keep >> pc) & 1u) {
			m |= (uint16_t)(1u << pc);
			const int a = (pc + 1) % 12, b = (pc + 11) % 12;
			if (!((keep >> a) & 1u))
				m &= (uint16_t)~(1u << a);
			if (!((keep >> b) & 1u))
				m &= (uint16_t)~(1u << b);
		}
	mel_mask = m ? m : scale_mask;
	gl_chord_root = (uint8_t)chord_pc[0];
	chord_count++;
}
/* the progression's next chord: its root (a pitch class) */
static int prog_next_root(void)
{
	const int L = PROGS[prog_eff() - 1].n;
	return (root_pc + PROGS[prog_eff() - 1].s[(prog_i + 1) % L].root) % 12;
}

/* ================================================================ City Pop II: the song's form */
/* After the guide to city pop (yours): a song, not a loop; sophisticated parts played with a
 * relaxed attitude; every instrument a job, entrances and exits rather than blocks, space. An intro
 * that states the hook (the Rhodes and the lead first, the bass and drums in at its third bar, a
 * fill), verses kept low and intimate, a pre-chorus climbing on its own chords with the bass out for
 * half a bar before a pickup, choruses with the hook back (another ending each time), the hats
 * opened and the lead's phrase ends thrown into the echo, an interlude for the band, a bridge on
 * borrowed chords with the lead's runs and one bar of 2/4, a break for the drums and bass alone, the
 * last chorus lifted a step, an outro, and the last chord left ringing on the Rhodes. One stop: the
 * band hits the last bar's downbeat before a chorus and leaves the lead alone into it. And from the
 * noir side, the intention: the lead's arc set by the section, its long notes shaped (swelling,
 * sagging, leaning, fading after their peak), its vibrato late and only on the long ones, room made
 * for one another, the Rhodes answering ---- */
enum { F_INTRO, F_VERSE, F_PRE, F_CHORUS, F_INTER, F_BRIDGE, F_BREAK, F_OUTRO, F_RING,
       F_DRIFT, F_BUILD, F_PAUSE, F_STOPM, F_TALK, F_DRUMS,
       F_VAMP, F_BSOLO, F_DSOLO, F_CSOLO, F_ARP, F_O34, F_O54, F_O78, F_WASH,
       F_TRADE, F_RIT, F_DUB, F_KIME, F_KEY, F_FILT, F_UNI, F_CASC, F_DUB2, F_DUB3, F_DUB4, F_NK };   /* (D+: one drop, dub space, the echo throw) */
/* (C's: a drift, a build, a pause (no longer used); the moments' stop-time, talk, drums; the glue
 * after a moment: the half-time vamp, a bass solo, a drum solo, the comping voice's solo, an
 * arpeggio rising and falling, four bars of 3/4, 5/4 or 7/8, the echo and reverb washing in; the
 * lead and the comping voice trading phrases, the band slowing down, dub (stabs and backbeats thrown
 * into the echo), kime (the band hitting the hook's rhythm with the lead); the key changing up a
 * step, the band under the master filter's sweep, the unison line, the cascade (a descending arpeggio
 * over a drone, into the echo)) */
#define FL_HOOK 1u                                     /* the lead states the hook as it starts */
#define FL_FILL 2u                                     /* the drums fill into the next */
#define FL_DROP 4u                                     /* the bass out for its last half bar, then a pickup */
#define FL_STOP 8u                                     /* the band out after its last bar's downbeat */
#define FL_THROW 16u                                   /* the lead's phrase ends thrown into the echo */
#define FL_STAG 32u                                    /* the bass and drums in at its third bar */
#define FL_ODD 64u                                     /* its last bar cut to 2/4 */
#define FL_LIFT 128u                                   /* the lead a step higher still */
#define FL_EXIT 256u                                   /* (C) the drums leave with a fill into the reverb */
#define FL_HALFK 512u                                  /* (C) after a vamp: the Kit stays on in half time, softly */
#define FL_ACC 1024u                                   /* (C+) the arpeggio from slow to its own speed and back */
#define FL_DISS 2048u                                  /* (C+) a drift after the glue: brushes for two bars, dissolving */
#define FL_PIV 4096u                                   /* (D+'s shift presets) the pivot, played as dub space: its chords the pivot's */
typedef struct { uint8_t kind, bars, on; uint16_t fl; } f2_sec;  /* on: who plays (a bit each: Kit, bass, Rhodes, lead) */
static const f2_sec F2_SONG[13] = {
	{F_INTRO, 4, 15, FL_STAG | FL_HOOK | FL_FILL}, {F_VERSE, 8, 15, 0}, {F_PRE, 4, 15, FL_DROP | FL_FILL},
	{F_CHORUS, 8, 15, FL_HOOK | FL_THROW | FL_FILL}, {F_INTER, 4, 7, 0}, {F_VERSE, 8, 15, 0}, {F_PRE, 4, 15, FL_STOP},
	{F_CHORUS, 8, 15, FL_HOOK | FL_THROW | FL_FILL}, {F_BRIDGE, 8, 15, FL_FILL | FL_ODD}, {F_BREAK, 4, 3, FL_FILL},
	{F_CHORUS, 8, 15, FL_HOOK | FL_THROW | FL_LIFT | FL_FILL}, {F_OUTRO, 8, 15, FL_THROW}, {F_RING, 4, 12, 0}};
static const f2_sec F2_BALLAD[10] = {
	{F_INTRO, 4, 15, FL_STAG | FL_HOOK | FL_FILL}, {F_VERSE, 8, 15, 0}, {F_CHORUS, 8, 15, FL_HOOK | FL_THROW | FL_FILL},
	{F_INTER, 4, 7, 0}, {F_VERSE, 8, 15, 0}, {F_CHORUS, 8, 15, FL_HOOK | FL_THROW | FL_FILL}, {F_BRIDGE, 8, 15, FL_STOP},
	{F_CHORUS, 8, 15, FL_HOOK | FL_THROW | FL_LIFT | FL_FILL}, {F_OUTRO, 4, 15, FL_THROW}, {F_RING, 4, 12, 0}};
static const struct { const f2_sec *s; uint8_t n, loop; } F2_FORMS[2] = {{F2_SONG, 13, 5}, {F2_BALLAD, 10, 4}};   /* (after the last chord: the second verse again) */
/* each song: its form; the progressions of its intro, verse, pre-chorus (0: the verse's), chorus,
 * bridge and last chord; 1 its bass a fretless, 2 disco's octaves */
static const struct { uint8_t form, p[6], fl; } F2_SONGS[8] = {
	{0, {25, 26, 27, 25, 30, 35}, 0}, {0, {23, 22, 28, 23, 31, 35}, 0}, {1, {24, 21, 0, 24, 30, 35}, 1}, {0, {9, 11, 29, 9, 31, 35}, 0},
	{0, {33, 32, 34, 33, 31, 36}, 0}, {0, {13, 20, 27, 13, 30, 35}, 1}, {0, {39, 12, 40, 39, 41, 36}, 2}, {1, {38, 37, 0, 38, 31, 36}, 1}};
static const uint8_t F2_INT[F_NK] = {45, 50, 62, 88, 30, 95, 30, 40, 20, 16, 45, 10, 80, 58, 45, 30, 10, 10, 10, 10, 45, 45, 45, 18, 55, 25, 10, 75, 20, 50, 85, 10, 10, 10, 25};   /* the lead's arc, by section (a song's singer: present in the verses) */
static const uint8_t F2_INT_B[F_NK] = {32, 40, 50, 68, 20, 78, 20, 26, 14, 16, 45, 10, 80, 58, 45, 30, 10, 10, 10, 10, 45, 45, 45, 18, 55, 25, 10, 75, 20, 50, 85, 10, 10, 10, 25}; /* (B: sitting back, the noir's lower arc; C's drift, build, pause and moments) */
static const int8_t F2_REG[F_NK] = {0, -3, -1, 3, 0, 2, 0, 0, -2, -2, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -2, 0, 0, 0, 2, 0, 0, 1, 0, 0, 0, 0};          /* and its register */
static const uint8_t F2_GAIN[F_NK][4] = {                               /* each channel's gain, percent (Kit, bass, Rhodes, lead) */
	{85, 90, 95, 90}, {85, 90, 85, 85}, {92, 95, 92, 92}, {100, 100, 100, 100}, {90, 95, 95, 90},
	{95, 95, 95, 100}, {100, 100, 90, 90}, {85, 90, 95, 90}, {80, 80, 100, 95},
	{50, 62, 72, 78}, {60, 72, 80, 82}, {70, 70, 70, 70}, {100, 100, 100, 100}, {92, 95, 98, 100}, {100, 100, 92, 92},   /* (C: the drifts well under the moments) */
	{85, 92, 92, 80}, {62, 108, 58, 60}, {105, 58, 60, 60}, {68, 80, 105, 60}, {85, 85, 95, 60},   /* (the glue) */
	{95, 95, 95, 92}, {95, 95, 95, 92}, {95, 95, 95, 92}, {40, 62, 80, 72},
	{70, 85, 95, 95}, {85, 90, 90, 80}, {80, 85, 92, 60}, {100, 100, 100, 100},
	{95, 95, 95, 60}, {95, 95, 95, 92}, {70, 100, 95, 100}, {50, 85, 95, 60},
	{78, 85, 88, 60}, {70, 80, 85, 60}, {75, 85, 85, 70}};
/* ---- C: drifts and moments, the form drawn each play: a drift (the Prophet's chords, the bass's long
 * notes, the lead's few, all into the echo and a longer reverb, no drums, the tempo easing), a build
 * (brushes, the band climbing on the pre-chorus's chords, the bass's pickup), a moment of city pop
 * cool (the Kit and the comping voice swapped in, the groove: the hook's chorus, a conversation,
 * stop-time, or the drums' adventure, three of them in a new order each time), then the glue out of
 * it, drawn too (the band vamping on in half time, the Kit staying on softly through the drift and
 * build after it; a bass solo; a drum solo; the comping voice's solo; an arpeggio fading; four bars
 * of 3/4, 5/4 or 7/8; the echo and reverb washing in over the comping voice's held chords), the drums
 * leaving at its end with a fill into the reverb, and again; the last moment the hook lifted, glue
 * out of it (the vamp, if it hasn't been heard), an outro drift; the last chord. (The ballads two
 * moments and shorter drifts) ---- */
static f2_sec f2_cform[18];
static uint8_t f2_cn;
/* City Pop II's D+ shift presets: a song of the album (its city pop world) and a noir world it
 * crosses into, or starts in and crosses out of, at the glue before its third drift (a ballad's only
 * glue), played as two pivot chords that belong to both keys; the drift after it, D+'s, lets the old
 * players fade as the new ones arrive. The noir world: a key (semitones above the song's), Aeolian,
 * its progressions (intro, verse, pre-chorus, chorus, bridge, last chord: the noir side's), brushes,
 * the upright, an open Rhodes and a horn or a cello, the tempo near 70 bpm (72 to 86% of the song's), the echo and reverb deeper */
typedef struct { uint8_t song, dir, pivot, key, mode, p[6], lead, tf, trim; } f2_shift_t;   /* (trim: the noir players down, tenths of a dB, to the city side's level) */
static const f2_shift_t F2_SHIFT[6] = {
	{0, 0, 43, 9, 5, {1, 5, 34, 4, 8, 36}, GV_TRUMPET, 72, 20},   /* Neon Postcard, A major -> F# minor (relative minor) */
	{1, 0, 44, 0, 5, {1, 8, 34, 4, 6, 36}, GV_SAX, 72, 10},       /* Seaside Overpass, F major -> F minor (parallel minor) */
	{2, 0, 45, 9, 5, {1, 5, 0, 4, 8, 36}, GV_CELLO, 86, 5},      /* Umbrella Season, E-flat major -> C minor (secondary dominant) */
	{3, 0, 46, 0, 5, {1, 5, 34, 4, 6, 36}, GV_SAX, 80, 30},       /* Glass Elevator, D major -> D minor (diminished seventh) */
	{2, 1, 47, 9, 5, {1, 5, 0, 4, 8, 36}, GV_TRUMPET, 86, 10},    /* noir in C minor -> Umbrella Season, E-flat major (relative major) */
	{0, 1, 48, 0, 5, {1, 8, 34, 4, 6, 36}, GV_SAX, 72, 20}};      /* noir in A minor -> Neon Postcard, A major (parallel major) */
static uint8_t f2_shift;                               /* (the preset, 1..6; f2_wn, above: in its noir world now) */
static uint8_t f2_mv[2], f2_mchx, f2_epm0, f2_demo, f2_demov;   /* (f2_demo: C+'s example of one glue, its kind) */
void gl_cp2_demo(int kind, int variant) { f2_demo = (uint8_t)((unsigned)kind < F_NK ? kind : 0); f2_demov = (uint8_t)variant; }
int gl_cp2_key(void) { return cp2_key; }
void gl_cp2_shift(int preset) { f2_shift = (uint8_t)((unsigned)preset <= 6u ? preset : 0); }
int gl_cp2_world(void) { return f2_wn; }
/* (the shift presets: the city world as the recipe set it, kept to come back to; crossing to a world) */
static uint8_t f2_cv[4], f2_cchx;
static float f2_cp[4][GL_NCP], f2_mode0;
static void f2_world(int noir);
/* (C: the moments' Kit and comping voice, as the recipe set them) */
static float f2_mp[2][GL_NCP];
static int f2_glue(int k);
static int f2_moment(int k);
static int f2_dubk(int k);
static void f2_c_smooth(void);
static uint8_t f2_dswap, f2_dprop;                     /* (D+: this drift's brushes, its Prophet, have taken over) */
static void f2_c_join(const f2_sec *S, int k, int last, float u);
static void f2_d_shape(const f2_sec *S, float u);
static void f2_c_make(void)
{
	f2_epm0 = cp2_epm;
	for (int c = 0; c < 4; c++) {
		f2_cv[c] = Pb.voice[c];
		for (int k = 0; k < GL_NCP; k++)
			f2_cp[c][k] = Pb.ch[c][k];
	}
	f2_cchx = Pb.chx[0];
	f2_mode0 = Pb.g[GP_MODE];
	f2_wn = 0;
	cp2_tf = cp2_tft = 1.0f;
	cp2_wo = 0.0f;
	f2_mv[0] = Pb.voice[0];
	f2_mv[1] = Pb.voice[2];
	f2_mchx = Pb.chx[0];
	for (int k = 0; k < GL_NCP; k++) {
		f2_mp[0][k] = Pb.ch[0][k];
		f2_mp[1][k] = Pb.ch[2][k];
	}
	static const f2_sec MOM[4] = {{F_CHORUS, 8, 15, FL_HOOK | FL_THROW | FL_FILL | FL_EXIT}, {F_TALK, 8, 15, FL_FILL | FL_EXIT},
	                              {F_STOPM, 8, 15, FL_THROW | FL_EXIT}, {F_DRUMS, 8, 15, FL_FILL | FL_EXIT}};
	uint8_t ord[4] = {0, 1, 2, 3};
	for (int k = 3; k > 0; k--) {                      /* (the moments' order: drawn) */
		const int j = rndi(k + 1);
		const uint8_t t = ord[k];
		ord[k] = ord[j];
		ord[j] = t;
	}
	const int ballad = F2_SONGS[cp2_pc & 7u].form == 1;
	const int nm = ballad ? 2 : 3;
	if (ord[nm - 1] == 0) {                            /* (the hook's chorus not last: the lifted one follows it) */
		ord[nm - 1] = ord[nm];
		ord[nm] = 0;
	}
	static const uint8_t DR[3] = {8, 6, 6}, DRB[2] = {6, 4}, BU[3] = {4, 4, 4}, BUB[2] = {4, 2};
	static const f2_sec GLUE[18] = {{F_VAMP, 4, 15, FL_THROW}, {F_BSOLO, 4, 7, FL_FILL | FL_EXIT}, {F_DSOLO, 3, 3, FL_EXIT},
	                                {F_CSOLO, 4, 7, FL_FILL | FL_EXIT}, {F_ARP, 3, 7, FL_EXIT}, {F_O34, 5, 15, FL_THROW | FL_FILL | FL_EXIT},
	                                {F_WASH, 2, 15, FL_THROW}, {F_TRADE, 4, 15, FL_THROW | FL_FILL | FL_EXIT}, {F_RIT, 2, 15, FL_THROW | FL_EXIT},
	                                {F_DUB, 3, 7, 0}, {F_KIME, 2, 15, FL_HOOK | FL_THROW | FL_EXIT}, {F_KEY, 2, 7, FL_EXIT},
	                                {F_FILT, 4, 15, FL_THROW | FL_FILL | FL_EXIT}, {F_UNI, 4, 15, FL_HOOK | FL_THROW | FL_FILL | FL_EXIT},
	                                {F_CASC, 3, 6, FL_THROW}, {F_DUB2, 4, 7, 0}, {F_DUB3, 4, 7, 0}, {F_DUB4, 3, 15, FL_THROW}};
	if (cp2_glue && f2_demo) {
		/* C+'s example of one glue: a moment (the hook's chorus), the glue, a drift, the last chord */
		int g = 0;
		const int kk = f2_demo >= F_O34 && f2_demo <= F_O78 ? F_O34 : f2_demo;
		while (g < 17 && GLUE[g].kind != kk)
			g++;
		f2_sec G = GLUE[g];
		G.kind = (uint8_t)f2_demo;
		if (G.kind == F_ARP && f2_demov)
			G.fl |= FL_ACC;
		const int vamp = G.kind == F_VAMP;
		f2_cform[0] = (f2_sec){F_CHORUS, 4, 15, (uint16_t)(FL_HOOK | FL_THROW | FL_FILL | (G.kind == F_WASH || G.kind == F_CASC ? FL_EXIT : 0))};
		f2_cform[1] = G;
		f2_cform[2] = (f2_sec){F_DRIFT, 4, (uint8_t)(vamp ? 15 : 14), (uint16_t)(FL_THROW | (vamp ? FL_HALFK : 0))};
		f2_cform[3] = (f2_sec){F_RING, 2, 12, 0};
		f2_cn = 4;
		f2_c_smooth();
		return;
	}
	if (!cp2_glue) {
		/* C as first made: a bar's pause between the moments */
		int n = 0;
		for (int m = 0; m < nm; m++) {
			f2_cform[n++] = (f2_sec){F_DRIFT, ballad ? DRB[m] : DR[m], 14, FL_THROW};
			f2_cform[n++] = (f2_sec){F_BUILD, ballad ? BUB[m] : BU[m], 15, FL_DROP | FL_FILL};
			f2_cform[n++] = MOM[ord[m]];
			if (m + 1 < nm)
				f2_cform[n++] = (f2_sec){F_PAUSE, 1, 0, 0};
		}
		f2_cform[n - 1].fl &= (uint16_t)~FL_EXIT;
		f2_cform[n++] = (f2_sec){F_CHORUS, 8, 15, FL_HOOK | FL_THROW | FL_LIFT | FL_FILL | FL_EXIT};
		f2_cform[n++] = (f2_sec){F_DRIFT, ballad ? 6 : 8, 14, FL_THROW};
		f2_cform[n++] = (f2_sec){F_RING, 4, 12, 0};
		f2_cn = (uint8_t)n;
		return;
	}
	/* C+: the glue, drawn, none twice; no drum solo straight after the drums' moment */
	/* (D+: no unison; the three more dubs) */
	uint8_t gl[17] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}, used[18] = {0};
	if (cp2_dplus) {
		gl[13] = 17;                                   /* (the unison's place: the echo throw) */
	}
	for (int k = cp2_dplus ? 16 : 14; k > 0; k--) {
		const int j = rndi(k + 1);
		const uint8_t t = gl[k];
		gl[k] = gl[j];
		gl[j] = t;
	}
	const uint8_t odd = (uint8_t)(F_O34 + rndi(3));    /* (the odd glue's meter: 3/4, 5/4 or 7/8) */
	int n = 0, gi = 0, halfk = 0;
	for (int m = 0; m < nm; m++) {
		const uint16_t hk = halfk ? FL_HALFK : 0;
		f2_cform[n++] = (f2_sec){F_DRIFT, (uint8_t)(2 * (ballad ? DRB[m] : DR[m])), (uint8_t)(halfk ? 15 : 14), (uint16_t)(FL_THROW | hk)};   /* (C+: the drifts twice as long) */
		f2_cform[n++] = (f2_sec){F_BUILD, ballad ? BUB[m] : BU[m], 15, (uint16_t)(FL_DROP | FL_FILL | hk)};
		halfk = 0;
		f2_cform[n++] = MOM[ord[m]];
		if (m + 1 < nm) {
			int g = gl[gi];
			if (g == 2 && MOM[ord[m]].kind == F_DRUMS) {   /* (a drum solo after the drums' moment: the next instead) */
				gl[gi] = gl[gi + 1];
				gl[gi + 1] = (uint8_t)g;
				g = gl[gi];
			}
			gi++;
			used[g] = 1;
			f2_sec G = GLUE[g];
			if (cp2_dplus && f2_dubk(G.kind) && rnd() < 0.5f)
				G.bars++;                              /* (D+: a dub's space a bar longer, now and then) */
			if (G.kind == F_O34)
				G.kind = odd;
			if (G.kind == F_ARP && rnd() < 0.5f)
				G.fl |= FL_ACC;                        /* (half the time the arpeggio speeds up, then slows) */
			if (G.kind != F_WASH && G.kind != F_CASC)
				f2_cform[n - 1].fl &= (uint16_t)~FL_EXIT;  /* (the drums stay on into the glue) */
			halfk = G.kind == F_VAMP;
			f2_cform[n++] = G;
		}
	}
	f2_cform[n - 1].fl &= (uint16_t)~FL_EXIT;          /* (the last moment runs on into the lift) */
	f2_cform[n++] = (f2_sec){F_CHORUS, 8, 15, FL_HOOK | FL_THROW | FL_LIFT | FL_FILL | FL_EXIT};
	/* out of the lift: the vamp (the band vamping out, the Kit on softly in half time into the outro
	 * drift), the wash or the arpeggio, one not yet heard, drawn */
	static const uint8_t OUT[3] = {0, 6, 4};
	uint8_t oc[3];
	int on = 0;
	for (int k = 0; k < 3; k++)
		if (!used[OUT[k]])
			oc[on++] = OUT[k];
	const int og = on ? oc[rndi(on)] : 0;
	if (og != 6)
		f2_cform[n - 1].fl &= (uint16_t)~FL_EXIT;
	f2_cform[n] = GLUE[og];
	if (og == 4 && rnd() < 0.5f)
		f2_cform[n].fl |= FL_ACC;
	n++;
	f2_cform[n++] = (f2_sec){F_DRIFT, (uint8_t)(ballad ? 12 : 16), (uint8_t)(og == 0 ? 15 : 14), (uint16_t)(FL_THROW | (og == 0 ? FL_HALFK : 0))};
	f2_cform[n++] = (f2_sec){F_RING, 4, 12, 0};
	f2_cn = (uint8_t)n;
	if (f2_shift && cp2_dplus) {
		/* the shift presets cross slowly: the glue before the third drift (a ballad's only glue) kept as
		 * a teaser in the old key (a dub space a wash, a key change a filter sweep), then the pivot, four
		 * bars of dub space on the pivot's two chords (two bars each), then the drift in the new world.
		 * A song's first glue now and then a dub (one time in three: the steppers, one drop or the echo
 * throw, on top of the dubs drawn among the rest); any other key change a
		 * filter sweep (only the pivot crosses); a noir start in its world now */
		int seen = 0, want = ballad ? 1 : 2;
		for (int s = 0; s + 2 < n; s++) {
			if (f2_glue(f2_cform[s].kind) && f2_cform[s + 1].kind == F_DRIFT && f2_cform[s + 2].kind == F_BUILD) {
				if (++seen == want && n < 18) {
					if (f2_cform[s].kind == F_DUB3)
						f2_cform[s] = GLUE[6];
					else if (f2_cform[s].kind == F_KEY || f2_cform[s].kind == F_UNI)
						f2_cform[s] = GLUE[12];
					for (int j = n; j > s + 1; j--)
						f2_cform[j] = f2_cform[j - 1];
					f2_cform[s + 1] = (f2_sec){F_DUB3, 4, 7, FL_PIV};
					n++;
					s++;
					continue;
				}
				if (seen == 1 && !ballad && !f2_dubk(f2_cform[s].kind) && rnd() < 0.35f) {
					static const uint8_t DUBS[3] = {9, 15, 17};
					f2_cform[s] = GLUE[DUBS[rndi(3)]];
					continue;
				}
			}
			if (f2_cform[s].kind == F_KEY)
				f2_cform[s] = (f2_sec){F_FILT, 4, 15, FL_THROW};
		}
		f2_cn = (uint8_t)n;
		if (F2_SHIFT[(f2_shift - 1) % 6].dir) {
			f2_world(1);
			cp2_tf = cp2_tft;
		}
	}
	f2_c_smooth();
}
/* C: how often a call is answered: every one in the conversation, most in the other moments and the
 * builds, now and then in a drift (the drifts are for the space) */
static float f2_c_answer(void)
{
	const int k = cp2_kind;
	return k == F_UNI ? 0.0f : k == F_TALK || k == F_TRADE ? 1.0f : k == F_CHORUS || k == F_STOPM || k == F_DRUMS ? 0.8f : k == F_BUILD ? 0.6f : 0.3f;
}
/* C: the drifts' and the moments' voices on the Kit's and the comping channel: brushes and the
 * Prophet, the Kit and the recipe's own */
static void f2_swap(int c, int voice, const float *p, uint8_t chx)
{
#ifdef GL_HOST_CROSS
	if (!xc_on)                                        /* (a host's old band may have the same voice, set up another way) */
#endif
	if (P.voice[c] == voice)
		return;
	P.voice[c] = Pb.voice[c] = (uint8_t)voice;
	for (int k = 0; k < GL_NCP; k++)
		P.ch[c][k] = Pb.ch[c][k] = p[k];
	P.chx[c] = Pb.chx[c] = chx;
}
static int f2_glue(int k) { return k >= F_VAMP && k <= F_DUB4; }
static int f2_dubk(int k) { return k == F_DUB || (k >= F_DUB2 && k <= F_DUB4); }
static int f2_moment(int k) { return k == F_CHORUS || k == F_TALK || k == F_STOPM || k == F_DRUMS; }
/* the shift presets: crossing to the noir world, or back to the city */
static void f2_world(int noir)
{
	static const float BRM[GL_NCP] = {0.5f, 0.3f, 0.55f, 0.5f, 0.0f, 0.25f, 0.52f, 0.5f, 0.56f},
	                   UPN[GL_NCP] = {0.3f, 0.3f, 0.85f, 0.5f, 0.0f, 0.18f, 0.5f, 0.1f, 1.0f},
	                   RHN[GL_NCP] = {0.35f, 0.35f, 0.8f, 0.5f, 0.15f, 0.45f, 0.58f, 0.35f, 0.58f},
	                   TRN[GL_NCP] = {0.45f, 0.3f, 0.75f, 0.5f, 0.35f, 0.55f, 0.45f, 0.7f, 0.78f},
	                   SXN[GL_NCP] = {0.45f, 0.3f, 0.75f, 0.5f, 0.3f, 0.5f, 0.42f, 0.55f, 0.76f},
	                   CEN[GL_NCP] = {0.4f, 0.3f, 0.8f, 0.5f, 0.3f, 0.5f, 0.55f, 0.3f, 0.73f};
	const f2_shift_t *X = &F2_SHIFT[(f2_shift - 1) % 6];
	f2_wn = (uint8_t)noir;
	cp2_key = noir ? X->key : 0;
	P.g[GP_MODE] = Pb.g[GP_MODE] = noir ? (float)X->mode / (float)(GL_NMODES - 1) : f2_mode0;
	harmony_update();
	if (noir) {
#ifdef GL_HOST_CROSS
		const float up_ = xc_on ? XC_UP : 1.0f;
#else
		const float up_ = 1.0f;
#endif
		const float tr = up_ * fexp2(-0.00830482f * (float)X->trim);   /* (a level's square is its gain) */
		const float *ld = X->lead == GV_TRUMPET ? TRN : X->lead == GV_CELLO ? CEN : SXN;
		float up[GL_NCP], le[GL_NCP];
		f2_mv[0] = GV_BRUSH;
		f2_mv[1] = GV_RHODES;
		f2_mchx = 0;
		for (int k = 0; k < GL_NCP; k++) {
			f2_mp[0][k] = BRM[k];
			f2_mp[1][k] = RHN[k];
			up[k] = UPN[k];
			le[k] = ld[k];
		}
		f2_mp[0][CP_LEVEL] *= up_;
		f2_mp[1][CP_LEVEL] *= tr;
		up[CP_LEVEL] *= tr;
		le[CP_LEVEL] *= tr;
		f2_swap(1, GV_UPRIGHT, up, 0);
		f2_swap(3, X->lead, le, 0);
	} else {
		f2_mv[0] = f2_cv[0];
		f2_mv[1] = f2_cv[2];
		f2_mchx = f2_cchx;
		for (int k = 0; k < GL_NCP; k++) {
			f2_mp[0][k] = f2_cp[0][k];
			f2_mp[1][k] = f2_cp[2][k];
		}
		f2_swap(1, f2_cv[1], f2_cp[1], 0);
		f2_swap(3, f2_cv[3], f2_cp[3], 0);
	}
	cp2_tft = noir ? 0.01f * (float)X->tf : 1.0f;     /* (glided to; a start sets it at once) */
	cp2_wo = noir ? 0.12f : 0.0f;
	cp2_spd = 1;
}
/* C+'s joins, smoothed: no fills or drum exits into or out of the glue (the drums ease down instead),
 * no fill out of a moment into the glue; a drift after the glue keeps brushes for its first two bars,
 * dissolving (unless the vamp's Kit stays on) */
static void f2_c_smooth(void)
{
	for (int s = 0; s < f2_cn; s++) {
		f2_sec *S = &f2_cform[s];
		const int nx = s + 1 < f2_cn ? f2_cform[s + 1].kind : -1;
		if (f2_glue(S->kind))
			S->fl &= (uint16_t)~(FL_EXIT | FL_FILL);
		if (f2_moment(S->kind)) {
			S->fl &= (uint16_t)~FL_EXIT;
			if (f2_glue(nx))
				S->fl &= (uint16_t)~FL_FILL;
		}
		if (S->kind == F_DRIFT && s > 0 && f2_glue(f2_cform[s - 1].kind) && !(S->fl & FL_HALFK)) {
			S->fl |= FL_DISS;
			S->on = 15;
		}
	}
}
/* C: who plays a section: the moments and the glue the Kit (in half time in the vamp, the solos and
 * after a vamp) and the comping voice (the wash too, its chords held); the drifts and builds the
 * brushes and the Prophet. Set on the section's downbeat, and a sixteenth before it so the new voice
 * is there for the downbeat (a voice change fades out and in over 30 ms) */
static void f2_c_voices(const f2_sec *S, int mask)
{
	static const float BRP[GL_NCP] = {0.35f, 0.3f, 0.55f, 0.5f, 0.0f, 0.3f, 0.52f, 0.45f, 0.52f},
	                   PRP[GL_NCP] = {0.35f, 0.3f, 0.62f, 0.5f, 0.2f, 0.55f, 0.4f, 0.3f, 0.58f};
	const int k = S->kind;
	const int stay = cp2_dplus && k == F_DRIFT && S != f2_cform;   /* (D+: the drift keeps the last section's players a while; not the song's opening) */
	const int kit = f2_moment(k) || (f2_glue(k) && k != F_WASH) || (S->fl & FL_HALFK) || (stay && !f2_dswap && P.voice[0] == GV_KIT),
	          comp = f2_moment(k) || f2_glue(k) || (stay && !f2_dprop && P.voice[2] != GV_PROPHET);
#ifdef GL_HOST_CROSS
	if (xc_on) {
		float q[GL_NCP];
		if ((mask & 1) && !kit && P.voice[0] != GV_BRUSH) {
			memcpy(q, BRP, sizeof q);
			q[CP_LEVEL] *= XC_UP;
			f2_swap(0, GV_BRUSH, q, 0);
		} else if ((mask & 1) && kit)
			f2_swap(0, f2_mv[0], f2_mp[0], f2_mchx);
		if ((mask & 2) && !comp && P.voice[2] != GV_PROPHET) {
			memcpy(q, PRP, sizeof q);
			q[CP_LEVEL] *= XC_UP;
			f2_swap(2, GV_PROPHET, q, 0);
		} else if ((mask & 2) && comp)
			f2_swap(2, f2_mv[1], f2_mp[1], 0);
		return;
	}
#endif
	if (mask & 1)
		f2_swap(0, kit ? f2_mv[0] : GV_BRUSH, kit ? f2_mp[0] : BRP, kit ? f2_mchx : 0);
	if (mask & 2)
		f2_swap(2, comp ? f2_mv[1] : GV_PROPHET, comp ? f2_mp[1] : PRP, 0);
	if ((mask & 1) && P.voice[0] == GV_KIT)
		P.chx[0] = ((!cp2_glue && (k == F_VAMP || k == F_BSOLO || k == F_CSOLO || k == F_TRADE || k == F_UNI)) || (S->fl & FL_HALFK)) ? 16 : f2_mchx;   /* (C+: the glue's half time from its second bar) */   /* (half time: the downtempo groove) */
}
static int f2_comp_glue(chan *c, int s16, int lo, int hi, float beat);
static uint8_t f2_s, f2_bar, f2_started, f2_stop, f2_dub, f2_kmask_n, f2_keyed, f2_kfill, f2_filt;
static uint16_t f2_kmask;                              /* (C+'s kime: the hook's onsets, sixteenths) */
static int8_t f2_hk_rh[6], f2_hk_ct[6];
static uint8_t f2_hk_n, f2_hk_pk, f2_hk_go, f2_newline;   /* (f2_newline: a section without the hook: the lead's own line) */
/* C+'s key change: up a whole step, once (on the pivot's pushed chord, or the next section's downbeat) */
static void f2_key_bump(void)
{
	if (f2_keyed)
		return;
	f2_keyed = 1;
	if (f2_shift && cp2_dplus) {
		f2_world(!f2_wn);                              /* (a shift preset: across to the other world) */
		return;
	}
	cp2_key = (cp2_key + 2) % 12;
	harmony_update();
}
static int f2_pop(uint32_t m)
{
	int n = 0;
	for (; m; m &= m - 1u)
		n++;
	return n;
}
static uint16_t f2_kime_mask(void);
/* kime: a hit at s16? and which instrument is loudest on it (0 the Kit, 1 the bass, 2 the comping voice) */
static int f2_kime_hit(int s16, int *e)
{
	const uint16_t m = f2_kime_mask();
	*e = (f2_pop(m & ((1u << s16) - 1u)) + f2_bar) % 3;
	return (m >> s16) & 1;
}
static uint16_t f2_kime_mask(void)
{
	if (f2_kmask_n != f2_hk_n) {
		uint16_t m = 0;
		int t = 0;
		for (int j = 0; j < f2_hk_n && t < 32; j++) {
			m |= (uint16_t)(1u << (t >> 1));
			t += f2_hk_rh[j];
		}
		f2_kmask = (uint16_t)(m | 0x0001u);
		f2_kmask_n = f2_hk_n;
	}
	return f2_kmask;
}
static const f2_sec *f2_form(void) { return cp2_c ? f2_cform : F2_FORMS[F2_SONGS[cp2_pc & 7u].form].s; }
static int f2_n(void) { return cp2_c ? f2_cn : F2_FORMS[F2_SONGS[cp2_pc & 7u].form].n; }
#ifdef GL_HOST_CROSS
static const uint8_t XC_NEXT[4] = {1, 2, 2, 3};        /* (the host's form: the dub, the drift, then the band round and round; back up) */
#endif
static int f2_next(void) {
#ifdef GL_HOST_CROSS
	if (xc_on)
		return XC_NEXT[f2_s & 3u];
#endif
	return f2_s + 1 < f2_n() ? f2_s + 1 : cp2_c ? 0 : F2_FORMS[F2_SONGS[cp2_pc & 7u].form].loop; }
static int f2_prog_of(int kind)
{
	const uint8_t *p = f2_shift && cp2_dplus && f2_wn ? F2_SHIFT[(f2_shift - 1) % 6].p : F2_SONGS[cp2_pc & 7u].p;
	switch (kind) {
	case F_INTRO: return p[0];
	case F_PRE: case F_BUILD: case F_STOPM: return p[2] ? p[2] : p[1];
	case F_CHORUS: case F_OUTRO: return p[3];
	case F_BRIDGE: case F_DRUMS: return p[4];
	case F_RING: return p[5];
	case F_KEY: return f2_shift && cp2_dplus ? F2_SHIFT[(f2_shift - 1) % 6].pivot : 42;   /* (the pivot into the key a step up; a shift preset's pivot) */
	case F_PAUSE: case F_VAMP: case F_BSOLO: case F_DSOLO: case F_CSOLO: case F_ARP: case F_O34: case F_O54: case F_O78: case F_WASH:
	case F_TRADE: case F_RIT: case F_DUB: case F_KIME: case F_FILT: case F_UNI: case F_CASC: case F_DUB2: case F_DUB3: case F_DUB4:
		return 0;                                  /* (the chords as they were: the moment's, vamped on) */
	default: return p[1];
	}
}
int gl_cp2_section(void) { return cp2_on ? (int)f2_s : -1; }
int gl_cp2_nsec(void) { return cp2_on && f2_started ? f2_n() : 0; }
int gl_cp2_kind(int s) { return cp2_on && f2_started && (unsigned)s < (unsigned)f2_n() ? ((f2_form()[s].fl & FL_PIV) ? F_KEY : (int)f2_form()[s].kind) : -1; }   /* (a shift preset's dub pivot reported as the key change it is) */
/* a section's chords (a shift preset's dub pivot its pivot's), and whether it crosses to another key */
static int f2_prog_sec(const f2_sec *S) { return (S->fl & FL_PIV) && f2_shift && cp2_dplus ? F2_SHIFT[(f2_shift - 1) % 6].pivot : f2_prog_of(S->kind); }
static int f2_crosses(const f2_sec *S) { return S->kind == F_KEY || (S->fl & FL_PIV); }
int gl_cp2_bars(int s) { return cp2_on && f2_started && (unsigned)s < (unsigned)f2_n() ? (int)f2_form()[s].bars : 0; }
static void f2_reset(void)
{
	f2_s = f2_bar = f2_started = f2_stop = f2_hk_go = f2_kmask_n = f2_keyed = f2_filt = f2_wn = 0;
	cp2_key = 0;
	cp2_v0 = 255;
	cp2_m0 = 0;
	cp2_bin = 1.0f;
	cp2_sdl = cp2_srv = cp2_ex0 = -1.0f;
	cp2_sn = 0;
	cp2_kind = 0;
	cp2_tf = cp2_tft = 1.0f;
	cp2_wo = 0.0f;
	cp2_hook = cp2_fill = cp2_drop = cp2_open = cp2_crash = cp2_throw = 0;
	for (int c = 0; c < GL_NCH; c++) {
		cp2_mute[c] = 0;
		cp2_g[c] = cp2_gt[c] = 1.0f;
		cp2_thr[c] = 0.0f;
	}
	cp2_reg = 0;
	cp2_p = 0.4f;
}
/* the hook: a rhythm and a shape of the piece's own (from its dice), kept for the track */
static void f2_hook_make(void)
{
	f2_kmask_n = 0;
	static const int8_t HK[6][6] = {{6, 6, 4, 16, 0}, {4, 2, 2, 24, 0}, {3, 1, 4, 24, 0}, {6, 2, 8, 16, 0}, {2, 2, 4, 24, 0}, {4, 4, 8, 16, 0}};
	const int8_t *r = HK[rndi(6)];
	int n = 0;
	while (n < 5 && r[n]) {
		f2_hk_rh[n] = r[n];
		n++;
	}
	f2_hk_n = (uint8_t)n;
	const int shape = rndi(4);
	f2_hk_ct[0] = 0;
	for (int k = 1; k < n; k++)
		f2_hk_ct[k] = (int8_t)(shape == 0 ? (k == n - 1 ? 2 : 1) :   /* a question: up, ending a step higher */
		                       shape == 1 ? (k == 1 ? 2 : -1) :      /* an arch */
		                       shape == 2 ? ((k & 1) ? 1 : -1) :     /* a turn */
		                       (k == 1 ? 0 : k == 2 ? 2 : -1));     /* a note again, then up and down */
	int pre = 0, k = 0;
	while (k < n - 1 && r[k] < 12)
		pre += r[k++];
	f2_hk_pk = (uint8_t)(k > 0 && pre <= 16 && !(pre & 1) ? pre / 2 : 0);   /* (a pickup of up to half a bar) */
}
static void f2_quiet(int c)
{
	chan *ch = &CH[c];
	for (int i = 0; i < NV; i++)
		if (sounding(&ch->v[i]) && !ch->v[i].mnote && ch->v[i].hold > 0.4f)
			ch->v[i].hold = 0.4f;                       /* (leaving: let go over a moment, not cut) */
}
static void f2_wake(int c)
{
	chan *ch = &CH[c];
	ch->lpos[0] = 0;                                   /* (the lead: a phrase afresh; the bass: a new line) */
	ch->lpos[1] = (uint8_t)(c == 3 ? 255 : 0);
	ch->lpos[2] = 0;
	ch->arp_dir = 0;
	ch->hq_n = ch->hq_i = 0;
	ch->echo_at = 0.0f;
	ch->seen_chord = chord_count - 1u;                 /* (the Rhodes: the chord struck as it comes in) */
}
/* each bar: the section's last bar readies its fill, the bass's drop, the next section's hook, the
 * 2/4, the stop; the lead's arc moves toward the section's */
static void f2_bar_flags(void)
{
	const f2_sec *F = f2_form(), *S = &F[f2_s];
	const int last = f2_bar + 1 >= S->bars;
	cp2_fill = (uint8_t)(last && (S->fl & FL_FILL));
	cp2_drop = (uint8_t)(last && (S->fl & FL_DROP));
	f2_stop = (uint8_t)(last && (S->fl & FL_STOP));
	d_odd = (uint8_t)(last && (S->fl & FL_ODD) && !cp2_b ? 5 : 0);   /* (B: no 2/4; the tempo gives instead) */
	if (last && (F[f2_next()].fl & FL_HOOK))
		cp2_hook = 1;
	cp2_p += (0.01f * (float)(cp2_b && !cp2_c ? F2_INT_B : F2_INT)[S->kind] + 0.08f * (rnd() - 0.5f) - cp2_p) * 0.5f;   /* (C: the moments sung out, A's arc) */
	/* B: the tempo giving a little into the bridge's last bar and through the outro's last two */
	cp2_tkt = cp2_b && ((last && S->kind == F_BRIDGE) || (S->kind == F_OUTRO && f2_bar + 2 >= S->bars)) ? 0.9f : 1.0f;
	if (cp2_c) {
		/* C: the drifts and the pause slower and wet, the build climbing out of them (its gains rising
		 * bar by bar, its wetness falling), the moments dry and on the beat; the last drift easing to
		 * the end */
		const int k = S->kind;
		const float u = (float)f2_bar / (float)S->bars;   /* (how far through the section) */
		cp2_tkt = k == F_PAUSE ? 0.86f : k == F_DRIFT ? (f2_s + 2 >= f2_n() && f2_bar + 2 >= S->bars ? 0.88f : 0.93f) : k == F_RING || k == F_WASH ? 0.9f :
		          k == F_RIT ? (f2_bar ? 0.66f : 0.82f) : k == F_CASC ? 0.95f : 1.0f;   /* (the ritardando: slowing a quarter, then the drift picks up) */
		cp2_wett = k == F_DRIFT || k == F_PAUSE || k == F_RING ? 1.0f : k == F_BUILD ? 0.6f - 0.5f * u :
		           k == F_WASH || k == F_DUB || k == F_DUB2 ? 1.8f : k == F_DUB3 ? 2.4f : k == F_DUB4 ? 2.1f : k == F_CASC ? 1.6f : k == F_VAMP ? 0.15f + 0.6f * u : k == F_ARP ? 0.2f + 0.8f * u :
		           k == F_UNI ? 0.15f : f2_glue(k) ? 0.2f + 0.3f * u : 0.0f;
		if (k == F_BUILD)
			for (int c = 0; c < GL_NCH; c++)   /* (C+: rising nearer the moment's level by its last bar) */
				cp2_gt[c] = 0.01f * (float)F2_GAIN[F_BUILD][c] * (cp2_glue ? 0.75f + 0.35f * (float)(f2_bar + 1) / (float)S->bars : 0.8f + 0.25f * (float)(f2_bar + 1) / (float)S->bars);
		if (f2_glue(k) && k != F_WASH)
			for (int c = 0; c < GL_NCH; c++) {
				/* the glue easing out: the vamp bar by bar, the arpeggio to half, the others in their last bar */
				const float e = k == F_VAMP ? 1.0f - 0.08f * (float)f2_bar : k == F_ARP ? (f2_bar == 0 ? 0.75f : f2_bar == 1 ? 1.0f : cp2_glue ? 0.7f : 0.55f) :
				                k == F_RIT ? (f2_bar ? 0.8f : 0.95f) : k == F_KIME ? 1.0f : last ? (cp2_glue ? 0.9f : 0.75f) : 1.0f;   /* (the arpeggio up and back down) */
				cp2_gt[c] = 0.01f * (float)F2_GAIN[k][c] * e;
			}
		if (S->fl & FL_HALFK)
			cp2_gt[0] = (k == F_BUILD ? 0.55f + 0.25f * u : 0.45f);   /* (after a vamp: the Kit on softly, rising in the build) */
		w_act[0] = k == F_BUILD ? 0.7f + 0.6f * u : k == F_DRUMS ? 1.3f : k == F_DSOLO ? 1.6f : k == F_VAMP || k == F_UNI ? 0.8f : (S->fl & FL_HALFK) ? 0.6f : 1.0f;
		w_act[1] = k == F_DRIFT ? 0.35f : k == F_BSOLO ? 1.6f : 1.0f;   /* (the upright, in a drift: few notes; its solo many) */
		if (k == F_DSOLO)
			cp2_fill = (uint8_t)!(cp2_glue && last);   /* (the drum solo: a fill every bar; C+'s last bar easing down instead) */
		if (k == F_UNI && f2_bar == 1)
			cp2_hook = 1;                              /* (the unison: the hook again at its third bar) */
		if (cp2_glue)
			f2_c_join(S, k, last, u);
		if (cp2_dplus && k == F_BSOLO) {
			/* D+'s bass solo, under the band rather than over it: in softly (its first bar under half
			 * C+'s level, then about two thirds), the drums and the comping voice holding up beside it */
			if (!(last && f2_form()[f2_next()].kind == F_DRIFT))
				cp2_gt[1] = f2_bar == 0 ? 0.45f : f2_bar == 1 ? 0.6f : 0.68f;
			cp2_gt[0] = cp2_gt[0] > 0.78f ? cp2_gt[0] : 0.78f;
			cp2_gt[2] = cp2_gt[2] > 0.74f ? cp2_gt[2] : 0.74f;
		}
		if (cp2_glue) {
			/* dub: the Kit's backbeats and the comping voice's stabs thrown into the echo (the cascade its
			 * arpeggio) */
			const float ex = f2_dubk(k) || k == F_CASC ? 1.0f : -1.0f;
			for (int c = 0; c < 3; c += 2)
				if (ex > 0.0f || f2_dub)
					P.ch[c][CP_ECHO] = ex > 0.0f ? (k == F_DUB && f2_bar == 0 ? 0.6f : 0.95f) : Pb.ch[c][CP_ECHO];
			f2_dub = (uint8_t)(f2_dubk(k) || k == F_CASC);
			if (cp2_dplus && f2_bar == 0) {
				/* D+'s dubs, each its echo time (the tape sliding to it): the steppers a dotted eighth,
				 * one drop a quarter, dub space a half, the throw a bar; back to the song's after */
				const uint8_t want = k == F_DUB2 ? 7 : k == F_DUB3 ? 1 : k == F_DUB4 ? 3 : Pb.space[GL_SP_ECHO];
				if (P.space[GL_SP_ECHO] != want) {
					P.space[GL_SP_ECHO] = want;
					cp2_spd = 1;
				}
				/* and the echo's feedback let up for them (the album holds it at 0.75 of the usual): fuller
				 * for the steppers and one drop, longer still for the space and the throw */
				if (cp2_ex0 < 0.0f)
					cp2_ex0 = echo_x;
				const float ewant = k == F_DUB || k == F_DUB2 ? 1.0f : k == F_DUB3 || k == F_DUB4 ? 1.08f : cp2_ex0;
				if (echo_x != ewant) {
					echo_x = ewant;
					cp2_spd = 1;
				}
			}
		}
		if (k >= F_O34 && k <= F_O78 && (!cp2_glue || (f2_bar >= 1 && !last))) {   /* (C+: a bar of 4/4 either side) */
			d_odd = (uint8_t)(k == F_O34 ? 2 : k == F_O54 ? 3 : 1);   /* (the clock's odd bars: 3/4, 5/4, 7/8) */
			d_rep = 0;
		}
	}
}
/* C+'s joins, bar by bar. Into the glue: the moment's last bar resolving (the lead's arc lower, its
 * phrase end thrown, the echo blooming, the Kit and the comping voice easing, the Kit fading if the
 * glue has none); the glue's first bar the lead tapering (a glue without it lets it go after that bar),
 * half time from the glue's second bar. Out of it: the glue's last bar easing (the Kit down, the tails
 * blooming into the reverb, the bass easing to the drift's level); the drift's first two bars brushes,
 * dissolving, the bass and the lead swelling in (a lead that sat out the glue back from its second bar,
 * not on its first beat). Into a moment: the build rising nearer the moment's level, the lead's arc
 * rising with it, the Kit sliding in on its last two beats */
static void f2_c_join(const f2_sec *S, int k, int last, float u)
{
	const int nx = f2_form()[f2_next()].kind;
	if (f2_moment(k)) {
		const float e = 1.0f;                          /* (the build has risen to it) */
		for (int c = 0; c < GL_NCH; c++)
			cp2_gt[c] = 0.01f * (float)F2_GAIN[k][c] * e;
		if (last && f2_glue(nx)) {
			cp2_throw = 1;
			cp2_wett = 0.35f;
			cp2_p += (0.45f - cp2_p) * 0.6f;
			cp2_gt[0] *= nx == F_WASH || nx == F_CASC ? 0.55f : 0.88f;
			cp2_gt[2] *= 0.88f;
		}
	}
	if (f2_glue(k)) {
		if (f2_bar == 0 && k != F_WASH)
			for (int c = 0; c < 3; c++)
				cp2_gt[c] = 0.5f * (1.0f + cp2_gt[c]);   /* (its first bar halfway from the moment's levels to its own) */
		if (!((S->on >> 3) & 1u)) {
			if (f2_bar == 0) {
				cp2_gt[3] = 0.4f;                      /* (the lead tapering, its phrase end thrown) */
				cp2_throw = 1;
			} else if (!cp2_mute[3]) {
				cp2_mute[3] = 1;
				f2_quiet(3);
			}
		}
		if ((k == F_VAMP || k == F_BSOLO || k == F_CSOLO || k == F_TRADE || k == F_UNI) && CH[0].voice == GV_KIT && !(S->fl & FL_HALFK))
			P.chx[0] = f2_bar ? 16 : f2_mchx;          /* (half time from the second bar) */
		if (last && nx == F_DRIFT) {
			cp2_gt[0] = cp2_gt[0] < 0.6f ? cp2_gt[0] : 0.6f;   /* (out: the Kit easing down, the tails blooming) */
			w_act[0] = 0.75f;
			cp2_gt[1] = 0.006f * (float)F2_GAIN[F_DRIFT][1];   /* (the bass easing to the drift's first level, so its first note there is soft) */
			cp2_gt[2] *= 0.92f;
			cp2_wett = cp2_wett > 0.9f ? cp2_wett : 0.9f;
		}
	}
	if (k == F_DRIFT && f2_s > 0 && f2_glue(f2_form()[f2_s - 1].kind)) {
		const float e = f2_bar == 0 ? 0.6f : f2_bar == 1 ? 0.8f : 1.0f;   /* (a drift after the glue: the bass and the lead swelling in) */
		cp2_gt[1] = 0.01f * (float)F2_GAIN[F_DRIFT][1] * e;
		cp2_gt[3] = 0.01f * (float)F2_GAIN[F_DRIFT][3] * e;
		if (!((f2_form()[f2_s - 1].on >> 3) & 1u)) {
			/* the lead out through the glue: back from the drift's second bar, not with a phrase on its
			 * first beat */
			if (f2_bar == 0)
				cp2_mute[3] = 1;
			else if (f2_bar == 1 && cp2_mute[3]) {
				cp2_mute[3] = 0;
				f2_wake(3);
			}
		}
	}
	if (cp2_dplus && k == F_DRIFT) {
		f2_d_shape(S, u);
		return;
	}
	if (S->fl & FL_DISS) {
		if (f2_bar < 2) {
			cp2_gt[0] = f2_bar ? 0.18f : 0.35f;        /* (the brushes dissolving) */
			w_act[0] = f2_bar ? 0.4f : 0.5f;
		} else if (!cp2_mute[0]) {
			cp2_mute[0] = 1;
			f2_quiet(0);
		}
	}
	if (k == F_BUILD)
		cp2_p += ((0.25f + 0.45f * u) - cp2_p) * 0.6f;  /* (the lead's arc rising into the moment) */
}
/* D+: a drift in three parts, by where it is in its bars. Its first half lets the last section go:
 * the drums (brushes after the glue) dissolving across all of it, the echo and reverb high, the
 * Prophet swelling to its level as the tails die away, the bass and the lead coming in softly. Its
 * third quarter is the drift itself. Its last quarter begins the build (when one follows): the brushes
 * back from nothing, the bass starting the build's rhythms softly, the lead's arc rising, the echo and
 * reverb drawing back, the tempo easing up toward the build's */
static void f2_d_shape(const f2_sec *S, float u)
{
	const int after = f2_s > 0 && f2_glue(f2_form()[f2_s - 1].kind);   /* (after the glue: its drums to dissolve) */
#ifdef GL_HOST_CROSS
	const int pre = xc_on || f2_form()[f2_next()].kind == F_BUILD;   /* (the host's band comes in there: no build before it) */
#else
	const int pre = f2_form()[f2_next()].kind == F_BUILD;
#endif
	const float bu = (float)(f2_bar + 1) / (float)S->bars;   /* (where this bar ends) */
	if (u < 0.5f) {
		/* the last section's players fading, vamping on over the drift's chords: its Kit in half time
		 * (fading across the half, never to nothing before its middle) and its comping voice (fading
		 * over the first quarter, when the Prophet takes the channel, swelling in slowly) */
		const float a = u / 0.5f;
		if (S != f2_cform)
			cp2_kind = F_VAMP;                         /* (the vamp's patterns, for the fading players) */
		if (!f2_dprop && u >= 0.25f && S != f2_cform) {
			f2_dprop = 1;
			f2_c_voices(S, 2);
		}
		if (P.voice[0] == GV_KIT || after) {
			if (cp2_mute[0]) {
				cp2_mute[0] = 0;
				f2_wake(0);
			}
			if (P.voice[0] == GV_KIT)
				P.chx[0] = 16;
			cp2_gt[0] = (P.voice[0] == GV_KIT ? 0.55f : 0.4f) * (1.0f - 0.8f * bu / 0.5f);
			w_act[0] = 0.65f - 0.3f * a;
		}
		cp2_gt[2] = P.voice[2] != GV_PROPHET ? 0.75f * (1.0f - 0.5f * bu / 0.25f) : 0.01f * (float)F2_GAIN[F_DRIFT][2];
		cp2_gt[1] = 0.01f * (float)F2_GAIN[F_DRIFT][1] * (0.9f + 0.1f * a);
		cp2_gt[3] = 0.01f * (float)F2_GAIN[F_DRIFT][3] * (0.7f + 0.3f * a);
		cp2_wett = 1.25f - 0.25f * a;
		cp2_p += (0.12f - cp2_p) * 0.5f;
		if (f2_bar == 0 && f2_s > 0 && f2_glue(f2_form()[f2_s - 1].kind) && !((f2_form()[f2_s - 1].on >> 3) & 1u))
			cp2_mute[3] = 1;                           /* (a lead that sat out the glue: back from the second bar) */
		else if (cp2_mute[3] && f2_bar >= 1) {
			cp2_mute[3] = 0;
			f2_wake(3);
		}
		return;
	}
	cp2_kind = F_DRIFT;
	if (!f2_dswap) {
		/* the middle: the Kit leaves (brushes ready, silent), the drift is the drift's */
		f2_dswap = f2_dprop = 1;
		if (!cp2_mute[0]) {
			cp2_mute[0] = 1;
			f2_quiet(0);
		}
		f2_c_voices(S, 3);
		cp2_gt[2] = 0.01f * (float)F2_GAIN[F_DRIFT][2];
	}
	if (u < 0.75f || !pre) {
		if (!cp2_mute[0]) {                            /* the drift itself */
			cp2_mute[0] = 1;
			f2_quiet(0);
		}
		cp2_wett = 1.0f;
		if (cp2_mute[3]) {
			cp2_mute[3] = 0;
			f2_wake(3);
		}
	} else {
		const float b = (u - 0.75f) / 0.25f;           /* 0 .. 1 through the last quarter: the build beginning */
		if (cp2_mute[0]) {
			cp2_mute[0] = 0;
			f2_wake(0);
		}
		cp2_gt[0] = 0.1f + 0.35f * b;                  /* (the brushes back from nothing, rising to the build's) */
		w_act[0] = 0.4f + 0.3f * b;
		w_act[1] = 0.35f + 0.45f * b;
		cp2_gt[1] = 0.01f * (float)F2_GAIN[F_DRIFT][1] * (1.0f + 0.1f * b);
		cp2_wett = 1.0f - 0.35f * b;
		cp2_tkt = 0.93f + 0.06f * b;
		cp2_p += ((0.18f + 0.15f * b) - cp2_p) * 0.6f;
	}
}
static void f2_enter(int s)
{
	const f2_sec *S = &f2_form()[s];
	if (s == 0 && f2_shift && cp2_dplus && f2_wn != F2_SHIFT[(f2_shift - 1) % 6].dir)
	{
		f2_world(F2_SHIFT[(f2_shift - 1) % 6].dir);    /* (a shift preset round again: from the world it starts in) */
		cp2_tf = cp2_tft;
	}
	if (cp2_glue) {
		if (s > 0 && f2_crosses(&f2_form()[s - 1]) && !f2_keyed) {
			f2_key_bump();                             /* C+: out of the key change, the new key */
			prog_x = 0;
		}
		if (f2_crosses(S))
			f2_keyed = 0;
		if ((S->fl & FL_PIV) && f2_shift && cp2_dplus) {
			const float to = f2_wn ? 1.0f : 0.01f * (float)F2_SHIFT[(f2_shift - 1) % 6].tf;
			cp2_tft = 0.5f * (cp2_tf + to);            /* (the pivot: the tempo starting toward the new world's) */
		}
		if (S->kind != F_DRIFT)
			f2_dswap = f2_dprop = 0;
		if (S->kind == F_KIME)
			f2_kfill = (uint8_t)(rnd() < 0.5f);        /* (kime's gaps: 0 a drone, 1 an arpeggio) */
		if (f2_filt && S->kind != F_FILT) {
			f2_filt = 0;
			filt_tgt = P.g[GP_FILTER];                 /* (the filter sweep over) */
		}
	}
	f2_s = (uint8_t)s;
	f2_bar = 0;
	cp2_kind = S->kind;
	const int px = f2_prog_sec(S);
	if (px && px != prog_x) {                          /* the section's chords (unless pushed in already) */
		prog_x = (uint8_t)px;
		prog_i = prog_bars = 0;
		chord_pending = 0;
		chord_build();
	}
	for (int c = 0; c < GL_NCH; c++) {
		const uint8_t was = cp2_mute[c];
		cp2_mute[c] = (uint8_t)(!((S->on >> c) & 1u) || ((S->fl & FL_STAG) && c < 2));
		if (cp2_glue && f2_glue(S->kind) && c == 3)
			cp2_mute[c] = was;                         /* (C+: the lead tapers through the glue's first bar) */
		if (cp2_mute[c] && !was && !(cp2_glue && f2_glue(S->kind) && c == 2))
			f2_quiet(c);                               /* (C+: a comping voice leaving into the glue left to ring) */
		else if (!cp2_mute[c] && was)
			f2_wake(c);
		cp2_gt[c] = 0.01f * (float)F2_GAIN[S->kind][c];
	}
	cp2_reg = (int8_t)(F2_REG[S->kind] + ((S->fl & FL_LIFT) ? 2 : 0));
	f2_newline = (uint8_t)!(S->fl & FL_HOOK);
	cp2_throw = (uint8_t)((S->fl & FL_THROW) != 0);
	cp2_open = cp2_crash = (uint8_t)(S->kind == F_CHORUS || S->kind == F_BRIDGE);
	if (cp2_c) {
		/* C: the drifts' voices (brushes, the Prophet) or the moments' and the glue's (the Kit, the
		 * comping voice); the muted e-piano let ring for its solo and the wash */
		const int k = S->kind;
		f2_c_voices(S, 3);
		cp2_adv = (uint8_t)(k == F_DRUMS || k == F_DSOLO);
		cp2_open = (uint8_t)(k == F_CHORUS);
		cp2_crash = (uint8_t)(cp2_glue ? k == F_CHORUS : f2_moment(k));   /* (C+: a crash only for the hook's chorus) */
		cp2_epm = (uint8_t)(f2_epm0 && k != F_CSOLO && k != F_WASH && !f2_wn);   /* (the noir world's Rhodes open) */
	} else if (cp2_b) {
		/* B: the Kit's verses in half time (its downtempo groove), back to its own in the pre-chorus,
		 * chorus and bridge; its adventure in the bridge and the break; the brushes busier there */
		const int busy = S->kind == F_BRIDGE || S->kind == F_BREAK;
		cp2_adv = (uint8_t)busy;
		if (CH[0].voice == GV_KIT)
			P.chx[0] = (S->kind == F_VERSE || S->kind == F_INTER || S->kind == F_INTRO || S->kind == F_OUTRO) ? 16 : Pb.chx[0];
		w_act[0] = CH[0].voice == GV_BRUSH && busy ? 1.6f : 1.0f;
		cp2_open = (uint8_t)(S->kind == F_CHORUS);
	}
	f2_bar_flags();
}
#ifdef GL_HOST_CROSS
/* ---- City to Noir under a host's clock (glag_engine.h) ---- */
/* The form: preset 1's pivot and the drift after it, as f2_c_make and f2_c_smooth write them, then a moment, the
 * conversation, round and round; and the way back, preset 5's pivot. The old band has no bass: none in the dub */
static const f2_sec XC_FORM[4] = {
	{F_DUB3, 4, 5, FL_PIV}, {F_DRIFT, 12, 15, FL_THROW | FL_DISS}, {F_TALK, 8, 15, FL_FILL}, {F_DUB3, 4, 7, FL_PIV}};
static uint8_t xc_want, xc_there, xc_ps, xc_epc;       /* (xc_there: the crossing is over; what the host had) */
static float xc_room = 1.0f, xc_echo, xc_tk0;
/* does the next bar line begin another section than the form's own next? */
static int xc_turns(void)
{
	return f2_s == 3 ? f2_bar + 1 >= f2_cform[3].bars : xc_want >= GL_CROSS_UP || (f2_s == 2 && xc_want == GL_CROSS_DRIFT);
}
/* the lead sits out until the drift is over, and where the host wants none */
static void xc_lead(void)
{
	const int sings = f2_s == 2 && (xc_want == GL_CROSS_NOIR || (xc_want == GL_CROSS_STAY && !cp2_mute[3]));
	if (!sings && !cp2_mute[3]) {
		cp2_mute[3] = 1;
		f2_quiet(3);
	} else if (sings && cp2_mute[3]) {
		cp2_mute[3] = 0;
		f2_wake(3);
	}
	if (xc_there && f2_form()[f2_s].kind == F_DRIFT)
		cp2_tkt = 1.0f;                                /* (there: the tempo stays where the noir's is) */
}
/* a bar line */
static void xc_bar(void)
{
	xc_ring = 0;                                       /* (the host's last notes have had their bar) */
	if (xc_want == GL_CROSS_UP && f2_s != 3) {
		/* back up: the pivot seen from the noir key, whichever key it is in; whoever is playing plays it */
		f2_shift = 5;
		cp2_key = F2_SHIFT[4].key;
		P.g[GP_MODE] = Pb.g[GP_MODE] = (float)F2_SHIFT[4].mode / (float)(GL_NMODES - 1);
		harmony_update();
		chord_pending = 0;
		if (P.voice[0] == GV_KIT)
			f2_mv[0] = GV_KIT;
		f2_cform[3].on = P.voice[0] == GV_KIT && !f2_wn ? 5 : 7;
		xc_tk0 = cp2_tk;
		prog_x = 0;
		f2_enter(3);
	} else if (xc_want == GL_CROSS_STAY) {
		f2_bar = (uint8_t)(f2_bar + (f2_bar + 1 < f2_cform[f2_s].bars));
		f2_bar_flags();
	} else if (f2_s == 2 && xc_want == GL_CROSS_DRIFT) {
		xc_there = 1;
		f2_enter(1);
	} else if (f2_s == 1 && f2_bar == 8 && xc_want == GL_CROSS_DRIFT) {
		xc_there = 1;                                  /* (the drift itself, its third quarter, again) */
		f2_bar = 6;
		f2_bar_flags();
	} else if (++f2_bar >= f2_cform[f2_s].bars) {
		const int settled = f2_s == 1;
		xc_there |= settled;
		f2_enter(f2_next());
		if (settled && (prog_i || chord_pending)) {    /* (its moment from the first of its chords, as after the build) */
			prog_i = prog_bars = 0;
			chord_pending = 0;
			chord_build();
		}
	} else
		f2_bar_flags();
	xc_lead();
}
/* back up, the tempo is the host's again as the pivot ends */
static void xc_tempo(float dt)
{
	if (f2_s != 3)
		return;
	const float u = (float)(f2_bar * 16 + (int)((step_n - 1u) & 15u) + 1) * (1.0f / 64.0f);
	cp2_tf = cp2_tft = 1.0f;
	cp2_tk += (xc_tk0 + (1.0f - xc_tk0) * u - cp2_tk) * (1.0f - dcoef(0.3f, dt));
}
/* the host's patch: only for the channels it has, and its echo and reverb amounts */
static void xc_take(const gl_patch *q)
{
	for (int c = 0; c < GL_NCH; c++)
		if (!((xc_own >> c) & 1u)) {
			P.voice[c] = Pb.voice[c] = q->voice[c];
			P.chx[c] = Pb.chx[c] = q->chx[c];
			for (int k = 0; k < GL_NCP; k++)
				P.ch[c][k] = Pb.ch[c][k] = q->ch[c][k];
		}
	Pb.g[GP_DELAY] = q->g[GP_DELAY];
	Pb.g[GP_REVERB] = q->g[GP_REVERB];
}
/* after it: what it added to the echo and the reverb goes as it came */
static void xc_tail(float dt)
{
	if (cp2_wet <= 0.0f && cp2_wo <= 0.0f)
		return;
	if (dt > 0.0f) {
		const float k = dcoef(5.0f, dt);
		cp2_wet = cp2_wet > 0.01f ? cp2_wet * k : 0.0f;
		cp2_wo = cp2_wo > 0.001f ? cp2_wo * k : 0.0f;
		return;
	}
	P.g[GP_REVERB] = clampf(Pb.g[GP_REVERB] + 0.2f * cp2_wet + cp2_wo, 0.0f, 1.0f);
	P.g[GP_DELAY] = clampf(Pb.g[GP_DELAY] + 0.22f * cp2_wet + 0.5f * cp2_wo, 0.0f, 1.0f);
}
#endif
/* each step of the clock (after the chords' own) */
static void cp2_tick(void)
{
	const int s16 = (int)(step_n & 15u);
	if (!f2_started) {
		f2_started = 1;
		f2_hook_make();
#ifdef GL_HOST_CROSS
		if (!xc_on)
#endif
		if (cp2_c)
			f2_c_make();
		f2_enter(0);
		cp2_hook = (uint8_t)((f2_form()[0].fl & FL_HOOK) != 0);
		return;
	}
#ifdef GL_HOST_CROSS
	if (xc_on && s16 == 15 && xc_want == GL_CROSS_UP && f2_s != 3 && P.voice[2] == GV_PROPHET)
		f2_c_voices(&f2_cform[3], 2);              /* (the Rhodes ready for the bar line) */
	if (xc_on && s16 == 0)
		xc_bar();
	else
#endif
	if (s16 == 0) {
		const f2_sec *S = &f2_form()[f2_s];
		if (++f2_bar >= S->bars)
			f2_enter(f2_next());
		else {
			if ((S->fl & FL_STAG) && f2_bar == 2)
				for (int c = 0; c < 2; c++)
					if (cp2_mute[c] && ((S->on >> c) & 1u)) {
						cp2_mute[c] = 0;                   /* the intro's third bar: the bass and drums in */
						f2_wake(c);
					}
			f2_bar_flags();
		}
	} else if (f2_stop && s16 == 2) {
		f2_stop = 0;
		for (int c = 0; c < 3; c++)                        /* the stop: the band out after the downbeat */
			if (!cp2_mute[c]) {
				cp2_mute[c] = 1;
				f2_quiet(c);
			}
	}
	if (cp2_c) {
		const f2_sec *S = &f2_form()[f2_s];
		if ((S->fl & FL_EXIT) && f2_bar + 1 >= S->bars && s16 == (d_odd == 2 ? 7 : 11) && CH[0].voice == GV_KIT)
			w_exit[0] = 1;                                 /* the drums leave: a fill thrown into the reverb (in 3/4 a beat sooner) */
		/* the bar's last sixteenth (as the odd meters cut it): the next section's voices, so its
		 * downbeat has them */
		const int lastsix = d_odd == 2 ? 11 : (d_odd == 1 || d_odd == 4) ? 13 : 15;
		if (cp2_glue && f2_bar + 1 >= S->bars && s16 == lastsix && (d_odd != 3 || d_rep))
			f2_c_voices(&f2_form()[f2_next()], 3);
		/* glue into a drift: the Prophet in halfway through its last bar, swelling under the tails
		 * (not under the arpeggio or the solo, which play to the end) */
		if (f2_glue(S->kind) && S->kind != F_ARP && S->kind != F_CSOLO && S->kind != F_KIME && S->kind != F_UNI && f2_bar + 1 >= S->bars &&
		    s16 == (d_odd == 2 ? 4 : 8) && !d_rep && f2_form()[f2_next()].kind == F_DRIFT)
			f2_c_voices(&f2_form()[f2_next()], 2);
		if (cp2_glue && S->kind == F_BUILD && f2_bar + 1 >= S->bars && s16 == 8 && f2_moment(f2_form()[f2_next()].kind))
			f2_c_voices(&f2_form()[f2_next()], 1);       /* C+: the Kit sliding in on the build's last two beats */
		if (S->kind == F_DUB && f2_bar >= 1) {
			/* dub: the Kit only on the backbeats (the and of 4 in its last bar), thrown into the echo */
			const int hit = s16 == 4 || s16 == 12 || (s16 == 14 && f2_bar + 1 >= S->bars);
			cp2_mute[0] = (uint8_t)!hit;
		}
		if ((S->kind == F_DUB2 || S->kind == F_DUB3 || S->kind == F_DUB4) && f2_bar >= 1) {
			/* D+'s dubs from their second bar: one drop the Kit on 3 alone; dub space a kick every other
			 * bar's downbeat; the throw a snare on 4 */
			const int hit = S->kind == F_DUB2 ? s16 == 8 : S->kind == F_DUB3 ? s16 == 0 && !(f2_bar & 1) : s16 == 12;
			cp2_mute[0] = (uint8_t)!hit;
		}
		if (S->kind == F_KIME) {
			/* kime: the band on the hook's onsets with the lead, the loudest of them turning hit by hit
			 * (the Kit, the bass, the comping voice); the Kit on its own hits and the bar's first. The
			 * bass and the comping voice choose for themselves (a drone or an arpeggio between) */
			int e;
			const int hit = f2_kime_hit(s16, &e);
			cp2_mute[0] = (uint8_t)!(hit && (e == 0 || !(f2_kime_mask() & ((1u << s16) - 1u))));
			cp2_mute[1] = cp2_mute[2] = 0;
		}
		if (S->kind == F_FILT) {
			/* the filter sweep: the whole band under the master low-pass, down to ~650 Hz halfway, back */
			const float pos = ((float)(f2_bar * 16 + s16) + 0.5f) / (float)(S->bars * 16);
			filt_tgt = 0.5f - 0.3f * sin_u((uint32_t)(pos * 2147483648.0f));
			f2_filt = 1;
		}
		if (S->kind == F_ARP && (S->fl & FL_ACC)) {
			/* the arpeggio from slow to its own speed and back: from about four fifths of the tempo up to
			 * the tempo halfway, then slowing back down into the drift, never faster than the song */
			const float pos = (float)(f2_bar * 16 + s16) / (float)(S->bars * 16);
			cp2_tkt = pos < 0.5f ? 0.8f + 0.2f * pos / 0.5f : 1.0f - 0.2f * (pos - 0.5f) / 0.5f;
		}
		if (S->kind == F_STOPM) {
			/* stop-time: the band on 1 and the and of 2 (the and of 3 every other bar), the lead
			 * alone between */
			const int hit = s16 == 0 || s16 == 6 || (s16 == 10 && (f2_bar & 1));
			for (int c = 0; c < 3; c++)
				cp2_mute[c] = (uint8_t)!hit;
		}
	}
}
/* a chord change due at the next bar: 2 into the next section's chords, 1 the progression's own */
static int f2_push_due(void)
{
	const f2_sec *F = f2_form(), *S = &F[f2_s];
#ifdef GL_HOST_CROSS
	if (xc_on && xc_turns())
		return 0;                                  /* (the next bar line is the host's) */
	if (xc_on && f2_s == 1 && f2_bar + 1 >= S->bars)
		return 2;
#endif
	if (f2_bar + 1 >= S->bars) {
		const int np = f2_prog_sec(&F[f2_next()]);
		if (np && np != prog_x)
			return 2;
	}
	return prog_bars + 1 >= prog_bars_of() ? 1 : 0;
}
static void f2_switch_early(void)
{
	if (cp2_glue && f2_crosses(&f2_form()[f2_s]))
		f2_key_bump();                                 /* (the pushed chord already in the new key) */
	prog_x = (uint8_t)f2_prog_sec(&f2_form()[f2_next()]);
	prog_i = prog_bars = 0;
	chord_pending = 0;
	chord_build();
}
static int f2_next_root(void)
{
	const f2_sec *F = f2_form(), *S = &F[f2_s];
	if (f2_bar + 1 >= S->bars) {
		const int np = f2_prog_sec(&F[f2_next()]);
		if (np && np != prog_x)
			return (root_pc + PROGS[np - 1].s[0].root) % 12;
	}
	return prog_next_root();
}

/* ================================================================ the phrase */
/* Under a progression the melodic voices (Trumpet, Sax, Cello, Vibes) sing in phrases, as the
 * ballad players do: a motif of three to five notes leaning into a long tone (the chord's third,
 * seventh, fifth or a colour); the motif again, fitted to the chord it now meets; an answer
 * stepping down to rest on the root or the fifth; a breath of a bar or more; the motif again, and
 * after two or three times a new one. Each part starts on or just after the bar and a little
 * behind the beat (20 to 80 ms). Only the middle of each instrument: nothing shrill.
 * In the channel's loop memory: loop[0] the motif's rhythm (half-beats; [6] how many), loop[1]
 * its contour (steps through the melody's notes), loop[2] this part's notes ([6] how many, [7]
 * the statement's first), loop[3] their onsets in sixteenths ([6..11] their lengths); lpos[0] the
 * part (0 resting, 1 statement, 2 again, 3 answer), lpos[1] sixteenths into it (255: waiting for
 * the bar), lpos[2] the next note, lpos[3] times stated; arp_dir bars of rest; arp_i the lag in
 * sixteenths after the bar */
static const int8_t PH_RHY[6][6] = {
	{1, 1, 2, 6, 0}, {2, 2, 8, 0}, {1, 1, 1, 1, 8, 0}, {3, 1, 8, 0}, {2, 1, 1, 2, 6, 0}, {4, 2, 8, 0}};
static const int8_t PH_VRHY[3][6] = {{2, 2, 2, 6, 0}, {1, 1, 1, 1, 8, 0}, {3, 1, 4, 8, 0}};
static const int8_t PH_ANS[3][6] = {{2, 2, 8, 0}, {1, 1, 2, 8, 0}, {3, 1, 2, 8, 0}};
static void ph_range(int voice, int base, int *lo, int *hi)
{
	int l, h, home;
	switch (voice) {
	case GV_TRUMPET: l = 53; h = 69; break;            /* F3 to A4 */
	case GV_SAX: l = 46; h = 65; break;                /* B-flat 2 to F4: a tenor's middle */
	case GV_CELLO: l = 40; h = 60; break;              /* E2 to C4 */
	case GV_CHOIR: l = 60; h = 77; break;              /* (the giallo's soprano, the girl groups' lead: C4 to F5) */
	case GV_MBOX: l = 67; h = 86; break;               /* (the lullaby's music box: G4 to D6) */
	default: l = 53; h = 74; break;                    /* the vibes: F3 to D5 */
	}
	home = HOME[voice];
	int off = base - home;                             /* REGISTER: down, never up */
	off = off > 0 ? 0 : off;
	/* and never under the instrument's own floor (a tenor's low A-flat, a trumpet's E, a cello's C) */
	const int floor_ = voice == GV_TRUMPET ? 52 : voice == GV_SAX ? 44 : voice == GV_CELLO ? 36 : voice == GV_CHOIR ? 55 : voice == GV_MBOX ? 60 : 53;
	*lo = l + off < floor_ ? floor_ : l + off;
	*hi = h + off < *lo + 12 ? *lo + 12 : h + off;
	if (cp2_on) {                                      /* (City Pop II: the section's register) */
		*lo += cp2_reg;
		*hi += cp2_reg;
	}
}
static int mel_step(int note, int k, uint16_t set)
{
	if (!set)
		set = scale_mask;
	const int d = k > 0 ? 1 : -1;
	for (int n = k > 0 ? k : -k; n > 0 && note > 12 && note < 115;) {
		note += d;
		if ((set >> (note % 12)) & 1u)
			n--;
	}
	return note;
}
static int nearest_in(int note, uint16_t set, int lo, int hi)
{
	for (int d = 0; d < 12; d++) {
		if (note - d >= lo && ((set >> ((note - d) % 12)) & 1u))
			return note - d;
		if (note + d <= hi && ((set >> ((note + d) % 12)) & 1u))
			return note + d;
	}
	return note < lo ? lo : note > hi ? hi : note;
}
static void ph_new(chan *c, int vib)
{
	int8_t *rh = c->loop[0], *ct = c->loop[1];
	const int8_t *r = vib ? PH_VRHY[rndi(3)] : PH_RHY[rndi(6)];
	int n = 0;
	while (n < 6 && r[n]) {
		rh[n] = r[n];
		n++;
	}
	rh[6] = (int8_t)n;
	/* its shape: an arch (a leap up, then stepping down into the long tone), a sigh (stepping
	 * down), or a turn (up, down, and down again into the tone); the vibes go up the chord */
	const int shape = rndi(3);
	ct[0] = 0;
	for (int k = 1; k < n; k++) {
		if (vib)
			ct[k] = 1;
		else if (shape == 0)
			ct[k] = (int8_t)(k == 1 ? 3 + rndi(2) : -1);
		else if (shape == 1)
			ct[k] = -1;
		else
			ct[k] = (int8_t)((k & 1) ? 1 : -1 - (k == n - 1));
	}
}
static void ph_fit(chan *c, int part, int lo, int hi, int vib)
{
	int8_t *rh = c->loop[0], *ct = c->loop[1], *nt = c->loop[2], *on = c->loop[3];
	const uint16_t set = vib ? (uint16_t)(chord_mask | colour_mask) : mel_mask;
	const int center = (lo + hi) / 2;
	int8_t dur[6], stp[6];
	int n = 0;
	if (part == 3) {                                   /* the answer: down to the root or the fifth */
		const int8_t *r = PH_ANS[rndi(3)];
		while (n < 5 && r[n]) {
			dur[n] = r[n];
			stp[n] = (int8_t)(n ? -1 : 0);
			n++;
		}
	} else {
		n = rh[6] > 0 ? rh[6] : 1;
		for (int k = 0; k < n; k++) {
			dur[k] = rh[k];
			stp[k] = ct[k];
		}
	}
	int start;
	if (part == 1)
		start = center - 3 + rndi(5);
	else if (part == 2)
		start = nt[7] > 0 ? nt[7] : center;                /* the same height, on the chord it meets */
	else
		start = (c->last_note > 0 ? c->last_note : center) + 2;
	int tmp[6];
	tmp[0] = nearest_in(start, chord_mask, lo, hi);
	for (int k = 1; k < n; k++)
		tmp[k] = mel_step(tmp[k - 1], stp[k], set);
	/* the long tone: one of the chord's beautiful notes (the answer: its root or fifth) */
	const uint16_t beauty = (uint16_t)((1u << chord_pc[1]) | (1u << chord_pc[2 % chord_n]) |
	                                   (chord_n > 3 ? (1u << chord_pc[3]) : 0u) | colour_mask);
	const uint16_t rest = (uint16_t)((1u << chord_pc[0]) | (1u << chord_pc[2 % chord_n]));
	if (part == 3) {                                   /* the answer settles: down to its rest, never up */
		int x = tmp[n - 1];
		while (x > tmp[n - 1] - 12 && !((rest >> (x % 12)) & 1u))
			x--;
		tmp[n - 1] = x;
	} else
		tmp[n - 1] = nearest_in(tmp[n - 1], beauty, tmp[n - 1] - 5, tmp[n - 1] + 5);
	/* into the range: the whole phrase an octave down (or up), then any stray note folded in */
	int mx = tmp[0], mn = tmp[0];
	for (int k = 1; k < n; k++) {
		mx = tmp[k] > mx ? tmp[k] : mx;
		mn = tmp[k] < mn ? tmp[k] : mn;
	}
	int sh = 0;
	while (mx + sh > hi && mn + sh - 12 >= lo - 2)
		sh -= 12;
	while (mn + sh < lo && mx + sh + 12 <= hi + 2)
		sh += 12;
	int acc = 0;
	for (int k = 0; k < n; k++) {
		int x = tmp[k] + sh;
		while (x > hi)
			x -= 12;
		while (x < lo)
			x += 12;
		nt[k] = (int8_t)x;
		on[k] = (int8_t)acc;
		on[6 + k] = dur[k];
		acc += 2 * dur[k];
	}
	nt[6] = (int8_t)n;
	if (part == 1)
		nt[7] = nt[0];
	if (part != 3)
		c->last_note = nt[n - 1];
}
/* ---- shaped envelopes (audition, The Late Rooms' thirteen, 132-144, off unless asked): the long notes breathe the
 * way players hold them, and listen. A lead's note (the sax, trumpet, cello, breath) takes a contour
 * from how it comes: rising, it is pushed out (a lift into it); falling, it relaxes (leaning down
 * through it, or sagging and coming back); a step, a sag, two dips or a bloom; the same note again,
 * re-articulated; the first after a breath, blooming from soft. The drones (pad, choir, swell, organ,
 * strings, drone) take a new contour at every chord and every note of their own; the brushes drift
 * through them a bar or two long. And they make room: another instrument coming in, the leads and
 * drones give way a little (the drones more for a lead), a lead pushing out a note of its own
 * comes back through (the bass and the brushes keep time: they are not made room for). Only ever down from the level as written (to ~-6 dB a lead, ~-7 the rest),
 * glided and slewed (never faster than ~9 dB a second), so no attack or decay gets sharper. The
 * loudest long notes reach their peak and then fade through the rest, and a held chord fades a
 * little after its peak. Shaped, a lead cut off by its next note lets go over 0.6 s (not in a
 * snap; a note changing, the last is held a quarter second as the next swells in, then let go
 * as written), and the swell's second carrier, beating against the first, is brought down to 0.4, each breath
 * beating at its own pace (as written or slower, to a third). And the leads and drones sit 4 dB
 * under their level as written. The
 * bass, upright, vibes and Rhodes are left as they are, but heard. Its own dice: the notes are the
 * same on or off ---- */
void gl_env_shape(int on) { esh_on = (uint8_t)(on != 0); }
enum { ES_FLAT, ES_SAG, ES_BLOOM, ES_TWIST, ES_LEAN, ES_PUSH };
static struct {
	float t, len, depth, dip, att;                 /* the contour: time in, its length, depth; the dip now; all it takes off */
	float room, room_t, room_amt;                  /* making room for another */
	float pg, fade, fpk;                           /* the glow a tick ago (a rise: a note); after its peak, the fade: how far, from where */
	int8_t last;                                   /* the lead's last note */
	uint8_t shape, chord;
} esh[GL_NCH];
static uint32_t esh_rng = 0x9E3779B9u;
static float esh_rnd(void)
{
	uint32_t x = esh_rng;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	esh_rng = x;
	return (float)(x >> 8) * (1.0f / 16777216.0f);
}
static int esh_kind(int v)
{
	if (v == GV_SAX || v == GV_TRUMPET || v == GV_CELLO || v == GV_BREATH)
		return 1;                                  /* a lead: a contour per note */
	if (v == GV_PAD || v == GV_CHOIR || v == GV_DRONE || v == GV_SWELL || v == GV_ORGAN || v == GV_STRINGS || v == GV_PROPHET)
		return 2;                                  /* a drone: a contour per chord, per note */
	if (v == GV_BRUSH || (cp2_c && v == GV_KIT))
		return 3;                                  /* (the brushes; City Pop II's C, the Kit too) */
	return cp2_c ? 4 : 0;                          /* (City Pop II's C: everything else its own: a contour per chord, per note) */
}
static float esh_s01(float x) { x = clampf(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
static float esh_cos(float u) { return sin_u((uint32_t)(u * 4294967296.0f) + 0x40000000u); }   /* cos(2 pi u) */
/* how far down (0 none, d the deepest) at u, 0..1 through the note or the stretch */
static float esh_curve(int shape, float u, float d)
{
	u = clampf(u, 0.0f, 1.0f);
	switch (shape) {
	case ES_SAG:   return d * (0.5f - 0.5f * esh_cos(u));                       /* down in the middle, back */
	case ES_BLOOM: return d * (1.0f - esh_s01(u * (1.0f / 0.6f))) + 0.45f * d * esh_s01((u - 0.6f) * 2.5f);
	case ES_TWIST: return d * (0.5f - 0.5f * esh_cos(2.0f * u)) * (u < 0.5f ? 1.0f : 0.6f);   /* two dips, the second less */
	case ES_LEAN:  return d * esh_s01((u - 0.1f) * (1.0f / 0.75f));              /* full, then leaning down */
	case ES_PUSH:  return 0.55f * d * (1.0f - esh_s01(u * 4.0f)) + 0.6f * d * esh_s01((u - 0.45f) * 1.8f);   /* lifted into, easing off */
	default:       return 0.0f;
	}
}
/* where each contour peaks (u): the fade, if any, starts there */
static const float ESH_PEAK[6] = {0.1f, 0.1f, 0.6f, 0.1f, 0.1f, 0.25f};
static void esh_set(int c, int shape, float len, float d)
{
	esh[c].shape = (uint8_t)shape;
	esh[c].len = len;
	esh[c].depth = d;
	esh[c].t = 0.0f;
	esh[c].fade = 0.0f;
	esh[c].fpk = ESH_PEAK[shape];
}
/* a lead's note, as the phrase plays it: hold its length in seconds */
static void esh_note(int c, int note, float vel, float hold)
{
	if (!ESH_LIVE || esh_kind(CH[c].voice) != 1)
		return;
	const int iv = esh[c].last ? note - esh[c].last : 99;
	const float gap = esh[c].t - esh[c].len;            /* (past the last note's end: a breath, if long) */
	esh[c].last = (int8_t)note;
	esh[c].room_amt *= 0.3f;                            /* pushing out a note of its own: back through */
	if (hold < 0.6f) {                                  /* short notes as they are */
		esh_set(c, ES_FLAT, hold, 0.0f);
		return;
	}
	const float r = esh_rnd();
	int sh;
	if (iv == 99 || gap > 1.5f)
		sh = r < 0.6f ? ES_BLOOM : ES_PUSH;             /* after a breath: from soft */
	else if (iv > 2)
		sh = r < 0.5f ? ES_PUSH : r < 0.8f ? ES_BLOOM : ES_TWIST;   /* rising: pushed out */
	else if (iv < -2)
		sh = r < 0.45f ? ES_LEAN : r < 0.8f ? ES_SAG : ES_FLAT;     /* falling: relaxing */
	else if (iv == 0)
		sh = r < 0.5f ? ES_TWIST : ES_SAG;              /* the same note again: re-articulated */
	else
		sh = r < 0.4f ? ES_SAG : r < 0.7f ? ES_TWIST : ES_BLOOM;    /* a step */
	float d = 0.25f + 0.2f * esh_rnd() + (hold > 3.0f ? 0.05f : 0.0f) + 0.05f * (1.0f - vel);
	esh_set(c, sh, hold, clampf(cp2_c ? d * 1.25f : d, 0.0f, cp2_c ? 0.55f : 0.5f));   /* (City Pop II's C: leaning on it) */
	/* the loudest long notes: their peak, then fading through the rest (to -2 .. -4.5 dB) */
	if (hold >= 1.5f && vel >= 0.6f)
		esh[c].fade = 0.2f + 0.2f * clampf((vel - 0.6f) * 2.5f, 0.0f, 1.0f);
}
static void esh_drone(int c, float bar, int kind)
{
	const float r = esh_rnd();
	if (kind == 2) {
		esh_set(c, r < 0.3f ? ES_BLOOM : r < 0.6f ? ES_SAG : r < 0.8f ? ES_TWIST : ES_LEAN,
		        bar * (2.0f + 2.0f * esh_rnd()), 0.3f + 0.25f * esh_rnd());
		esh[c].fade = 0.12f + 0.12f * esh_rnd();         /* a chord held: after its peak, a little fading */
	} else
		esh_set(c, r < 0.15f ? ES_FLAT : r < 0.6f ? ES_SAG : r < 0.8f ? ES_TWIST : ES_BLOOM,
		        bar * (1.0f + 1.5f * esh_rnd()), 0.25f + 0.2f * esh_rnd());
}
/* each control tick: who began a note; the contours move on; the dips go onto the channels' levels */
static void esh_control(float dt)
{
	sw_b = ESH_LIVE ? 0.4f : 1.0f;                      /* (the swell's beating second carrier: less of it) */
	sw_g = ESH_LIVE ? 1.3f : 1.0f;
	if (!ESH_LIVE) {
		for (int c = 0; c < GL_NCH; c++) {
			esh[c].dip = esh[c].att = 0.0f;
			esh[c].pg = CH[c].glow;
		}
		return;
	}
	const float bar = 4.0f * 60.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
	const float k = dt / (0.2f + dt), slew = 0.5f * dt;   /* (glided, and never faster than ~9 dB a second) */
	float on[GL_NCH];
	for (int c = 0; c < GL_NCH; c++) {
		on[c] = CH[c].glow > esh[c].pg + 0.03f ? clampf(CH[c].glow, 0.4f, 1.0f) : 0.0f;
		esh[c].pg = CH[c].glow;
	}
	const uint8_t chord = (uint8_t)chord_count;
	for (int c = 0; c < GL_NCH; c++) {
		const int kind = esh_kind(CH[c].voice);
		if (!kind) {
			esh[c].dip = esh[c].att = 0.0f;
			continue;
		}
		/* making room: another coming in (a lead, for a drone, more) */
		for (int o = 0; o < GL_NCH; o++) {
			if (o == c || on[o] <= 0.0f)
				continue;
			const int ko = esh_kind(CH[o].voice);
			if (ko == 3 || ((!ko || ko == 4) && CH[o].voice != GV_RHODES && CH[o].voice != GV_VIBES && (CH[o].voice != GV_GUITAR || !cp2_c)))
				continue;                              /* (the bass and the brushes keep time: no one gives way to them) */
			const float amt = on[o] * (kind == 2 && ko == 1 ? 0.3f : kind == 1 ? 0.18f : 0.14f);
			const float now = esh[c].room_amt * (esh[c].room_t < 0.3f ? 1.0f : fexp2(-(esh[c].room_t - 0.3f) * 0.96f));
			if (amt > now) {
				esh[c].room_amt = amt;
				esh[c].room_t = 0.0f;
			}
		}
		if (esh[c].room_t < 60.0f)
			esh[c].room_t += dt;                        /* (no one has come in for a minute: it stays out) */
		const float rt = esh[c].room_t;
		esh[c].room = esh[c].room_amt * (rt < 0.3f ? esh_s01(rt * (1.0f / 0.3f)) : fexp2(-(rt - 0.3f) * 0.96f));   /* in over 0.3 s, back over ~1.5 */
		/* the contour */
		esh[c].t += dt;
		if ((kind == 2 || kind == 4) && (chord != esh[c].chord || on[c] > 0.0f || esh[c].len <= 0.0f || esh[c].t >= esh[c].len)) {
			esh[c].chord = chord;                          /* a new chord, a note of its own: a new contour */
			esh_drone(c, bar, 2);
			if (kind == 4) {
				esh[c].depth *= 0.6f;                      /* (the rest: shallower, the fade lighter) */
				esh[c].fade *= 0.6f;
			} else if (cp2_c)
				esh[c].depth = clampf(esh[c].depth * 1.2f, 0.0f, 0.6f);   /* (C: leaning on it) */
		} else if (kind == 3 && (esh[c].len <= 0.0f || esh[c].t >= esh[c].len)) {
			esh_drone(c, bar, 3);
			if (cp2_c)
				esh[c].depth *= 0.7f;                      /* (C: the drums' drift, not too deep) */
		}
		const float u = esh[c].t / (esh[c].len > 0.0f ? esh[c].len : 1.0f);
		const float sh = esh[c].t < esh[c].len ? esh_curve(esh[c].shape, u, esh[c].depth) : 0.0f;
		const float fd = esh[c].t < esh[c].len ? esh[c].fade * esh_s01((u - esh[c].fpk) / (1.0f - esh[c].fpk)) : 0.0f;
		const float want = clampf(1.0f - (1.0f - sh) * (1.0f - fd) * (1.0f - esh[c].room), 0.0f, 0.55f);   /* (all told, never past ~-7 dB) */
		esh[c].dip += clampf((want - esh[c].dip) * k, -slew, slew);
		/* the held: the leads and drones 4 dB under as written (the brushes, the rest, as they are) */
		esh[c].att = 1.0f - (1.0f - esh[c].dip) * (kind >= 3 ? 1.0f : 0.631f);
	}
}
#ifdef GL_PH_TRACE
void ph_trace(int ch, int note, float hold);   /* (a test build's hook: each phrase note as it sounds) */
#endif
static void ph_fire_now(chan *c, int ch, int note, float vel, float hold, float emph)
{
#ifdef GL_PH_TRACE
	ph_trace(ch, note, hold);
#endif
	if (c->voice == GV_VIBES) {
		nvoice *v = alloc(c, 4);
		if (!sounding(v))
			make_room(v);
		nv_trigger(v, (float)note, vel, 1.0f, c->vnext++);
		c->glow = vel;
	} else if (gg_x && c->voice == GV_MBOX) {          /* (the giallo pieces: the music box's phrases) */
		nvoice *v = alloc(c, 3);
		if (!sounding(v))
			make_room(v);
		nv_trigger(v, (float)note, vel * 1.35f, 1.0f, c->vnext++);
		c->glow = vel;
	} else if (gg_x && c->voice == GV_CHOIR)
		vox_fire(c, ch, note, vel, hold, emph);        /* (and the soprano's: one voice, sung across) */
	else
		line_fire(c, ch, note, vel, hold, emph);
	f2_unison(ch, note, vel, hold);                    /* (C+'s unison line: the bass and the comping voice with it) */
}
static void ph_pending(chan *c, int ch, float sdt)
{
	if (c->echo_at <= 0.0f)
		return;
	c->echo_at -= sdt;
	if (c->echo_at <= 0.0f) {
		c->echo_at = 0.0f;
		const float e = c->hq_vel;                     /* (its emphasis; 2 more: D, slurred from the note before) */
		ph_slur_now = (uint8_t)(e >= 2.0f);
		ph_fire_now(c, ch, (int)c->echo_note, c->echo_vel, c->hq_dt, e >= 2.0f ? e - 2.0f : e);
		ph_slur_now = 0;
	}
}
static void phrase_step_b(chan *c, int ch, uint32_t step, int base);
static void phrase_step(chan *c, int ch, uint32_t step, int base)
{
	if (ph_style) {
		phrase_step_b(c, ch, step, base);
		return;
	}
	const int vib = c->voice == GV_VIBES;
	int lo, hi;
	ph_range(c->voice, base, &lo, &hi);
	const int s16 = (int)(step & 15u);
	uint8_t *part = &c->lpos[0], *pos = &c->lpos[1], *idx = &c->lpos[2], *times = &c->lpos[3];
	const float act = eff_activity(ch);
	if (*part == 0) {                                  /* a breath between phrases */
		if (s16 != 0)
			return;
		if (c->arp_dir) {
			c->arp_dir--;
			return;
		}
		if (c->loop[0][6] <= 0 || *times >= 2 + rndi(2)) {
			ph_new(c, vib);
			*times = 0;
		}
		*part = 1;
		*pos = 255;
	}
	if (*pos == 255) {                                 /* waiting for the bar */
		if (s16 != 0)
			return;
		*pos = 0;
		*idx = 0;
		c->arp_i = (uint8_t)(rnd() < 0.5f ? 0 : 2 * (1 + rndi(2)));   /* on the bar, or an eighth or a beat after */
		ph_fit(c, *part, lo, hi, vib);
	}
	const int n = c->loop[2][6];
	const int off = c->arp_i;
	const float hb = 30.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
	while (*idx < n && (int)*pos == off + c->loop[3][*idx]) {
		const int k = *idx, dur = c->loop[3][6 + k], last = k == n - 1;
		const float hold = (float)dur * hb * (last ? 0.92f : 1.04f);   /* legato, the last let go */
		float vel = 0.5f + 0.22f * (float)k / (float)n + (last ? 0.08f : 0.0f);   /* leaning into the tone */
		if (*part == 3)
			vel *= 0.85f;
		c->echo_note = (float)c->loop[2][k];
		c->echo_vel = vel * (0.95f + 0.1f * rnd());
		c->hq_dt = hold;
		c->hq_vel = dur >= 6 ? 1.0f : 0.0f;
		c->echo_at = 0.02f + 0.06f * rnd();             /* behind the beat */
		(*idx)++;
	}
	if (*pos < 250)
		(*pos)++;
	if (*idx >= n && (int)*pos >= off + c->loop[3][n - 1] + 2 * c->loop[3][6 + n - 1]) {
		if (*part == 1)
			*part = rnd() < 0.85f ? 2 : 3;
		else if (*part == 2)
			*part = rnd() < 0.75f ? 3 : 0;
		else
			*part = 0;
		if (*part == 0) {
			(*times)++;
			c->arp_dir = (uint8_t)((1 + rndi(3)) * (1.5f - act));
		}
		*pos = 255;
	}
}

/* ---- B: the phrasing after the first listening. What A did: every piece alike, a motif of two
 * to five notes (six rhythms, three shapes: arch, sigh, turn) played straight through, the same
 * again on the next chord, then an answer that always stepped down to the root or fifth: too many
 * notes too close, and the same falling close everywhere. B:
 *   a breath inside the phrase: the motif split after its first note (or two), the rest waiting
 *     two to six half-beats, at times a bar or two (glacial);
 *   fewer notes: one-, two- and three-note rhythms most of the time;
 *   the motif varied when it comes back (whole, cut short and held, a beat late, landing on another
 *     colour, or with a neighbour leaning into the tone), and changed a little between times
 *     rather than always replaced;
 *   answers of four kinds: down to the root (now the rarest), up to a third or a colour, one long
 *     tone, or none at all;
 *   each piece its own manner (PH_MANNER): how much space, how often glacial, how sparse, and
 *     whether its lead keeps one hook and comes home to it (Pine Lake: the hook returns, and on the
 *     home chord it resolves to the tonic) ---- */
static const struct { uint8_t space, glacial, sparse, hook; } PH_MANNER[40] = {
	{50, 20, 50, 0},   /* (another piece) */
	{75, 25, 60, 0},   /* Rain Window: pauses between the first notes and the next */
	{65, 30, 60, 0},   /* Elevator, Paris */
	{30, 10, 40, 1},   /* Pine Lake: the hook */
	{60, 25, 85, 0},   /* Neon Rain: fewer notes */
	{55, 20, 55, 0},   /* Last Ferry */
	{60, 25, 60, 0},   /* Under the Wall */
	{85, 50, 70, 0},   /* Velvet Doom: glacial */
	/* city pop's C take (155 on, gl_citypop_style 2): the noir side's soul in city pop's keys, a
	 * little more singing than the noir songs (less space, fewer glacial breaths) */
	{45, 10, 45, 1},   /* Shibuya, 5 PM: the sax keeps a hook */
	{55, 15, 55, 0},   /* Night Cruising: the trumpet */
	{50, 15, 50, 0},   /* Coastline Drive (the harmonica plays its own way) */
	{50, 15, 50, 0},   /* Midnight Platform: the sax */
	{45, 10, 45, 1},   /* Summer Letter: the vibes, their hook */
	{55, 20, 55, 0},   /* Pool Light: the trumpet, the cello answering */
	{45, 15, 50, 0},   /* Tokyo Weekend: the cello */
	{60, 20, 55, 0},   /* Last Train Glow (the harmonica) */
	/* City Pop II (its own hook, so none here) */
	{45, 10, 45, 0}, {45, 10, 45, 0}, {55, 15, 50, 0}, {45, 10, 45, 0}, {45, 10, 45, 0}, {50, 15, 45, 0}, {45, 10, 45, 0}, {55, 15, 50, 0},
	/* its B: the noir side's space */
	{60, 20, 55, 0}, {65, 25, 55, 0}, {70, 25, 60, 0}, {60, 20, 55, 0}, {55, 15, 50, 0}, {65, 25, 55, 0}, {55, 15, 50, 0}, {70, 25, 60, 0},
	/* the giallo and girl-group pieces (171 on): the lullaby and the nenia keep a hook; the vertigo
	 * piece glacial; the singers of the girl groups barely breathing */
	{40, 10, 50, 1}, {50, 10, 50, 1}, {80, 45, 70, 0}, {55, 15, 55, 0}, {30, 5, 40, 0}, {40, 10, 45, 0}, {50, 20, 50, 0}, {45, 10, 45, 0},
};
static const int8_t PB_RHY[8][5] = {               /* half-beats */
	{6, 0}, {2, 6, 0}, {1, 7, 0}, {4, 8, 0},       /* one or two notes */
	{3, 1, 6, 0}, {1, 1, 6, 0}, {2, 2, 8, 0}, {1, 1, 2, 6, 0}};
static const int8_t PB_HOOK[5] = {2, 2, 4, 8, 0};  /* the hook's rhythm (vibes: up the chord, a step down into its tone) */
/* ---- D: the rhythms in thirty-seconds (so a dotted sixteenth and its thirty-second can be
 * written: 3, 1). At the arc's bottom a short note into a long tone; in its middle dotted values and
 * syncopations (the dotted eighth and its sixteenth, the dotted sixteenth's snap, 3+3+2, the tie over
 * the beat, an eighths' run); toward the top runs in sixteenths and turns, and the odd groupings
 * across the bar (dotted eighths three against four, fives, 2+2+3+1 eighths as a bar of 7/8 and
 * one). The hook: 3+3+2. (Never two notes inside one sixteenth: a 1 only after a 3) ---- */
#define PD_NLOW 6
#define PD_NMID 12
#define PD_NTOP 10
static const int8_t PD_LOW[PD_NLOW][6] = {{4, 28, 0}, {6, 26, 0}, {12, 20, 0}, {2, 30, 0}, {8, 24, 0}, {3, 1, 28, 0}};
static const int8_t PD_MID[PD_NMID][6] = {{6, 2, 24, 0}, {4, 2, 2, 24, 0}, {12, 4, 16, 0}, {6, 6, 4, 16, 0},
                                          {8, 6, 2, 16, 0}, {2, 2, 4, 24, 0}, {4, 8, 4, 16, 0}, {3, 1, 4, 24, 0},
                                          {4, 4, 4, 4, 16, 0}, {6, 2, 8, 16, 0}, {2, 2, 2, 2, 24, 0}, {3, 1, 6, 2, 20, 0}};
static const int8_t PD_TOP[PD_NTOP][6] = {{2, 2, 2, 2, 24, 0}, {6, 6, 6, 6, 8, 0}, {2, 2, 2, 6, 16, 0}, {10, 10, 12, 0},
                                          {3, 1, 3, 1, 24, 0}, {6, 2, 6, 2, 16, 0}, {8, 8, 12, 4, 0}, {4, 2, 2, 4, 20, 0},
                                          {3, 1, 2, 2, 24, 0}, {2, 2, 4, 4, 20, 0}};
static const int8_t PD_HOOK[5] = {6, 6, 4, 16, 0};
/* City Pop II: a singer's lines, a bar each, four or five notes into a held one (the verses' eighths and
 * dotted eighths, the choruses' sixteenths and snaps, the outro's few long ones) */
static const int8_t PC2_LOW[4][7] = {{8, 24, 0}, {4, 4, 24, 0}, {6, 10, 16, 0}, {4, 12, 16, 0}};
static const int8_t PC2_MID[10][7] = {{4, 4, 4, 4, 16, 0}, {6, 2, 4, 4, 16, 0}, {4, 2, 2, 8, 16, 0}, {2, 2, 4, 8, 16, 0},
                                      {6, 6, 4, 16, 0}, {4, 4, 8, 16, 0}, {3, 1, 4, 8, 16, 0}, {8, 4, 4, 16, 0},
                                      {4, 2, 2, 4, 4, 16, 0}, {2, 2, 2, 2, 8, 16, 0}};
static const int8_t PC2_TOP[10][7] = {{2, 2, 2, 2, 24, 0}, {4, 2, 2, 4, 20, 0}, {2, 2, 4, 4, 20, 0}, {3, 1, 2, 2, 24, 0},
                                      {4, 4, 4, 4, 16, 0}, {6, 2, 6, 2, 16, 0}, {2, 2, 2, 6, 20, 0}, {3, 1, 4, 4, 20, 0},
                                      {2, 2, 2, 2, 4, 20, 0}, {3, 1, 2, 2, 4, 20, 0}};
static const uint8_t PD_OFF[8] = {0, 0, 1, 2, 3, 4, 6, 7};   /* (where after the bar: on 1, the e, the and, the a, 2 ...) */
/* ---- C: between A and B, on purpose. Each piece's lead moves along an arc over four minutes:
 * sparse at the start, the conversation filling in, a pulling back, the fullest, then a coda. At the
 * top of the arc it phrases as A did (busier rhythms, few breaths, short rests); at the bottom, as B
 * or sparer (one- and two-note rhythms, breaths inside the phrase, glacial ones, long rests). And
 * call and response: when the lead finishes a phrase, its responder (the Rhodes; in Last Ferry the
 * cello) answers in the gap at the next bar with the lead's last notes, lower, and the lead waits a
 * bar for it. More answering the fuller it gets. The brushes follow the arc too: the taps come in
 * as it fills, and at its sparest they fade almost out before coming back */
#ifdef GL_HOST_DESCENTS                            /* (a descent's band sits on other channels: it says who leads) */
#define C_CONST
#else
#define C_CONST const
#endif
static C_CONST int8_t C_LEAD[40] = {-1, 0, 0, 0, 1, 0, 2, 1, 3, 3, -1, 3, 3, 2, 3, -1, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
                                  0, 3, 2, 3, 3, 3, 3, 3};   /* by piece: the lead's channel */
static C_CONST int8_t C_RESP[40] = {-1, 1, 3, 3, 3, 1, -1, 2, 2, 2, -1, 2, 2, 3, 2, -1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
                                  -1, -1, -1, 2, -1, -1, -1, -1};  /* and its responder's (-1 none) */
static const uint8_t C_FLOOR[40] = {0, 0, 0, 20, 0, 0, 0, 45, 30, 25, 0, 25, 30, 25, 25, 0, 20, 20, 20, 20, 20, 20, 20, 20, 15, 15, 15, 15, 15, 15, 15, 15,
                                    25, 20, 30, 20, 35, 30, 25, 25}; /* (Velvet Doom never quite empty; the hook never long gone; city pop's leads keep singing) */
static float ph_p = 0.5f;                                    /* the arc, now (0 sparest .. 1 fullest) */
static struct { int8_t notes[6], rh[6], ct[6]; uint8_t n, pending; } conv;
static int ph_resp_start;
#ifdef GL_HOST_DESCENTS
static float ds_int = -1.0f, ds_arc;               /* (a descent sets the arc itself; -1 not. ds_arc: the first slider's) */
#endif
static float c_int(void)
{
#ifdef GL_HOST_DESCENTS
	if (ds_int >= 0.0f)
		return clampf(ds_int + ds_arc, 0.0f, 1.0f);
#endif
	if (cp2_on)
		return clampf(cp2_p, 0.0f, 1.0f);              /* (City Pop II: the section sets the arc) */
	static const float KX[7] = {0.0f, 35.0f, 75.0f, 110.0f, 150.0f, 195.0f, 240.0f};
	static const float KY[7] = {0.2f, 0.45f, 0.85f, 0.5f, 0.95f, 0.35f, 0.2f};
	const float bpm = gl_tempo_bpm(P.g[GP_TEMPO]);
	float t = (float)step_n * (15.0f / bpm);
	t -= 240.0f * (float)(int)(t * (1.0f / 240.0f));
	int k = 1;
	while (k < 6 && t > KX[k])
		k++;
	float x = (t - KX[k - 1]) / (KX[k] - KX[k - 1]);
	x = x * x * (3.0f - 2.0f * x);
	const float p = KY[k - 1] + (KY[k] - KY[k - 1]) * x;
	const int m = ph_piece < 40 ? ph_piece : 0;
	const float fl = C_FLOOR[m] * 0.01f;
	return fl + (1.0f - fl) * p;
}
static void ph_new_b(chan *c, int vib)
{
	int8_t *rh = c->loop[0], *ct = c->loop[1];
	const int m = ph_piece < 40 ? ph_piece : 0;
	const float space = PH_MANNER[m].space * 0.01f, glac = PH_MANNER[m].glacial * 0.01f, sparse = PH_MANNER[m].sparse * 0.01f;
	const int hook = PH_MANNER[m].hook && vib;
	if (hook && rh[6] > 0)
		return;                                        /* the hook is kept */
	const int8_t *r;
	if (hook)
		r = ph_d ? PD_HOOK : PB_HOOK;
	else if (cp2_on)                                   /* City Pop II: a singer's lines by the section's arc */
		r = ph_p < 0.35f ? PC2_LOW[rndi(4)] : ph_p > 0.75f ? PC2_TOP[rndi(10)] : PC2_MID[rndi(10)];
	else if (ph_d)                                     /* D: the arc decides, in sixteenths */
		r = ph_p < 0.35f ? PD_LOW[rndi(PD_NLOW)] :
		    rnd() < (ph_p > 0.62f ? 0.7f : (ph_p - 0.35f) * 2.5f) ? PD_TOP[rndi(PD_NTOP)] : PD_MID[rndi(PD_NMID)];
	else if (ph_style == 2) {                          /* C: the arc decides */
		if (ph_p > 0.62f) {
			static const uint8_t FULL[3] = {0, 2, 4};     /* toward the top: A's fullest rhythms (four and five notes) */
			r = PH_RHY[ph_p > 0.8f ? FULL[rndi(3)] : rndi(6)];
		}
		else if (ph_p < 0.35f)
			r = PB_RHY[rndi(4)];                       /* at the bottom: one or two notes */
		else
			r = rnd() < (ph_p - 0.35f) * 3.7f ? PB_RHY[4 + rndi(4)] : PB_RHY[rndi(4)];
	} else
		r = rnd() < sparse ? PB_RHY[rndi(4)] : PB_RHY[4 + rndi(4)];
	int n = 0;
	while (n < (cp2_on && !cp2_b ? 6 : 5) && r[n]) {   /* (City Pop II: lines of six) */
		rh[n] = r[n];
		n++;
	}
	rh[6] = (int8_t)n;
	/* D: a pickup (the notes before its first long tone, up to six sixteenths, played ahead of the
	 * bar so that tone lands on it), about half the time; rh[9] in sixteenths */
	rh[9] = 0;
	if (ph_d && !hook) {
		int pre = 0, k = 0;
		while (k < n - 1 && rh[k] < 12)
			pre += rh[k++];
		if (k > 0 && pre <= 12 && !(pre & 1) && rnd() < 0.45f)
			rh[9] = (int8_t)(pre / 2);
	}
	/* the breath inside it: mostly after the first note */
	rh[7] = rh[8] = 0;
	if (n >= 2 && !hook && rnd() < space) {
		rh[7] = (int8_t)(rnd() < 0.6f ? 1 : 1 + rndi(n - 1));
		rh[8] = (int8_t)(rnd() < glac ? 8 + rndi(9) : 2 + rndi(5));
	}
	/* its shape: a question (ending a step or two up), an arch, a turn, a repeated note then a
	 * leap, and the sigh (stepping down) now the least of them */
	const float u = rnd();
	const int shape = u < 0.25f ? 0 : u < 0.5f ? 1 : u < 0.65f ? 2 : u < 0.85f ? 3 : 4;
	ct[0] = 0;
	for (int k = 1; k < n; k++) {
		if (vib)
			ct[k] = (int8_t)(k == n - 1 && n > 2 ? -1 : 1);
		else if (shape == 0)
			ct[k] = (int8_t)(k == n - 1 ? 2 : 1);
		else if (shape == 1)
			ct[k] = (int8_t)(k == 1 ? 3 + rndi(2) : -1);
		else if (shape == 2)
			ct[k] = (int8_t)((k & 1) ? 1 : -2);
		else if (shape == 3)
			ct[k] = (int8_t)(k == 1 ? 0 : k == 2 ? 3 : -1);
		else
			ct[k] = -1;
	}
	if (ph_d) {
		/* D: through the short notes a run, up or down the scale (the vibes: the chord), or a
		 * turn about the note (above it, back, below, back) */
		const float w = rnd();
		const int dir = w < 0.45f ? 1 : -1, turn = !vib && w > 0.8f;
		static const int8_t TURN[5] = {1, -1, -1, 1, 1};
		int j = 0;
		for (int k = 1; k < n; k++) {
			if (rh[k - 1] <= 4)
				ct[k] = (int8_t)(turn ? TURN[j++ % 5] : dir);
			else if (ct[k] > 2 || ct[k] < -2)
				ct[k] = (int8_t)(ct[k] > 0 ? 2 : -2);    /* (an arch's leap kept to two steps: it is slurred) */
		}
	}
}
/* change it a little between times: one length, or one step */
static void ph_mutate(chan *c)
{
	int8_t *rh = c->loop[0], *ct = c->loop[1];
	const int n = rh[6];
	if (n < 1)
		return;
	const int k = rndi(n);
	if (ph_d) {
		/* D (in thirty-seconds): two eighths swung to a dotted eighth and a sixteenth, two sixteenths
		 * to a dotted sixteenth and a thirty-second (where it starts on a sixteenth), or back; else
		 * a step */
		int at = 0;
		for (int i = 0; i < k; i++)
			at += rh[i];
		if (k < n - 1 && rh[k] == 4 && rh[k + 1] == 4) {
			rh[k] = 6;
			rh[k + 1] = 2;
		} else if (k < n - 1 && rh[k] == 6 && rh[k + 1] == 2)
			rh[k] = rh[k + 1] = 4;
		else if (k < n - 1 && rh[k] == 2 && rh[k + 1] == 2 && !(at & 1)) {
			rh[k] = 3;
			rh[k + 1] = 1;
		} else if (k < n - 1 && rh[k] == 3 && rh[k + 1] == 1)
			rh[k] = rh[k + 1] = 2;
		else if (k > 0)
			ct[k] = (int8_t)(ct[k] + (rnd() < 0.5f ? 1 : -1));
		return;
	}
	if (rnd() < 0.5f && k < n - 1)
		rh[k] = (int8_t)(rh[k] == 1 ? 2 : rh[k] == 2 ? (rnd() < 0.5f ? 1 : 3) : 2);
	else if (k > 0)
		ct[k] = (int8_t)(ct[k] + (rnd() < 0.5f ? 1 : -1));
}
/* this part's notes; returns 0, or -1 for an answer left out */
static int ph_fit_b(chan *c, int part, int lo, int hi, int vib)
{
	int8_t *rh = c->loop[0], *ct = c->loop[1], *nt = c->loop[2], *on = c->loop[3];
	const int m = ph_piece < 40 ? ph_piece : 0;
	const int hook = PH_MANNER[m].hook && vib;
	const uint16_t set = vib ? (uint16_t)(chord_mask | colour_mask) : mel_mask;
	const int center = (lo + hi) / 2;
	const uint16_t beauty = (uint16_t)((1u << chord_pc[1]) | (1u << chord_pc[2 % chord_n]) |
	                                   (chord_n > 3 ? (1u << chord_pc[3]) : 0u) | colour_mask);
	const uint16_t homes = (uint16_t)((1u << chord_pc[0]) | (1u << chord_pc[2 % chord_n]));
	int8_t dur[6], stp[6];
	int n = 0, split = 0, gap = 0, start, land_up = 0;
	const int H = ph_d ? 4 : 1;                       /* (lengths a half-beat: D counts thirty-seconds) */
	uint16_t land = beauty;
	if (part == 3) {
		/* the answer: home to the tonic on the home chord (the hook), else one of four */
		const int home = hook && chord_pc[0] == root_pc;
		const float u = rnd();
		const float none = ph_style == 2 ? 0.25f * (1.2f - ph_p) : 0.25f;
		const int form = home ? 0 : u < 0.2f ? 0 : u < 0.5f ? 1 : u < 1.0f - none ? 2 : 3;
		if (form == 3)
			return -1;                                 /* no answer: the space is the answer */
		static const int8_t AR[3][4] = {{2, 2, 8, 0}, {2, 8, 0, 0}, {8, 0, 0, 0}};
		const int8_t *r = home ? AR[0] : form == 0 ? AR[rndi(2)] : form == 1 ? AR[1] : AR[2];
		while (n < 4 && r[n]) {
			dur[n] = (int8_t)(r[n] * H);
			stp[n] = (int8_t)(n == 0 ? 0 : form == 1 ? 1 : -1);
			n++;
		}
		if (home)
			land = (uint16_t)(1u << root_pc);
		else if (form == 0)
			land = homes;
		else if (form == 1) {
			land = (uint16_t)((1u << chord_pc[1]) | colour_mask);
			land_up = 1;
		} else
			land = (uint16_t)((1u << chord_pc[1]) | (1u << chord_pc[2 % chord_n]));
		start = (c->last_note > 0 ? c->last_note : center) + (form == 1 ? -2 : 2);
	} else {
		n = rh[6] > 0 ? rh[6] : 1;
		for (int k = 0; k < n; k++) {
			dur[k] = rh[k];
			stp[k] = ct[k];
		}
		/* the breath, chosen afresh each time it is played: after the first note or the second,
		 * two to six half-beats, at times a bar or two */
		{
			float space = PH_MANNER[m].space * 0.01f, glac = PH_MANNER[m].glacial * 0.01f;
			if (ph_style == 2) {                          /* (C: the breaths with the arc: none near the top, always near the bottom) */
				space = ph_p > 0.7f ? 0.0f : ph_p < 0.35f ? 1.0f : space * (1.4f - ph_p);
				glac = ph_p < 0.35f ? glac * 1.5f : ph_p < 0.55f ? glac * 0.5f : 0.0f;
				if (cp2_on && !cp2_b) {                  /* (City Pop II: fewer breaths inside a line, none long) */
					space *= 0.5f;
					glac = 0.0f;
				}
			}
			split = gap = 0;
			if (n >= 2 && !hook && rnd() < space) {
				split = n >= 3 && rnd() < 0.55f ? 2 : 1;
				gap = rnd() < glac ? 8 + rndi(9) : 3 + rndi(5);
			}
		}
		start = part == 1 ? (ph_resp_start ? ph_resp_start : f2_hk_go ? center - 1 : center - 3 + rndi(5)) : (nt[7] > 0 ? nt[7] : center);
		if (part == 1)
			f2_hk_go = 0;                                /* (the hook: from the same note each time) */
		if (part == 2) {
			/* the motif again, varied (the hook keeps its shape: whole, cut short, or late) */
			const float u = hook ? rnd() * 0.7f : rnd();
			if (u < 0.3f) {
				/* whole */
			} else if (u < 0.5f && n > 1) {
				n = split > 0 ? split : 1;               /* cut short, its last note held */
				dur[n - 1] = (int8_t)(8 * H);
				split = 0;
			} else if (u < 0.7f) {
				c->arp_i = (uint8_t)(c->arp_i + 4);      /* a beat late */
			} else if (u < 0.85f) {
				const uint16_t other = (uint16_t)((chord_n > 3 ? (1u << chord_pc[3]) : 0u) | colour_mask);
				if (other)
					land = other;                        /* landing on another colour */
			} else if (n < 5) {
				dur[n] = dur[n - 1];                     /* a neighbour leaning into the tone */
				stp[n] = (int8_t)(rnd() < 0.5f ? 1 : -1);
				dur[n - 1] = (int8_t)(ph_d ? 2 : 1);     /* (D: a sixteenth) */
				n++;
			}
		}
	}
	int tmp[6];
	tmp[0] = nearest_in(start, chord_mask, lo, hi);
	for (int k = 1; k < n; k++)
		tmp[k] = mel_step(tmp[k - 1], stp[k], set);
	{
		int x = tmp[n - 1];
		if (land_up) {
			while (x < tmp[n - 1] + 12 && !((land >> (x % 12)) & 1u))
				x++;
		} else if (part == 3 && land != beauty) {
			while (x > tmp[n - 1] - 12 && !((land >> (x % 12)) & 1u))
				x--;
		} else
			x = nearest_in(x, land, x - 5, x + 5);
		tmp[n - 1] = x;
	}
	int mx = tmp[0], mn = tmp[0];
	for (int k = 1; k < n; k++) {
		mx = tmp[k] > mx ? tmp[k] : mx;
		mn = tmp[k] < mn ? tmp[k] : mn;
	}
	int sh = 0;
	while (mx + sh > hi && mn + sh - 12 >= lo - 2)
		sh -= 12;
	while (mn + sh < lo && mx + sh + 12 <= hi + 2)
		sh += 12;
	int acc = 0;                                       /* (sixteenths; D thirty-seconds, on[12 + k] its half) */
	for (int k = 0; k < n; k++) {
		if (split && k == split)
			acc += (ph_d ? 4 : 2) * gap;                 /* the breath inside the phrase */
		int x = tmp[k] + sh;
		while (x > hi)
			x -= 12;
		while (x < lo)
			x += 12;
		nt[k] = (int8_t)x;
		on[k] = (int8_t)(ph_d ? acc >> 1 : acc);
		on[12 + k] = (int8_t)(ph_d ? acc & 1 : 0);
		on[6 + k] = dur[k];
		acc += ph_d ? dur[k] : 2 * dur[k];
	}
	nt[6] = (int8_t)n;
	if (part == 1)
		nt[7] = nt[0];
	if (part != 3)
		c->last_note = nt[n - 1];
	return 0;
}
static void phrase_step_b(chan *c, int ch, uint32_t step, int base)
{
	/* (the giallo pieces' music box plays as the vibes do, the chord's tones; their lullaby's soprano
	 * too, keeping its hook) */
	const int vib = c->voice == GV_VIBES || (gg_x && (c->voice == GV_MBOX || (c->voice == GV_CHOIR && PH_MANNER[32 + gg_x - 1].hook)));
	int lo, hi;
	ph_range(c->voice, base, &lo, &hi);
	const int s16 = (int)(step & 15u);
	uint8_t *part = &c->lpos[0], *pos = &c->lpos[1], *idx = &c->lpos[2], *times = &c->lpos[3];
	const float act = eff_activity(ch);
	const int m = ph_piece < 40 ? ph_piece : 0;
	const int cmode = ph_style == 2 && m > 0;
	if (cmode)
		ph_p = c_int();
	if (cp2_on && cp2_hook && ch == C_LEAD[m] && (s16 == 8 || step_n < 16 || (s16 == 0 && f2_bar == 0))) {   /* (or late: it was resting) */
		/* City Pop II: the hook, stated as the section comes in (its pickup ahead of the bar) */
		cp2_hook = 0;
		for (int k = 0; k < f2_hk_n; k++) {
			c->loop[0][k] = f2_hk_rh[k];
			c->loop[1][k] = f2_hk_ct[k];
		}
		c->loop[0][6] = (int8_t)f2_hk_n;
		c->loop[0][9] = (int8_t)f2_hk_pk;
		*part = 1;
		*pos = 255;
		*times = 0;
		c->arp_dir = 0;
		c->hq_n = 0;
		f2_hk_go = 1;
	}
	if (cmode && ch == C_RESP[m]) {
		/* the responder: silent but to answer, at the bar after a call, with the call's own
		 * rhythm and shape (three notes at most), starting below where the call ended */
		if (*part == 0) {
			if (!conv.pending || s16 != 0)
				return;
			conv.pending = 0;
			const int n = conv.n < 3 ? conv.n : 3;
			for (int k = 0; k < n; k++) {
				c->loop[0][k] = conv.rh[k];
				c->loop[1][k] = conv.ct[k];
			}
			const int six = ph_d ? 24 : 6;
			c->loop[0][n - 1] = (int8_t)(c->loop[0][n - 1] < six ? six : c->loop[0][n - 1]);
			c->loop[0][6] = (int8_t)n;
			*part = 1;
			*pos = 0;
			*idx = 0;
			*times = 200;                                 /* (an answer: once, then quiet) */
			c->arp_i = 2;
			int st = conv.notes[conv.n - 1] - 3 - rndi(6);
			while (st > hi) st -= 12;
			while (st < lo) st += 12;
			ph_resp_start = st;
			const float keep = ph_p;
			ph_p = 1.0f;                                  /* (no breath inside an answer) */
			ph_fit_b(c, 1, lo, hi, vib);
			ph_p = keep;
			ph_resp_start = 0;
		}
	} else if (*part == 0) {
		if (s16 != 0)
			return;
		if (c->arp_dir) {
			c->arp_dir--;
			return;
		}
		if (c->loop[0][6] <= 0 || (cp2_on && f2_newline && ch == C_LEAD[m])) {
			ph_new_b(c, vib);                          /* (City Pop II: a section without the hook, a line of its own) */
			f2_newline = 0;
			*times = 0;
		} else if (*times >= (cp2_on ? 1 + rndi(2) : 2 + rndi(3))) {
			if (rnd() < 0.5f)
				ph_mutate(c);                          /* the same idea, changed a little */
			else
				ph_new_b(c, vib);
			*times = 0;
		}
		*part = 1;
		*pos = 255;
	}
	if (*pos == 255) {
		const int pk = ph_d && *part != 3 ? c->loop[0][9] : 0;   /* (D: a pickup starts ahead of the bar) */
		if (s16 != (pk ? 16 - pk : 0) && !(cp2_on && !cp2_b && !pk && *part >= 2 && s16 == 8))
			return;                                     /* (City Pop II: the line again, or its answer, from the half bar too) */
		if (c->hq_n) {                                  /* (C: the lead waiting a bar for its answer) */
			c->hq_n--;
			return;
		}
		*pos = 0;
		*idx = 0;
		c->arp_i = (uint8_t)(pk ? 0 : ph_d ? PD_OFF[rndi(cp2_on ? 5 : 8)] : rnd() < 0.5f ? 0 : 2 * (1 + rndi(2)));
		if (ph_fit_b(c, *part, lo, hi, vib) < 0) {      /* an answer left out: rest */
			*part = 0;
			(*times)++;
			c->arp_dir = (uint8_t)((1 + rndi(3)) * (1.5f - act) + (PH_MANNER[m].space > 60 ? rndi(2) : 0));
			if (cmode)
				c->arp_dir = (uint8_t)((float)c->arp_dir * (1.3f - ph_p));
			if (cp2_on && !cp2_b)
				c->arp_dir = (uint8_t)rndi(2);             /* (City Pop II: a singer, back soon; B keeps the noir's space) */
			return;
		}
	}
	const int n = c->loop[2][6];
	const int off = c->arp_i;
	const int8_t *on = c->loop[3];
	const float bpm = gl_tempo_bpm(P.g[GP_TEMPO]);
	const float us = (ph_d ? 7.5f : 30.0f) / bpm;     /* (a length's seconds: a half-beat; D a thirty-second) */
	while (*idx < n && (int)*pos == off + on[*idx]) {
		const int k = *idx, dur = on[6 + k], last = k == n - 1, s32 = ph_d ? dur : 4 * dur;
		const int after_breath = k > 0 && (ph_d ? 2 * on[k] + on[12 + k] > 2 * on[k - 1] + on[12 + k - 1] + on[6 + k - 1]
		                                        : on[k] > on[k - 1] + 2 * on[6 + k - 1]);
		const float hold = (float)dur * us * (last ? 0.92f : ph_d ? 1.2f : 1.04f);
		float vel = ph_d ? (s32 <= 2 ? 0.44f : s32 <= 6 ? 0.52f : 0.6f) + 0.16f * (float)k / (float)n +   /* (D: a run lighter, a long tone leaned on) */
		                   (last ? 0.06f : 0.0f) + (after_breath ? 0.05f : 0.0f)
		                 : 0.5f + 0.22f * (float)k / (float)n + (last ? 0.08f : 0.0f) + (after_breath ? 0.05f : 0.0f);
		if (*part == 3)
			vel *= 0.85f;
		c->echo_note = (float)c->loop[2][k];
		c->echo_vel = vel * (0.95f + 0.1f * rnd());
		c->hq_dt = hold;
		c->hq_vel = s32 >= 24 ? 1.0f : 0.0f;
		if (ph_d) {
			/* D: behind the beat by the player's own steady touch (the sax most), a run nearer it, a
			 * note on a thirty-second half a sixteenth on; slurred from the note before unless a
			 * breath came between */
			const float lb = c->voice == GV_SAX ? 0.03f : c->voice == GV_TRUMPET ? 0.024f : c->voice == GV_CELLO ? 0.02f : 0.01f;
			c->echo_at = lb * (s32 <= 4 ? 0.45f : 1.0f) + 0.006f * (rnd() - 0.5f) + 0.003f + (on[12 + k] ? 7.5f / bpm : 0.0f);
#ifdef GL_NOTE_TRACE
			tr_nom[ch] = (float)step_n + (on[12 + k] ? 0.5f : 0.0f);
#endif
			if (k > 0 && !after_breath)
				c->hq_vel += 2.0f;
			if (cp2_on && cp2_throw && last && s32 >= 12)
				cp2_thr[ch] = 90.0f / bpm;                /* City Pop II: the phrase's end thrown into the echo */
		} else
			c->echo_at = 0.02f + 0.06f * rnd();
#ifdef GL_NOTE_TRACE
		if (!ph_d)
			tr_nom[ch] = (float)step_n;
#endif
		(*idx)++;
	}
	if (*pos < 250)
		(*pos)++;
	if (*idx >= n && (int)*pos >= off + (ph_d ? (2 * on[n - 1] + on[12 + n - 1] + on[6 + n - 1] + 1) / 2 : on[n - 1] + 2 * on[6 + n - 1])) {
		if (*times == 200) {                            /* (the responder's answer, done) */
			*part = 0;
			*times = 0;
			c->arp_dir = 0;
			*pos = 255;
			return;
		}
		/* C: a call answered: what the lead just played, for its responder, and a bar's wait */
		if (cmode && ch == C_LEAD[m] && C_RESP[m] >= 0 && *part != 2 && !conv.pending &&
		    rnd() < (cp2_on && !cp2_b ? 0.4f : cp2_c ? f2_c_answer() : ph_p > 0.75f ? 0.25f : ph_p < 0.3f ? 0.3f : 0.85f)) {   /* (the conversation, most in the middle of the arc; City Pop II's now and then, its B as the noir's) */
			conv.n = (uint8_t)n;
			for (int k = 0; k < n && k < 6; k++) {
				conv.notes[k] = c->loop[2][k];
				conv.rh[k] = c->loop[3][6 + k];
				conv.ct[k] = (int8_t)(k ? (c->loop[2][k] > c->loop[2][k - 1] ? 1 : c->loop[2][k] < c->loop[2][k - 1] ? -1 : 0) : 0);
			}
			conv.pending = 1;
			c->hq_n = 1;
		}
		const float again = cmode ? (ph_p > 0.6f ? 1.0f : ph_p < 0.35f ? 0.35f : 0.75f) : 0.8f;
		const float answer = cmode ? (ph_p > 0.6f ? 1.0f : ph_p < 0.35f ? 0.3f : 0.7f) : 0.7f;
		if (*part == 1)
			*part = rnd() < again ? 2 : (rnd() < answer ? 3 : 0);
		else if (*part == 2)
			*part = rnd() < answer ? 3 : 0;
		else
			*part = 0;
		if (*part == 0) {
			(*times)++;
			c->arp_dir = (uint8_t)((1 + rndi(3)) * (1.5f - act) + (PH_MANNER[m].space > 60 ? rndi(2) : 0) +
			                       (PH_MANNER[m].hook ? 2 + rndi(3) : 0));   /* (a hook comes back after a breath) */
			if (cmode)                                  /* C: near the top a bar at most; at the bottom two to four */
				c->arp_dir = (uint8_t)(ph_p > 0.7f ? rndi(2) : ph_p < 0.35f ? 2 + rndi(3) : 1 + rndi(2));
			if (cp2_on && !cp2_b)                       /* (City Pop II: a singer: a breath, at most a bar) */
				c->arp_dir = (uint8_t)(ph_p > 0.6f ? 0 : rndi(2));
		}
		*pos = 255;
	}
}

/* ================================================================ the Rhodes */
/* Warm, no tine: per voice a sine phase-modulated by itself (1:1, the bark, falling away over a
 * third of a second; TONE how much, harder notes more, less as it climbs) and a touch of its
 * octave; a quick fall to two thirds (menv2), then a long one (LENGTH, 2.5 to 9 s); the damper when
 * the chord moves. A suitcase tremolo across the two sides (CHARACTER). It comps: the chord without
 * its root (third, seventh, a colour; the fifth for a triad), each note led to the nearest of the
 * last voicing, rolled up from the bottom; now and then a softer touch on beat three.
 * Per voice: pc its phase, fk the bark's depth, hold the seconds to the damper (-1: now) ---- */
static void rhodes_strike(chan *c, int note, float vel)
{
	nvoice *v = alloc(c, 4);
	if (!sounding(v))
		make_room(v);
	nv_trigger(v, (float)note, vel, 1.0f, c->vnext++);
	v->hold = cp2_epm ? 0.13f + 0.07f * rnd() : 30.0f;   /* (City Pop II B's muted e-piano: damped at once) */
	c->glow = vel;
}
static void rhodes_control(chan *c, int ch, float dt)
{
	const float chr = P.ch[ch][CP_CHAR], tone = eff_tone(ch), len = P.ch[ch][CP_LENGTH];
	const float sdt = dt * speed, T = expmap(len, 2.5f, 9.0f);
	c->lfo2 += (uint32_t)(sdt * 4.4f * 4294967296.0f);
	c->swell = 0.55f * chr;
	if (c->hq_i < c->hq_n) {                            /* the roll: the next note up */
		c->hq_t -= sdt;
		if (c->hq_t <= 0.0f) {
			rhodes_strike(c, c->hq[c->hq_i], c->hq_vel * (0.92f + 0.12f * rnd()));
			c->hq_i++;
			c->hq_t += c->hq_dt;
		}
	}
	for (int i = 0; i < 4; i++) {
		nvoice *v = &c->v[i];
		if (v->stage == ST_IDLE && v->amp <= 0.0f) {
			v->ainc = 0.0f;
			continue;
		}
		v->t += sdt;
		if (v->stage == ST_ATT) {
			v->env += sdt / 0.004f;
			if (v->env >= 1.0f) {
				v->env = 1.0f;
				v->stage = ST_DEC;
			}
		} else if (v->stage == ST_DEC) {
			v->env *= dcoef(T, sdt);
			v->hold -= sdt;
			if ((v->hold <= 0.0f && !v->mnote) || v->env < 0.0005f)
				v->stage = ST_REL;
		} else if (v->stage == ST_REL) {
			v->env *= dcoef(0.3f, sdt);
			if (v->env < 0.0005f) {
				v->env = 0.0f;
				v->stage = ST_IDLE;
			}
		}
		v->menv *= dcoef(0.32f, sdt);
		v->menv2 *= dcoef(0.6f, sdt);
		v->ic = hz_inc(mtof(v->note) * speed * pbend);
		v->fk = (0.12f + 0.75f * tone * v->vel) * v->menv * kt_dark(v->note);
		const float a = v->env * v->vel * 0.75f * (0.62f + 0.38f * v->menv2) * clampf(1.0f - (v->note - 64.0f) * 0.02f, 0.6f, 1.0f);
		v->ainc = (a - v->amp) * ctl_inv;
		if (a <= 0.0f && v->amp < 0.0002f)
			v->amp = v->ainc = 0.0f;
	}
}
static int rhodes_render(chan *c, float *A, float *B)
{
	int any = 0;
	const float tr = c->swell * sin_u(c->lfo2), gl = 0.75f * (1.0f + tr), gr = 0.75f * (1.0f - tr);
	for (int i = 0; i < 4; i++) {
		nvoice *v = &c->v[i];
		if (v->amp <= 0.0f && v->ainc <= 0.0f)
			continue;
		any = 1;
		uint32_t pc = v->pc;
		const uint32_t ic = v->ic;
		float amp = v->amp;
		const float ai = v->ainc, I = v->fk * 683565275.6f;
		GL_UNROLL_H
		for (uint32_t j = 0; j < VSUB; j++) {
			const float x = sin_u(pc + (uint32_t)(int32_t)(I * sin_u(pc))) + 0.06f * sin_u(2u * pc);
			A[j] += x * amp * gl;
			B[j] += x * amp * gr;
			pc += ic;
			amp += ai;
		}
		v->pc = pc; v->amp = amp;
	}
	return any;
}
static void rhodes_voicing(chan *c, int base, float vel, int damp)
{
	int pcs[4], n = 0;
	pcs[n++] = chord_pc[1];
	if (chord_n > 3)
		pcs[n++] = chord_pc[3];
	pcs[n++] = chord_pc[2 % chord_n];
	/* a colour: the progression's own, else the ninth if the scale has it */
	int col = -1;
	for (int b = 0; b < 12 && col < 0; b++) {
		const int pc = (chord_pc[0] + b) % 12;
		if ((colour_mask >> pc) & 1u)
			col = pc;
	}
	if (col < 0 && prog_x == 0 && in_scale((chord_pc[0] + 2) % 12))
		col = (chord_pc[0] + 2) % 12;
	if (col >= 0 && n < 4)
		pcs[n++] = col;
	const int lo = base - 7, hi = base + 10;           /* D3 to G4 at home */
	const int center = c->glide_note > 0.0f ? (int)c->glide_note : base;
	int notes[4], sum = 0;
	for (int k = 0; k < n; k++) {
		notes[k] = place(pcs[k], (float)center, lo, hi > lo + 11 ? hi : lo + 11);
		sum += notes[k];
	}
	for (int i = 1; i < n; i++)
		for (int j = i; j > 0 && notes[j] < notes[j - 1]; j--) {
			const int t = notes[j];
			notes[j] = notes[j - 1];
			notes[j - 1] = t;
		}
	c->glide_note = (float)sum / (float)n;             /* (the voicing's centre, for the next) */
	if (damp)
		for (int i = 0; i < 4; i++)
			if (sounding(&c->v[i]) && !c->v[i].mnote)
				c->v[i].hold = 0.05f * (float)i;          /* the damper, a breath behind the new chord */
	for (int k = 0; k < n; k++)
		c->hq[k] = (int8_t)notes[k];
	c->hq_n = (uint8_t)n;
	c->hq_i = 0;
	c->hq_t = 0.0f;
	c->hq_dt = 0.035f + 0.035f * rnd();
	c->hq_vel = vel;
}
/* ---- D: the bass as a fretless's, in lines after city pop's players: the root and its octave,
 * the fifth, a ghosted root, the third, a step into the next chord's root; a long note now and then
 * slid into from a step below, and a vibrato swelling on a held one (bass_control); the chord's
 * push met (played with it, and not again on the bar). A line a bar, kept two or four. R the root,
 * r it ghosted, O the octave (o short), F the fifth, T the third, S the root slid into, A a step into
 * the next chord's root (if it changes on the bar; else the fifth); '-' held, '.' let go.
 * lpos[0] pushed, lpos[1] the line, lpos[2] its bars left ---- */
static const char *const DB_LINE[8] = {
	"S-------------.A",   /* 0 the ballad: a bar's root, a step into the next */
	"R-------F-----.A",   /* 1 two-feel */
	"R-----F-------..",   /* 2 the and of 2, held over */
	"R--r--O---------",   /* 3 3+3, the octave held */
	"R-----.rO-----.A",   /* 4 the and of 2's ghost, the octave on 3 */
	"R------rO-----F.",   /* 5 laid back */
	"R--T--F-O-------",   /* 6 up the chord */
	"R--r--O-R--r--OA",   /* 7 3+3+2, twice */
};
static const uint8_t DB_SPARSE[3] = {0, 1, 2}, DB_MID[5] = {1, 2, 3, 4, 5}, DB_FULL[5] = {3, 4, 5, 6, 7};
static void dbass_fire(chan *c, int ch, int note, float vel, float gate, float slide_from, float glide)
{
	nvoice *v = &c->v[0];
	if (cp2_on && !cp2_fretless)
		slide_from = glide = 0.0f;                     /* (City Pop II: a fretted bass doesn't slide) */
	c->target_note = ivl_note(ch, (float)note);
	if (slide_from > 0.0f)
		c->glide_note = ivl_note(ch, slide_from);      /* (from there, gliding) */
	else if (glide <= 0.0f || c->glide_note < 0.0f)
		c->glide_note = c->target_note;                /* (a fretted note: on it at once) */
	c->hq_t = glide;
#ifdef GL_NOTE_TRACE
	if (glide > 0.0f)
		note_trace(ch, (float)note, vel, 2);          /* (a slide: traced as such, then as a note) */
#endif
	nv_trigger(v, (float)note, vel, 0.5f, 0);
	v->t = 0.0f;
	v->hold = gate;
	c->glow = vel;
	c->last_note = note;
}
/* ---- City Pop II: the bass as the melodic engine (the guide's word): a line a bar through the
 * chord (up or down its tones, a passing note of the scale now and then), the bar's first on the root
 * or now and then the chord's third or fifth, its last a step into the next chord's root when the
 * chord changes (a fretless sliding off it), in rhythms by section; the push met; the drop: out for
 * half a bar, then three notes up into the next section. lpos[1] the rhythm, [2] its bars left, [3]
 * the walk (0 up) ---- */
static const char *const MB_RHY[10] = {
	"x---x---x---x---",   /* 0 walking quarters (the guide's C E G A) */
	"x-----x-x---x-g-",   /* 1 */
	"x--g--x---x-x---",   /* 2 */
	"x-----x---x---x-",   /* 3 dotted quarters */
	"x-------x-----x-",   /* 4 a ballad's */
	"x--x----x-x--x--",   /* 5 busier */
	"x-----g-x---x---",   /* 6 */
	"x--x--x-----x-x-",   /* 7 3+3+2 */
	"x-o-x-o-x-o-x-o-",   /* 8 disco's octaves */
	"x---------------",   /* 9 a drift's: a bar long */
};
static const uint8_t MB_SET[F_NK][4] = {{4, 4, 3, 3}, {3, 6, 4, 1}, {0, 1, 2, 7}, {1, 2, 5, 7}, {3, 6, 1, 4}, {0, 5, 7, 2}, {2, 5, 7, 1}, {4, 3, 6, 4}, {4, 4, 4, 4},
                                        {9, 9, 4, 9}, {0, 1, 3, 7}, {9, 9, 9, 9}, {1, 2, 5, 7}, {3, 6, 1, 4}, {5, 7, 2, 1},
                                        {4, 3, 6, 4}, {5, 7, 1, 2}, {9, 9, 9, 9}, {4, 4, 3, 3}, {0, 0, 3, 0}, {1, 2, 0, 3}, {1, 2, 5, 7}, {1, 2, 0, 3}, {9, 9, 9, 9},
                                        {4, 3, 6, 4}, {4, 4, 3, 3}, {9, 9, 9, 9}, {9, 9, 9, 9},
                                        {0, 1, 3, 7}, {1, 2, 5, 7}, {9, 9, 9, 9}, {9, 9, 9, 9}, {9, 9, 9, 9}, {9, 9, 9, 9}, {9, 9, 9, 9}};
/* C's bass solo (the bass guitar's and the upright's), in phrases: a bar's rhythm from a few with
 * rests in them (a different one each bar), a short shape within a fifth or so from a chord tone
 * (rising, an arch, falling then up, a turn), its last note held and a question (the chord's fifth, its
 * seventh or the ninth, reached upward); the last bar two notes, the second the question, held */
static uint16_t f2_bs_mask;
static uint8_t f2_bs_ct, f2_bs_j, f2_bs_last;
static int f2_bs_note(chan *c, int s16, int lo, int hi, int *len)
{
	static const uint16_t MO[6] = {0x0015, 0x0049, 0x0150, 0x010D, 0x1051, 0x0154};
	static const int8_t CT[4][4] = {{1, 1, 2, 1}, {2, 1, -1, -1}, {-1, -1, 3, 1}, {1, -1, 2, -1}};
	const int bars = f2_form()[f2_s].bars, lastbar = f2_bar + 1 >= bars;
	if (s16 == 0) {
		uint8_t m = (uint8_t)rndi(6);
		if (m == f2_bs_last)
			m = (uint8_t)((m + 1) % 6);
		f2_bs_last = m;
		if (f2_bar == 0)
			m = (uint8_t)(rnd() < 0.5f ? 2 : 5);       /* (its first phrase starting late, after the moment's last notes) */
		f2_bs_mask = lastbar ? 0x0011 : MO[m];
		f2_bs_ct = (uint8_t)rndi(4);
		f2_bs_j = 0;
	}
	if (!((f2_bs_mask >> s16) & 1))
		return 0;
	int nx = s16 + 1;
	while (nx < 16 && !((f2_bs_mask >> nx) & 1))
		nx++;
	const int lastn = nx >= 16;
	*len = lastn ? (lastbar ? 10 : 5) : (nx - s16 > 3 ? 3 : nx - s16);
	int note;
	if (f2_bs_j == 0)
		note = place(chord_pc[rndi(chord_n)], (float)(c->last_note > lo && c->last_note < hi ? c->last_note : (lo + hi) / 2), lo, hi - 5);
	else
		note = scale_step(c->last_note, CT[f2_bs_ct][(f2_bs_j - 1) & 3]);
	if (lastn && f2_bs_j) {
		/* the question: the fifth, the seventh or the ninth, reached upward */
		const float u = rnd();
		const int q = u < 0.4f ? chord_pc[2 % chord_n] : chord_n > 3 && u < 0.7f ? chord_pc[3] : (chord_pc[0] + 2) % 12;
		int t = place(q, (float)c->last_note + 2.0f, lo, hi);
		if (t <= c->last_note && t + 12 <= hi)
			t += 12;
		note = t;
	}
	if (note > hi)
		note -= 12;
	if (note < lo)
		note += 12;
	f2_bs_j++;
	return note;
}
/* C's bass solo on the upright, in the same phrases */
static int f2_upright_solo(chan *c, int ch, int b, int base, float beat)
{
	if (cp2_c && cp2_kind == F_KIME) {
		int e;
		if (f2_kime_hit(b, &e))                        /* (kime: the root on each of the hook's onsets, loud on its own, the last held) */
			upright_note(c, ch, place(chord_pc[0], (float)base, base - 5, base + 7), e == 1 ? 0.8f : 0.45f,
			             (f2_kime_mask() >> (b + 1) ? (f2_kfill ? 0.4f : 0.9f) : 0.25f * (float)(16 - b)) * beat);
		return 1;
	}
	if (cp2_glue && cp2_kind == F_UNI)
		return 1;
	if (cp2_c && (cp2_kind == F_WASH || f2_dubk(cp2_kind) || cp2_kind == F_CASC)) {
		if (b == 0)                                    /* (the wash, dub: the root each bar, held) */
			upright_note(c, ch, place(chord_pc[0], (float)base, base - 5, base + 7), 0.7f, 3.8f * beat);
		return 1;
	}
	if (!cp2_c || cp2_kind != F_BSOLO)
		return 0;
	int len;
	const int note = f2_bs_note(c, b, base + 2, base + 14, &len);
	if (note) {
		upright_note(c, ch, note, (cp2_dplus ? 0.26f : 0.36f) + 0.1f * rnd(), 0.23f * (float)len * beat);   /* (softer: up there the upright carries; D+ softer still) */
		c->last_note = note;
	}
	return 1;
}
/* C's bass solo: up in its register, a rhythm a bar (the busier ones), the line walking the scale
 * from a chord tone, turning at the edges, its bar's last note a step into the next chord's root */
static void f2_bass_solo(chan *c, int ch, int s16, float st, int base)
{
	int len;
	const int note = f2_bs_note(c, s16, base + 3, base + 15, &len);
	if (note)
		dbass_fire(c, ch, note, cp2_dplus ? (f2_bs_j == 1 ? 0.6f : 0.42f + 0.16f * rnd()) : f2_bs_j == 1 ? 0.8f : 0.64f + 0.1f * rnd(), st * (float)len * 0.92f, 0.0f, 0.0f);
}
static void mbass_step(chan *c, int ch, int s16, float st, int base, int root)
{
	if (cp2_c && cp2_kind == F_BSOLO) {
		f2_bass_solo(c, ch, s16, st, base);
		return;
	}
	if (cp2_c && cp2_kind == F_KIME) {
		int e;
		if (f2_kime_hit(s16, &e)) {                    /* (kime: the root on each of the hook's onsets, loud on its own hits; held
		                                                * to the next with the drone, the last through the bar) */
			const uint16_t m = f2_kime_mask();
			int nx = s16 + 1;
			while (nx < 16 && !((m >> nx) & 1))
				nx++;
			dbass_fire(c, ch, root, e == 1 ? 0.92f : 0.52f, st * (nx >= 16 ? (float)(16 - s16) : !f2_kfill ? (float)(nx - s16) : 1.6f), 0.0f, 0.0f);
		}
		return;
	}
	if (cp2_glue && cp2_kind == F_UNI)
		return;                                        /* (the unison: the lead's notes, from f2_unison) */
	const int lo = base - 7, hi = base + 9;
	if (s16 == 0) {
		c->seen_chord = chord_count;
		const int pushed = c->lpos[0];
		c->lpos[0] = 0;
		if (c->lpos[2])
			c->lpos[2]--;
		if (!c->lpos[2]) {
			int t = MB_SET[(cp2_dplus && cp2_kind == F_DRIFT && f2_form()[f2_next()].kind == F_BUILD &&
			                (f2_bar + 1) * 4 > f2_form()[f2_s].bars * 3 ? F_BUILD : cp2_kind) % F_NK][rndi(4)];   /* (D+: the build's rhythms in a drift's last quarter) */
			if (gl_tempo_bpm(P.g[GP_TEMPO]) < 92.0f && (t == 5 || t == 7))
				t = 3;                                    /* (a ballad: nothing busy) */
			if (cp2_disco && cp2_kind != F_BREAK && cp2_kind != F_RING && cp2_kind != F_INTRO && cp2_kind != F_DRIFT && cp2_kind != F_PAUSE && cp2_kind != F_DSOLO && cp2_kind != F_WASH)
				t = 8;
			c->lpos[1] = (uint8_t)t;
			c->lpos[2] = 2;
			c->lpos[3] = (uint8_t)(rnd() < 0.65f ? 0 : 1);
		}
		if (pushed)
			return;                                       /* (the push's root, tied over the bar) */
	}
	if (cp2_drop && s16 >= 8) {
		if (s16 == 8 && c->v[0].hold > 0.02f)
			c->v[0].hold = 0.02f;                         /* the drop: out for half a bar */
		if (s16 < 13)
			return;
		const int tgt = place(f2_next_root(), (float)base, lo, hi);
		dbass_fire(c, ch, scale_step(tgt, s16 - 16), 0.66f, st * 0.9f, 0.0f, 0.0f);   /* then up into it */
		if (s16 == 15)
			c->hq_dt = 0.06f;
		return;
	}
	const char *L = MB_RHY[c->lpos[1] % 10u];
	const char e = L[s16];
	if (e == '-' || e == '.')
		return;
	int len = 1, after = 0;
	while (s16 + len < 16 && L[s16 + len] == '-')
		len++;
	for (int j = s16 + 1; j < 16; j++)
		if (L[j] != '-' && L[j] != '.')
			after++;
	const int last = c->last_note > 0 ? c->last_note : root;
	int note = root;
	float vel = 0.7f, glide = 0.0f;
	if (e == 'o') {
		note = root + 12;
		vel = 0.55f;
	} else if (e == 'g') {
		note = rnd() < 0.5f ? root + 12 : last;
		vel = 0.45f;
	} else if (s16 == 0) {
		const float u = rnd();
		note = u < 0.84f || cp2_kind == F_CHORUS ? root : place(chord_pc[u < 0.92f ? 1 : 2 % chord_n], (float)root + 4.0f, lo, hi);
		vel = 0.82f;
		glide = c->hq_dt;                                 /* (off a step into it: sliding, on a fretless) */
		c->hq_dt = 0.0f;
	} else if (!after && f2_push_due()) {
		const int nx = place(f2_next_root(), (float)last, lo, hi);
		const float u = rnd();
		note = u < 0.6f ? nx - 1 : u < 0.85f ? nx + 1 : scale_step(nx, -1);
		vel = 0.62f;
		c->hq_dt = cp2_c ? 0.035f : 0.07f;
	} else {
		const int up = c->lpos[3] == 0;
		int best = -1;
		for (int d = 1; d <= 7; d++) {
			const int x = up ? last + d : last - d;
			if ((chord_mask >> (((x % 12) + 12) % 12)) & 1u) {
				best = x;
				break;
			}
		}
		if (best < lo - 2 || best > hi + 3) {
			c->lpos[3] ^= 1u;                             /* (at the edge of its range: the other way) */
			best = place(chord_pc[rndi(chord_n)], (float)last, lo, hi);
		}
		note = len <= 2 && rnd() < 0.3f ? scale_step(last, up ? 1 : -1) : best;
		vel = 0.68f;
	}
	dbass_fire(c, ch, note, vel * (0.94f + 0.08f * rnd()), (float)len * st * (e == 'g' || e == 'o' ? 0.5f : 0.92f), 0.0f, glide);
}
static void dbass_step(chan *c, int ch, uint32_t step, float act, int base)
{
	const int s16 = (int)(step & 15u);
	const float st = 15.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
	const int lo = base - 6, hi = base + 6;
	const int root = place(chord_pc[0], (float)base, lo, hi);
	const int own = cp2_glue && (cp2_kind == F_BSOLO || cp2_kind == F_KIME || cp2_kind == F_UNI);
	if (own) {
		c->seen_chord = chord_count;                   /* (C+'s solo, kime, unison: their own notes, no push) */
		c->lpos[0] = 0;
	}
	if (s16 && c->seen_chord != chord_count) {
		/* the push: the new root now, held over the bar */
		c->seen_chord = chord_count;
		c->lpos[0] = 1;
		dbass_fire(c, ch, root, 0.82f, (float)(16 - s16 + 6) * st, 0.0f, c->hq_dt);
		c->hq_dt = 0.0f;
		return;
	}
	if (s16 && c->lpos[0])
		return;                                        /* (the rest of a pushed bar: the root held) */
	if (cp2_on) {
		mbass_step(c, ch, s16, st, base, root);
		return;
	}
	if (s16 == 0) {
		c->seen_chord = chord_count;
		if (c->lpos[2])
			c->lpos[2]--;
		if (!c->lpos[2]) {
			const float a = 0.6f * ph_p + 0.4f * act;
			c->lpos[1] = a < 0.52f ? DB_SPARSE[rndi(3)] : a < 0.75f ? DB_MID[rndi(5)] : DB_FULL[rndi(5)];
			c->lpos[2] = (uint8_t)(rnd() < 0.6f ? 2 : 4);
		}
	}
	const char *L = DB_LINE[c->lpos[1] & 7u];
	const char e = L[s16];
	if (e == '-' || e == '.')
		return;
	if (s16 == 0 && c->lpos[0]) {
		c->lpos[0] = 0;                                /* (pushed: the root already sounding, tied over) */
		if (e == 'R' || e == 'S')
			return;
	}
	int len = 1;
	while (s16 + len < 16 && L[s16 + len] == '-')
		len++;
	const int ghost = e == 'r' || e == 'o';
	const float gate = (float)len * st * (ghost ? 0.5f : 0.92f);
	int note = root;
	float vel = 0.82f, from = 0.0f, glide = 0.0f;
	switch (e) {
	case 'r': vel = 0.45f; break;
	case 'O': note = root + 12; vel = 0.7f; break;
	case 'o': note = root + 12; vel = 0.5f; break;
	case 'F': note = place((chord_pc[0] + 7) % 12, (float)root + 3.0f, lo, hi + 5); vel = 0.7f; break;
	case 'T': note = place(chord_pc[1], (float)root + 2.0f, lo, hi + 5); vel = 0.68f; break;
	case 'S': vel = 0.85f; from = (float)(root - 2); glide = 0.12f; break;
	case 'A':
		if (prog_bars + 1 >= prog_bars_of()) {
			/* a step into the next chord's root, from below (or above), the next note sliding off it */
			const int nx = place(prog_next_root(), (float)root, lo, hi);
			note = rnd() < 0.7f ? nx - 1 : nx + 1;
			c->hq_dt = cp2_c ? 0.035f : 0.07f;         /* (its glide, for the note it leads to) */
		} else
			note = place((chord_pc[0] + 7) % 12, (float)root, lo, hi);
		vel = 0.62f;
		break;
	default: break;
	}
	if (e != 'A' && c->hq_dt > 0.0f) {
		glide = c->hq_dt;                              /* (off the step before: sliding into it) */
		c->hq_dt = 0.0f;
	}
	dbass_fire(c, ch, note, vel * (0.94f + 0.08f * rnd()), gate, from, glide);
}
/* ---- D: the Rhodes comping in sixteenths, a pattern kept two bars (lpos[1], lpos[2] its bars
 * left): the chord struck where the arc lets it, off the beat more as it fills; a new chord struck
 * when it comes, early (pushed) or on the bar, and a pushed one not again on the bar (lpos[0]) ---- */
static const uint16_t DR_COMP[9] = {
	0x0001,   /* 1 */
	0x0401,   /* 1, the and of 3 */
	0x0404,   /* the and of 1, the and of 3 */
	0x0841,   /* 1, the and of 2, the a of 3 */
	0x0408,   /* the a of 1, the and of 3 */
	0x4040,   /* the and of 2, the and of 4 */
	0x0081,   /* 1, the a of 2 */
	0x0000,   /* (7: none) */
	0x0041,   /* 1, the and of 2 (stop-time) */
};
static const uint8_t DR_SPARSE[3] = {0, 0, 1}, DR_MID[4] = {0, 1, 2, 6}, DR_FULL[4] = {2, 3, 4, 5};
static const uint8_t F2_DR[F_NK][4] = {{0, 0, 6, 1}, {0, 1, 6, 0}, {1, 2, 3, 6}, {2, 3, 4, 5}, {1, 6, 3, 0}, {1, 3, 6, 2}, {0, 0, 0, 0}, {0, 1, 0, 6}, {7, 7, 7, 7},
                                       {0, 0, 0, 0}, {0, 1, 6, 1}, {7, 7, 7, 7}, {8, 8, 8, 8}, {1, 6, 0, 1}, {1, 3, 6, 2},
                                       {0, 1, 6, 0}, {7, 7, 0, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}, {1, 3, 6, 2}, {1, 3, 6, 2}, {1, 3, 6, 2}, {7, 7, 7, 7},
                                       {7, 7, 0, 7}, {0, 0, 6, 0}, {7, 7, 7, 7}, {7, 7, 7, 7},
                                       {1, 6, 3, 2}, {1, 3, 6, 2}, {7, 7, 7, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}};   /* (City Pop II, by section; 7 none, 8 stop-time) */
static const uint8_t F2_DR_B[F_NK][4] = {{0, 0, 0, 6}, {0, 0, 0, 6}, {0, 1, 6, 1}, {1, 2, 6, 0}, {0, 0, 1, 0}, {1, 6, 0, 1}, {0, 0, 0, 0}, {0, 0, 0, 0}, {7, 7, 7, 7},
                                         {0, 0, 0, 0}, {0, 1, 6, 1}, {7, 7, 7, 7}, {8, 8, 8, 8}, {1, 6, 0, 1}, {1, 3, 6, 2},
                                         {0, 1, 6, 0}, {7, 7, 0, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}, {1, 3, 6, 2}, {1, 3, 6, 2}, {1, 3, 6, 2}, {7, 7, 7, 7},
                                       {7, 7, 0, 7}, {0, 0, 6, 0}, {7, 7, 7, 7}, {7, 7, 7, 7},
                                       {1, 6, 3, 2}, {1, 3, 6, 2}, {7, 7, 7, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}};   /* (B: sparser, the chord left ringing) */
static const uint8_t F2_DR_M[F_NK][4] = {{0, 5, 6, 5}, {5, 6, 0, 5}, {5, 2, 6, 5}, {5, 3, 4, 2}, {0, 5, 0, 6}, {5, 6, 4, 0}, {0, 0, 0, 0}, {0, 5, 0, 6}, {7, 7, 7, 7},
                                         {7, 7, 7, 7}, {5, 6, 0, 5}, {7, 7, 7, 7}, {8, 8, 8, 8}, {5, 6, 0, 5}, {5, 2, 4, 5},
                                         {5, 6, 0, 5}, {7, 7, 5, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}, {5, 2, 6, 5}, {5, 2, 6, 5}, {5, 2, 6, 5}, {7, 7, 7, 7},
                                         {7, 7, 5, 7}, {5, 6, 0, 5}, {7, 7, 7, 7}, {7, 7, 7, 7},
                                         {5, 6, 0, 5}, {5, 2, 6, 5}, {7, 7, 7, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}, {7, 7, 7, 7}};   /* (B's muted e-piano: the and of 2 and 4) */
static void rhodes_d(chan *c, uint32_t step, float act, int base)
{
	const int s16 = (int)(step & 15u);
	if (f2_comp_glue(c, s16, base - 5, base + 10, 60.0f / gl_tempo_bpm(P.g[GP_TEMPO])))
		return;                                        /* (C's glue: the arpeggio, the solo) */
	if (s16 && c->seen_chord != chord_count) {
		c->seen_chord = chord_count;                   /* the push: struck with it */
		c->lpos[0] = 1;
		rhodes_voicing(c, base, 0.55f + 0.1f * rnd(), 1);
		return;
	}
	if (s16 == 0) {
		if (c->lpos[2])
			c->lpos[2]--;
		if (!c->lpos[2]) {
			const float a = 0.6f * ph_p + 0.4f * act;
			c->lpos[1] = cp2_on ? (cp2_epm ? F2_DR_M : cp2_b ? F2_DR_B : F2_DR)[cp2_kind % F_NK][rndi(4)] : a < 0.52f ? DR_SPARSE[rndi(3)] : a < 0.75f ? DR_MID[rndi(4)] : DR_FULL[rndi(4)];
			c->lpos[2] = 2;
		}
		if (c->lpos[0]) {
			c->lpos[0] = 0;
			c->seen_chord = chord_count;
			return;                                    /* (pushed: still ringing) */
		}
		if (c->seen_chord != chord_count) {
			c->seen_chord = chord_count;
			rhodes_voicing(c, base, 0.55f + 0.12f * rnd(), 1);
			return;
		}
	}
	if (cp2_on && s16 == 15 && !d_push && f2_push_due() && rnd() < 0.5f) {
		for (int i = 0; i < 4; i++)                    /* City Pop II: a little gap before the chord lands */
			if (sounding(&c->v[i]) && !c->v[i].mnote)
				c->v[i].hold = 0.02f * (float)(i + 1);
		return;
	}
	if (c->lpos[1] < 9u && ((DR_COMP[c->lpos[1]] >> s16) & 1u)) {
		rhodes_voicing(c, base, (cp2_epm ? 0.5f : 0.36f) + 0.12f * rnd(), 0);
		if (cp2_b)
			c->hq_dt = 0.006f;                         /* (B: a chord, not a roll) */
	}
}
/* ---- D: the harmonica's phrases in sixteenths (in place of ribbon_step's own): the arc's rhythms,
 * a pickup ahead of the bar about half the times one fits, else a start on the bar or just after
 * it; through the short notes a run or a turn, the last note a chord tone; a long one now and then
 * bent up into from a semitone under (ribbon_control); each note a steady touch behind the beat,
 * a run's nearer it. loop[1] the lengths, hq the notes, lpos[0] bars of rest to come ---- */
static void ribbon_step_d(chan *c, int ch, uint32_t step, float act, int base)
{
	const float st = 15.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
	int hook = 0;
	if (cp2_on) {
		base += cp2_reg;                               /* (City Pop II: the section's register; its hook on the bar) */
		if (cp2_hook && (step & 15u) == 0u) {
			cp2_hook = 0;
			hook = 1;
			c->hq_i = c->hq_n;
			c->arp_i = 0;
			c->lpos[0] = 0;
		}
	}
	if (c->arp_i) {
		c->arp_i--;
		return;
	}
	if (c->hq_i >= c->hq_n) {
		if ((step & 15u) || !playing)
			return;
		if (c->lpos[0]) {
			c->lpos[0]--;
			return;
		}
		ph_p = c_int();
		const int8_t *r = hook ? f2_hk_rh : ph_p < 0.35f ? PD_LOW[rndi(PD_NLOW)] :
		                  rnd() < (ph_p > 0.62f ? 0.7f : (ph_p - 0.35f) * 2.5f) ? PD_TOP[rndi(PD_NTOP)] : PD_MID[rndi(PD_NMID)];
		int n = 0;
		while (n < (hook ? f2_hk_n : 5) && r[n]) {
			c->loop[1][n] = r[n];
			n++;
		}
		const float w = rnd();
		const int dir = w < 0.45f ? 1 : -1, turn = w > 0.8f;
		static const int8_t TURN[5] = {1, -1, -1, 1, 1};
		const int lo = base - 5, hi = base + 9;
		int cur = place(chord_pc[rndi(chord_n)], (float)(c->last_note > 0 ? c->last_note : base + 2), lo, hi), j = 0;
		for (int k = 0; k < n; k++) {
			if (k) {
				int sp;
				if (hook)
					sp = f2_hk_ct[k];                    /* (the hook's own shape) */
				else if (r[k - 1] <= 4)
					sp = turn ? TURN[j++ % 5] : dir;
				else
					sp = (cur > base + 5 ? -1 : cur < base - 2 ? 1 : (rnd() < 0.5f ? -1 : 1)) * (rnd() < 0.7f ? 1 : 2);
				cur = scale_step(cur, sp);
				if (cur > hi + 2)
					cur -= 12;
				else if (cur < lo - 2)
					cur += 12;
				if (k == n - 1)
					cur = nearest_chord(cur);           /* the phrase ends on a chord tone */
			}
			c->hq[k] = (int8_t)cur;
		}
		c->last_note = cur;
		c->hq_n = (uint8_t)n;
		c->hq_i = 0;
		c->lpos[0] = (uint8_t)((ph_p > 0.7f ? rndi(2) : ph_p < 0.35f ? 1 + rndi(3) : rndi(3)) + (act < 0.3f ? 1 : 0));
		int pre = 0, k = 0;
		while (k < n - 1 && r[k] < 12)
			pre += r[k++];
		const int off = hook ? 0 : k > 0 && pre <= 12 && !(pre & 1) && rnd() < 0.45f ? 16 - pre / 2 : PD_OFF[rndi(8)];
		c->lpos[1] = 0;
		if (off > 0) {
			c->arp_i = (uint8_t)(off - 1);
			return;
		}
	}
	/* (lengths in thirty-seconds: lpos[1] this note's half a sixteenth late) */
	const int d = c->loop[1][c->hq_i], last = c->hq_i + 1 == c->hq_n, half = c->lpos[1];
	c->echo_note = (float)c->hq[c->hq_i];
	c->echo_vel = (d <= 2 ? 0.62f : d <= 6 ? 0.7f : 0.8f) * (0.95f + 0.1f * rnd());
	c->hq_dt = (float)d * st * 0.5f * (last ? 0.9f : 1.05f);
	c->echo_at = 0.022f * (d <= 4 ? 0.5f : 1.0f) + 0.006f * (rnd() - 0.5f) + 0.003f + (half ? 0.5f * st : 0.0f);
#ifdef GL_NOTE_TRACE
	tr_nom[ch] = (float)step_n + (half ? 0.5f : 0.0f);
#endif
	c->hq_vel = !cp2_c && d >= 16 && rnd() < 0.35f ? 1.0f : 0.0f;   /* (C: no bends) */
	if (cp2_on && cp2_throw && last && d >= 24)
		cp2_thr[ch] = 6.0f * st;                       /* City Pop II: the phrase's end thrown into the echo */
	if (cp2_b && last && !conv.pending && rnd() < 0.7f) {
		/* City Pop II's B: the harmonica's phrase handed to the responder, as the noir songs' leads
		 * do, and a bar more of rest while it answers */
		const int n = c->hq_n < 6 ? c->hq_n : 6;
		conv.n = (uint8_t)n;
		for (int k = 0; k < n; k++)
			conv.notes[k] = c->hq[k];
		conv.pending = 1;
		c->lpos[0]++;
	}
	c->hq_i++;
	const int t32 = half + d;
	c->lpos[1] = (uint8_t)(t32 & 1);
	c->arp_i = (uint8_t)(t32 / 2 - 1);
}
/* ================================================================ two more voices (City Pop II's B) */
/* ---- a responder's answer (the Guitar, the Prophet), as the noir songs' Rhodes answers: the call's
 * last notes (three at most) into its register, an eighth or a beat apart; in B on the next beat, so
 * it sits under the lead's last note. Queued in hq (hq_dt apart, hq_vel; target_note the notes'
 * length, arp_dir 1 muted) ---- */
static void voice_queue(chan *c, const int *nt, int n, float gap, float vel, float len, int muted)
{
	for (int k = 0; k < n; k++)
		c->hq[k] = (int8_t)nt[k];
	c->hq_n = (uint8_t)n;
	c->hq_i = 0;
	c->hq_t = 0.025f;                                  /* (a touch behind the beat) */
	c->hq_dt = gap;
	c->hq_vel = vel;
	c->target_note = len;
	c->arp_dir = (uint8_t)muted;
}
static int resp_answer(chan *c, int ch, int s16, int lo, int hi, float gap, float vel, float len)
{
	const int m = ph_piece < 40 ? ph_piece : 0;
	if (!(ph_style == 2 && m > 0 && ch == C_RESP[m] && conv.pending && c->hq_i >= c->hq_n))
		return 0;
	if (cp2_b ? (s16 & 3) != 0 : s16 != 0)
		return 0;
	conv.pending = 0;
	const int n = conv.n < 3 ? conv.n : 3, from = conv.n - n;
	int nt[3];
	for (int k = 0; k < n; k++) {
		int x = conv.notes[from + k];
		while (x > hi)
			x -= 12;
		while (x < lo)
			x += 12;
		nt[k] = x;
	}
	voice_queue(c, nt, n, gap, vel, len, 0);
	return 1;
}
static void hand_shape(chan *c, int lo, int hi, int *nt);
/* C's glue on the comping voice (the guitar, the Rhodes), through its queue: the wash (its chords
 * long and rolled), the arpeggio (four
 * sixteenths a beat up or down the chord, climbing an octave in its second bar, softer as it goes);
 * the solo (a phrase a bar: the hook's rhythm and shape, an answer off the beat, a run, two long
 * notes; each ending on a chord tone) */
static int f2_comp_glue(chan *c, int s16, int lo, int hi, float beat)
{
	const int k = cp2_kind;
	if (!cp2_c || (k != F_ARP && k != F_CSOLO && k != F_WASH && !f2_dubk(k) && k != F_KIME && k != F_UNI && k != F_CASC))
		return 0;
	if (k == F_UNI)
		return 1;                                      /* (the unison: it plays the lead's notes, nothing of its own) */
	int nt[6];
	if (k == F_WASH) {
		/* the wash: a long chord slowly rolled on each beat, the off ones softer, into the reverb (a
		 * guitar's dies away within a beat or two); halfway through its last bar the Prophet takes over,
		 * swelling into the drift */
		if (!(s16 & 3) && (s16 < 8 || f2_bar + 1 < f2_form()[f2_s].bars)) {
			c->seen_chord = chord_count;
			hand_shape(c, lo, hi, nt);
			voice_queue(c, nt, 3, 0.07f, s16 == 0 ? 0.5f : s16 == 8 ? 0.42f : 0.32f, 6.0f, 0);
		}
		return 1;
	}
	if (k == F_DUB2 || k == F_DUB3 || k == F_DUB4) {
		/* one drop: short skanks on every off-beat eighth; dub space: one long chord a bar; the throw: a
		 * stab on 2 every other bar. All into the echo */
		const int hit = k == F_DUB2 ? (s16 & 3) == 2 : k == F_DUB3 ? s16 == 0 : s16 == 4 && !(f2_bar & 1);
		if (hit) {
			hand_shape(c, lo, hi, nt);
			voice_queue(c, nt, 3, k == F_DUB3 ? 0.05f : 0.006f, k == F_DUB2 ? 0.36f : 0.44f,
			            k == F_DUB2 ? 0.12f : k == F_DUB3 ? 0.7f * beat : 0.2f, 0);
		}
		return 1;
	}
	if (k == F_DUB) {
		/* dub: a short chord on 2 and 4, thrown into the echo */
		if (s16 == 4 || s16 == 12) {
			hand_shape(c, lo, hi, nt);
			voice_queue(c, nt, 3, 0.006f, f2_bar ? 0.5f : 0.36f, 0.18f, 0);
		}
		return 1;
	}
	if (k == F_KIME) {
		/* kime: a chord on each of the hook's onsets, loud on its own hits, soft on the others; between
		 * them either the chords held (a drone) or a soft arpeggio, a chord tone each eighth */
		int e;
		const int hit = f2_kime_hit(s16, &e);
		const int last = !(f2_kime_mask() >> (s16 + 1));
		if (hit) {
			hand_shape(c, lo, hi, nt);
			voice_queue(c, nt, 3, 0.006f, e == 2 ? 0.72f : 0.34f, !f2_kfill ? 1.6f * beat : last ? 2.5f * beat : 0.3f, 0);
		} else if (f2_kfill && !(s16 & 1) && c->hq_i >= c->hq_n) {
			hand_shape(c, lo + 5, hi + 5, nt);
			int a = nt[(s16 >> 1) % 3];
			voice_queue(c, &a, 1, 0.1f, 0.22f, 0.45f * beat, 0);
		}
		return 1;
	}
	if (k == F_CASC) {
		/* the cascade: a descending arpeggio over the bass's drone, two octaves of the chord a bar in
		 * triplet quarters, thrown into the echo; its last bar slower, four notes */
		if (s16 == 0) {
			hand_shape(c, lo, hi, nt);
			const int lastb = f2_bar + 1 >= f2_form()[f2_s].bars, top = f2_bar ? 12 : 19;
			int a[6];
			for (int j = 0; j < 6; j++)
				a[j] = nt[2 - (j % 3)] + (j < 3 ? top : top - 12);
			for (int j = 0; j < 6; j++)
				while (a[j] > hi + 14)
					a[j] -= 12;
			voice_queue(c, a, lastb ? 4 : 6, (lastb ? 1.0f : 0.667f) * beat, f2_bar == 0 ? 0.34f : lastb ? 0.32f : 0.44f, 1.3f * beat, 0);   /* (in softly, out softly) */
		}
		return 1;
	}
	if (c->hq_i < c->hq_n)
		return 1;
	if (k == F_ARP) {
		/* three bars, up and back down: eighths into sixteenths, the second bar an octave higher in its
		 * second half, sixteenths into eighths falling; louder to the middle, softer to the end */
		if (s16 & 3)
			return 1;
		const float pos = ((float)(f2_bar * 16 + s16) + 2.0f) / 48.0f;
		const int n8 = (f2_bar == 0 && s16 < 8) || (f2_bar == 2 && s16 >= 8);
		const int up = f2_bar == 2 ? 0 : !((s16 >> 2) & 1), oct = (f2_bar == 1 && s16 >= 8) || (f2_bar == 2 && s16 < 8) ? 12 : 0;
		hand_shape(c, lo, hi, nt);
		nt[3] = nt[0] + 12;
		int a[4];
		for (int j = 0; j < 4; j++)
			a[j] = nt[up ? j : 3 - j] + oct;
		if (n8) {
			a[1] = a[2];                               /* (eighths: two of the four) */
			voice_queue(c, a, 2, 0.5f * beat, 0.22f + 0.32f * sin_u((uint32_t)(pos * 2147483648.0f)), 0.8f * beat, 0);
		} else
			voice_queue(c, a, 4, 0.25f * beat, 0.22f + 0.32f * sin_u((uint32_t)(pos * 2147483648.0f)), 0.6f * beat, 0);
		return 1;
	}
	if (s16)
		return 1;
	const int b = f2_bar & 3, n = b == 0 ? (f2_hk_n > 2 ? f2_hk_n : 3) : b == 1 ? 3 : b == 2 ? 6 : 2;
	int cur = place(chord_pc[rndi(chord_n)], (float)(c->last_note > 0 ? c->last_note : (lo + hi) / 2 + 3), lo + 3, hi + 3);
	const int dir = cur > (lo + hi) / 2 + 4 ? -1 : 1;
	for (int j = 0; j < n; j++) {
		if (j)
			cur = scale_step(cur, b == 0 ? (f2_hk_ct[j] ? f2_hk_ct[j] : 1) : b == 2 ? dir : b == 1 ? -dir * (1 + (j & 1)) : -dir * 2);
		if (cur > hi + 7)
			cur -= 12;
		else if (cur < lo)
			cur += 12;
		if (j == n - 1)
			cur = nearest_chord(cur);
		nt[j] = cur;
	}
	c->last_note = cur;
	const float gap = b == 2 ? 0.25f * beat : b == 3 ? 2.0f * beat : b == 1 ? beat : 0.5f * beat;
	voice_queue(c, nt, n, gap, 0.52f + 0.06f * rnd(), b == 3 ? 2.0f * beat : 0.9f * gap + 0.05f, 0);
	if (b == 1)
		c->hq_t += 0.5f * beat;                        /* (the answer off the beat) */
	else if (b == 0 && f2_bar == 0 && cp2_glue)
		c->hq_t += beat;                               /* (C+: the first phrase on beat 2, after the moment's last note) */
	return 1;
}
/* three notes of the chord for a guitar's or a synth's hands (its third, seventh, and a colour or
 * the fifth), each near where the last shape sat (glide_note its centre) */
static void hand_shape(chan *c, int lo, int hi, int *nt)
{
	int pcs[3] = {chord_pc[1], chord_n > 3 ? chord_pc[3] : chord_pc[0], chord_pc[2 % chord_n]};
	for (int b = 0; b < 12; b++) {
		const int pc = (chord_pc[0] + b) % 12;
		if ((colour_mask >> pc) & 1u) {
			pcs[2] = pc;
			break;
		}
	}
	const int center = c->glide_note > 0.0f ? (int)c->glide_note : (lo + hi) / 2;
	int sum = 0;
	for (int k = 0; k < 3; k++) {
		nt[k] = place(pcs[k], (float)center, lo, hi);
		sum += nt[k];
	}
	for (int i = 1; i < 3; i++)
		for (int j = i; j > 0 && nt[j] < nt[j - 1]; j--) {
			const int t = nt[j];
			nt[j] = nt[j - 1];
			nt[j - 1] = t;
		}
	c->glide_note = (float)sum / 3.0f;
}
/* ---- Guitar: a clean electric guitar, as city pop's session players used it, made as cheaply as
 * still reads as one: a pulse from two saws a hair apart (the pickup's hollow, a chorus's shimmer as
 * they drift), the pick's click, through a two-pole low-pass that closes quickly after the pick
 * (bright, then round; TONE how bright), ringing out (LENGTH) or palm-muted short. CHARACTER: how
 * far apart the saws (the chorus). Played (guitar_step) as a player would: broken chords, a muted
 * chop on the and of 2 and 4 in a chorus, a pushed chord strummed with the push, single notes
 * answering the lead. Per voice: pc pc2 ic ic2 the saws, f1 f2 fk the filter, menv the brightness
 * after the pick, idx the click, pm its noise, ratio 1 muted ---- */
static void guitar_pluck(chan *c, int note, float vel, float len, int muted)
{
	nvoice *v = alloc(c, 4);
	if (!sounding(v))
		make_room(v);
	nv_trigger(v, (float)note, vel, muted ? 1.0f : 0.0f, c->vnext++);
	v->hold = len;
	v->menv = 1.0f;
	v->idx = 0.5f * vel;
	if (!v->pm)
		v->pm = 0x9E3779B9u ^ ((uint32_t)note * 2654435761u);
	c->glow = vel;
}
/* C+'s unison line: each of the lead's notes, the bass an octave or two under it, the comping voice an
 * octave over a low lead or under a high one, together */
#ifdef GL_NOTE_TRACE
int uni_calls;                                         /* (a test build's count of the unison's lead notes) */
#endif
static void f2_unison(int ch, int note, float vel, float hold)
{
	if (!cp2_glue || cp2_kind != F_UNI || ch != 3 || !playing)
		return;
#ifdef GL_NOTE_TRACE
	uni_calls++;
#endif
	chan *b = &CH[1], *k = &CH[2];
	int bn = note, kn = note + (note < 60 ? 12 : -12);
	while (bn > 50)
		bn -= 12;
	while (bn < 36)
		bn += 12;
	while (kn > 76)
		kn -= 12;
	while (kn < 52)
		kn += 12;
	const float h = hold < 0.12f ? 0.12f : hold > 1.5f ? 1.5f : hold;
	if (!cp2_mute[1] && !b->fading) {
		if (b->voice == GV_UPRIGHT)
			upright_note(b, 1, bn, 0.45f + 0.3f * vel, h);
		else if (b->voice == GV_BASS)
			dbass_fire(b, 1, bn, 0.55f + 0.3f * vel, h, 0.0f, 0.0f);
	}
	if (!cp2_mute[2] && !k->fading) {
		if (k->voice == GV_GUITAR)
			guitar_pluck(k, kn, 0.38f + 0.3f * vel, h, 0);
		else if (k->voice == GV_RHODES)
			rhodes_strike(k, kn, 0.32f + 0.3f * vel);
	}
}
static void guitar_control(chan *c, int ch, float dt)
{
	const float tone = eff_tone(ch), len = P.ch[ch][CP_LENGTH], chr = P.ch[ch][CP_CHAR];
	const float sdt = dt * speed, T = expmap(len, 0.8f, 4.0f);
	if (c->hq_i < c->hq_n) {                           /* a strum's next string, or an answer's next note */
		c->hq_t -= sdt;
		if (c->hq_t <= 0.0f) {
			guitar_pluck(c, c->hq[c->hq_i], c->hq_vel * (0.9f + 0.15f * rnd()), c->target_note, c->arp_dir);
			c->hq_i++;
			c->hq_t += c->hq_dt;
		}
	}
	for (int i = 0; i < 4; i++) {
		nvoice *v = &c->v[i];
		if (v->stage == ST_IDLE && v->amp <= 0.0f) {
			v->ainc = 0.0f;
			continue;
		}
		const int muted = v->ratio > 0.5f;
		v->t += sdt;
		if (v->stage == ST_ATT) {
			v->env += sdt / 0.0015f;
			if (v->env >= 1.0f) {
				v->env = 1.0f;
				v->stage = ST_DEC;
			}
		} else if (v->stage == ST_DEC) {
			v->env *= dcoef(muted ? 0.16f : T, sdt);
			v->hold -= sdt;
			if (v->hold <= 0.0f || v->env < 0.0005f)
				v->stage = ST_REL;
		} else if (v->stage == ST_REL) {
			v->env *= dcoef(0.09f, sdt);
			if (v->env < 0.0005f) {
				v->env = 0.0f;
				v->stage = ST_IDLE;
			}
		}
		v->menv *= dcoef(muted ? 0.05f : 0.3f, sdt);
		v->idx *= dcoef(0.012f, sdt);
		const float hz = mtof(v->note) * speed * pbend;
		v->ic = hz_inc(hz);
		v->ic2 = hz_inc(hz * (cp2_c ? 1.0005f : 1.0012f + 0.0025f * chr));   /* (C: the chorus barely: in tune) */
		float fc = hz * (1.4f + (1.5f + 6.0f * tone) * v->menv * (0.5f + 0.5f * v->vel)) * kt_dark(v->note);
		fc = clampf(fc, 120.0f, 4200.0f);
		v->fk = 1.0f - fexp2(-1.4427f * 6.2832f * fc / VSR);
		const float a = v->env * v->vel * 0.6f;
		v->ainc = (a - v->amp) * ctl_inv;
		if (a <= 0.0f && v->amp < 0.0002f)
			v->amp = v->ainc = 0.0f;
	}
}
#ifdef GL_HOST_PADS
/* nb_saw of one less nb_saw of the other: whole numbers but at the corners, where each is smoothed */
static inline float guitar_saws(uint32_t p, uint32_t inc, float per, uint32_t q, uint32_t inc2, float per2)
{
	float s = (float)(((int32_t)(p ^ 0x80000000u) >> 1) - ((int32_t)(q ^ 0x80000000u) >> 1)) * (1.0f / 1073741824.0f);
	if (p + inc < 2u * inc) {
		const float x = (float)(int32_t)p * per;
		s -= x >= 0.0f ? x + x - x * x - 1.0f : x * x + x + x + 1.0f;
	}
	if (q + inc2 < 2u * inc2) {
		const float x = (float)(int32_t)q * per2;
		s += x >= 0.0f ? x + x - x * x - 1.0f : x * x + x + x + 1.0f;
	}
	return s;
}
#endif
static int guitar_render(chan *c, float *A, float *B)
{
	int any = 0;
	for (int i = 0; i < 4; i++) {
		nvoice *v = &c->v[i];
		if (v->amp <= 0.0f && v->ainc <= 0.0f)
			continue;
		any = 1;
		uint32_t pc = v->pc, pc2 = v->pc2;
		const uint32_t ic = v->ic, ic2 = v->ic2;
		float amp = v->amp, y1 = v->f1, y2 = v->f2;
		const float k = v->fk, ai = v->ainc, nz = v->idx;
		const float gl = v->side ? 0.55f : 0.9f, gr = v->side ? 0.9f : 0.55f;
#ifdef GL_HOST_PADS
		const float per = 1.0f / (float)ic, per2 = 1.0f / (float)ic2, agl = 0.6f * gl, agr = 0.6f * gr, nz6 = nz * (1.0f / (0.6f * 2147483648.0f));
		uint32_t nr = v->pm;
		if (nz <= 0.003f) {
			for (uint32_t j = 0; j < VSUB; j++) {
				const float s = guitar_saws(pc, ic, per, pc2 + 0x60000000u, ic2, per2);
				y1 += k * (s - y1);
				y2 += k * (y1 - y2);
				const float y = y2 * amp;
				A[j] += y * agl;
				B[j] += y * agr;
				pc += ic;
				pc2 += ic2;
				amp += ai;
			}
		} else
			for (uint32_t j = 0; j < VSUB; j++) {
				const float s = guitar_saws(pc, ic, per, pc2 + 0x60000000u, ic2, per2) + nz6 * (float)(int32_t)(nr = nr * 1664525u + 1013904223u);
				y1 += k * (s - y1);
				y2 += k * (y1 - y2);
				const float y = y2 * amp;
				A[j] += y * agl;
				B[j] += y * agr;
				pc += ic;
				pc2 += ic2;
				amp += ai;
			}
		v->pm = nr;
#else
		if (nz > 0.0005f)                              /* (the pick's click, only while it lasts) */
			for (uint32_t j = 0; j < VSUB; j++) {
				const float s = 0.6f * (nb_saw(pc, ic) - nb_saw(pc2 + 0x60000000u, ic2)) + nz * nb_noise(&v->pm);
				y1 += k * (s - y1);
				y2 += k * (y1 - y2);
				A[j] += y2 * amp * gl;
				B[j] += y2 * amp * gr;
				pc += ic;
				pc2 += ic2;
				amp += ai;
			}
		else
			for (uint32_t j = 0; j < VSUB; j++) {
				const float s = 0.6f * (nb_saw(pc, ic) - nb_saw(pc2 + 0x60000000u, ic2));
				y1 += k * (s - y1);
				y2 += k * (y1 - y2);
				A[j] += y2 * amp * gl;
				B[j] += y2 * amp * gr;
				pc += ic;
				pc2 += ic2;
				amp += ai;
			}
#endif
		v->pc = pc;
		v->pc2 = pc2;
		v->amp = amp;
		v->f1 = y1;
		v->f2 = y2;
	}
	return any;
}
static void guitar_step(chan *c, int ch, uint32_t step, float act, int base)
{
	const int s16 = (int)(step & 15u);
	const float beat = 60.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
	const int lo = base - 5, hi = base + 10;
	if (resp_answer(c, ch, s16, lo + 2, hi + 4, 0.5f * beat, 0.5f, 0.8f * beat))
		return;
	if (f2_comp_glue(c, s16, lo, hi, beat))
		return;                                        /* (C's glue: the arpeggio, the solo) */
	if (c->hq_i < c->hq_n)
		return;                                        /* (an answer or a strum still going) */
	const int kind = cp2_on ? cp2_kind : -1;
	int nt[3];
	if (s16 && c->seen_chord != chord_count) {         /* a pushed chord: strummed with the push */
		c->seen_chord = chord_count;
		hand_shape(c, lo, hi, nt);
		voice_queue(c, nt, 3, 0.012f, 0.5f, 1.5f * beat, kind == F_CHORUS);
		return;
	}
	const int fresh = c->seen_chord != chord_count;
	if (s16 == 0)
		c->seen_chord = chord_count;
	if (kind == F_RING || kind == F_WASH) {
		if (s16 == 0 && fresh) {
			hand_shape(c, lo, hi, nt);
			voice_queue(c, nt, 3, 0.06f, 0.5f, 6.0f, 0);   /* the last chord, strummed slowly (C's wash: each chord) */
		}
		return;
	}
	if (kind == F_STOPM) {
		if (s16 == 0 || s16 == 6 || s16 == 10) {           /* stop-time: a chord on each hit */
			hand_shape(c, lo, hi, nt);
			voice_queue(c, nt, 3, 0.008f, 0.55f, 0.35f, 0);
		}
		return;
	}
	if (kind == F_CHORUS || kind == F_VAMP || kind == F_RIT || kind == F_KEY || kind == F_FILT || (kind >= F_O34 && kind <= F_O78) || (kind < 0 && act > 0.6f)) {
		/* a chorus: the muted chop on the and of 2 and 4, a chord on a new bar's first */
		if (s16 == 0 && fresh) {
			hand_shape(c, lo, hi, nt);
			voice_queue(c, nt, 3, 0.01f, 0.5f, 2.0f * beat, 0);
		} else if ((cp2_b ? s16 == 14 && rnd() < 0.7f : (s16 == 6 || s16 == 14) && rnd() < 0.85f)) {
			hand_shape(c, lo, hi, nt);                 /* (B: one chop a bar, on the and of 4, at most) */
			voice_queue(c, nt, 3, 0.006f, 0.42f, 0.1f, 1);
		}
		return;
	}
	/* elsewhere: broken chords, quarters in a verse (eighths in a pre-chorus or bridge, halves in an
	 * intro or outro), up and down the shape, now and then one left out */
	int every = kind == F_PRE || kind == F_BRIDGE ? 2 : kind == F_INTRO || kind == F_OUTRO ? 8 : 4;
	if (cp2_b)
		every *= 2;                                    /* (B: half as many: halves in a verse, quarters in a bridge) */
	if (s16 % every || rnd() > (kind < 0 ? 0.3f + 0.6f * act : 0.8f))
		return;
	hand_shape(c, lo, hi, nt);
	static const uint8_t UD[4] = {0, 1, 2, 1};
	guitar_pluck(c, nt[UD[c->arp_i++ & 3u]], 0.42f + 0.08f * rnd(), 1.2f * beat * (float)every * 0.25f + 0.2f, 0);
}
/* ---- Prophet: an analog polysynth's pad and brass (after the Prophet-5 on so many early-80s
 * records), three voices: two saws a little detuned per note (CHARACTER: how far), a two-pole
 * low-pass opening with its own swell (TONE: how far), a slow attack and a long release (LENGTH: how
 * slow); the chord held and moved voice by voice to the nearest notes (common tones kept), a pushed
 * chord early; a chorus's first chord a brassy swell; a fourth voice answering the lead. ratio 1 the
 * brass, 2 the solo voice; menv the filter's swell ---- */
static void prophet_note(chan *c, int ch, nvoice *v, int note, float vel, float hold, float kind)
{
	const float n = ivl_note(ch, (float)note);
#ifdef GL_NOTE_TRACE
	note_trace(ch, (float)note, vel, 0);
#endif
#ifdef GL_HOST_CROSS
	if (xc_on && gl_cross_hook)
		gl_cross_hook(ch, (float)note, vel);
#endif
	if (v->stage == ST_IDLE)
		v->env = v->menv = 0.0f;
	v->note = n;
	v->vel = vel;
	v->hold = hold;
	v->ratio = kind;
	v->stage = ST_ATT;
	v->t = 0.0f;
	c->glow = vel;
}
static void prophet_control(chan *c, int ch, float dt)
{
	const float tone = eff_tone(ch), len = P.ch[ch][CP_LENGTH], chr = P.ch[ch][CP_CHAR];
	const float sdt = dt * speed;
	if (c->hq_i < c->hq_n) {                           /* the solo voice's answer, note by note */
		c->hq_t -= sdt;
		if (c->hq_t <= 0.0f) {
			prophet_note(c, ch, &c->v[3], c->hq[c->hq_i], c->hq_vel, c->target_note, 2.0f);
			c->hq_i++;
			c->hq_t += c->hq_dt;
		}
	}
	const float d = cp2_c ? 0.0006f : 0.0015f + 0.004f * chr;   /* (C: about a cent either side: in tune) */
	for (int i = 0; i < 4; i++) {
		nvoice *v = &c->v[i];
		if (v->stage == ST_IDLE && v->amp <= 0.0f) {
			v->ainc = 0.0f;
			continue;
		}
		const int solo = v->ratio > 1.5f, brass = !solo && v->ratio > 0.5f;
		const float att = solo ? 0.04f : brass ? 0.08f + 0.15f * len : (0.2f + 1.1f * len) * (v->ratio > 0.1f ? 1.4f : 1.0f);   /* (ratio 0.25: C+'s pad from silence, swelling in slowly) */
		const float rel = solo ? 0.4f : 0.7f + 1.6f * len;
		v->t += sdt;
		if (v->stage == ST_ATT) {
			v->env += sdt / att;
			if (v->env >= 1.0f) {
				v->env = 1.0f;
				v->stage = ST_DEC;
			}
		} else if (v->stage == ST_DEC) {
			v->env += ((brass ? 0.7f : 0.85f) - v->env) * (1.0f - dcoef(brass ? 0.8f : 2.0f, sdt));
			v->hold -= sdt;
			if (v->hold <= 0.0f)
				v->stage = ST_REL;
		} else if (v->stage == ST_REL) {
			v->env *= dcoef(rel, sdt);
			if (v->env < 0.0005f) {
				v->env = 0.0f;
				v->stage = ST_IDLE;
			}
		}
		v->menv += ((v->stage == ST_ATT ? 1.0f : brass ? 0.45f : 0.7f) - v->menv) * (1.0f - dcoef(v->stage == ST_ATT ? att : 0.7f, sdt));
		const float hz = mtof(v->note) * speed * pbend * (1.0f + (cp2_c ? 0.0003f : 0.0008f) * sin_u(lfo_vib + (uint32_t)i * 0x40000000u));
		v->ic3 = hz_inc(hz);                           /* (C: the Glow's body under it, in tune) */
		v->ic4 = hz_inc(hz * 0.5f);
		v->ic = hz_inc(hz * (1.0f - d));
		v->ic2 = hz_inc(hz * (1.0f + d));
		float fc = hz * (1.0f + (0.8f + (brass ? 7.0f : 4.5f) * tone) * v->menv) * kt_dark(v->note);
		fc = clampf(fc, 80.0f, 5000.0f);
		v->fk = 1.0f - fexp2(-1.4427f * 6.2832f * fc / VSR);
		const float a = v->env * v->vel * (solo ? 0.4f : 0.3f) * (cp2_c ? 0.8f : 1.0f);
		v->ainc = (a - v->amp) * ctl_inv;
		if (a <= 0.0f && v->amp < 0.0002f)
			v->amp = v->ainc = 0.0f;
	}
}
static int prophet_render(chan *c, float *A, float *B)
{
	int any = 0;
#ifdef GL_HOST_DESCENTS
	int sides = 0;
	float side[2][VSUB];
	for (uint32_t j = 0; j < VSUB && gl_lean; j++)
		side[0][j] = side[1][j] = 0.0f;
#endif
	for (int i = 0; i < 4; i++) {
		nvoice *v = &c->v[i];
		if (v->amp <= 0.0f && v->ainc <= 0.0f)
			continue;
		any = 1;
		uint32_t pc = v->pc, pc2 = v->pc2;
		const uint32_t ic = v->ic, ic2 = v->ic2;
		float amp = v->amp, y1 = v->f1, y2 = v->f2;
		const float k = v->fk, ai = v->ainc;
		const float gl = (i & 1) ? 0.6f : 0.85f, gr = (i & 1) ? 0.85f : 0.6f;
		if (cp2_c) {
			/* C: thicker: the Glow's body under the saws (a sine and a triangle at the note, a sine an
			 * octave down), unfiltered and warm */
			uint32_t p3 = v->pc3, p4 = v->pc4;
			const uint32_t i3 = v->ic3, i4 = v->ic4;
			for (uint32_t j = 0; j < VSUB; j++) {
				const float s = 0.5f * (nb_saw(pc, ic) + nb_saw(pc2, ic2));
				y1 += k * (s - y1);
				y2 += k * (y1 - y2);
				const float x = (float)(int32_t)p3 * (1.0f / 2147483648.0f);
				const float g = 0.5f * sin_u(p3) + 0.25f * (1.0f - 2.0f * (x < 0.0f ? -x : x)) + 0.35f * sin_u(p4);
				const float o = y2 + 0.8f * g;
				A[j] += o * amp * gl;
				B[j] += o * amp * gr;
				pc += ic;
				pc2 += ic2;
				p3 += i3;
				p4 += i4;
				amp += ai;
			}
			v->pc3 = p3;
			v->pc4 = p4;
		} else
#ifdef GL_HOST_DESCENTS
		if (gl_lean) {
			/* (the same two saws: their corners rounded only beside a wrap, their level in the filter's first
			 * step; voices 0 and 2 onto one bus, 1 and 3 onto the other, for the two sides' gains) */
			const float hk = k * (0.5f / 2147483648.0f), r1 = 1.0f / (float)ic, r2 = 1.0f / (float)ic2, hb = 0.5f * k;
			float al = amp, *bus = side[i & 1];
			GL_UNROLL4
			for (uint32_t j = 0; j < VSUB; j++) {
				y1 += hk * (SAW_AT(pc) + SAW_AT(pc2)) - k * y1;
				if (__builtin_expect(pc + ic < 2u * ic || pc2 + ic2 < 2u * ic2, 0))
					y1 -= hb * (saw_edge(pc, ic, r1) + saw_edge(pc2, ic2, r2));
				y2 += k * (y1 - y2);
				bus[j] += y2 * al;
				pc += ic;
				pc2 += ic2;
				al += ai;
			}
			(void)gl;
			(void)gr;
			sides = 1;
			amp += ai * (float)VSUB;
		} else
#endif
			for (uint32_t j = 0; j < VSUB; j++) {
				const float s = 0.5f * (nb_saw(pc, ic) + nb_saw(pc2, ic2));
				y1 += k * (s - y1);
				y2 += k * (y1 - y2);
				A[j] += y2 * amp * gl;
				B[j] += y2 * amp * gr;
				pc += ic;
				pc2 += ic2;
				amp += ai;
			}
		v->pc = pc;
		v->pc2 = pc2;
		v->amp = amp;
		v->f1 = y1;
		v->f2 = y2;
	}
#ifdef GL_HOST_DESCENTS
	if (sides)
		GL_UNROLL4
		for (uint32_t j = 0; j < VSUB; j++) {
			const float x = side[0][j], y = side[1][j];
			A[j] += 0.85f * x + 0.6f * y;
			B[j] += 0.6f * x + 0.85f * y;
		}
#endif
	return any;
}
static void prophet_step(chan *c, int ch, uint32_t step, float act, int base)
{
	const int s16 = (int)(step & 15u);
	const float beat = 60.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
	(void)act;
	resp_answer(c, ch, s16, base + 5, base + 17, beat, 0.5f, 0.9f * beat);
	if (c->seen_chord == chord_count)
		return;
	c->seen_chord = chord_count;
	/* the chord: each of the three voices to its nearest note (a common tone held, not struck again) */
	const int brass = cp2_on && cp2_kind == F_CHORUS && f2_bar == 0 && s16 == 0;
	/* (C+: the pad coming in from silence, as it does taking over from the comping voice: a slower, softer swell) */
	const int quick = cp2_glue && c->v[0].stage == ST_IDLE && c->v[1].stage == ST_IDLE && c->v[2].stage == ST_IDLE;
	int nt[3];
	hand_shape(c, base - 4, base + 9, nt);
	for (int i = 0; i < 3; i++) {
		nvoice *v = &c->v[i];
		const int same = (v->stage == ST_ATT || v->stage == ST_DEC) && (int)(v->note + 0.5f) == (int)(ivl_note(ch, (float)nt[i]) + 0.5f);
		if (same && !brass) {
			v->hold = 60.0f;
			continue;
		}
		prophet_note(c, ch, v, nt[i], brass ? 0.85f : quick ? 0.5f : 0.62f, 60.0f, brass ? 1.0f : quick ? 0.25f : 0.0f);
	}
}
static void rhodes_step(chan *c, int ch, uint32_t step, float act, int base)
{
	const int s16 = (int)(step & 15u);
	const int m = ph_piece < 40 ? ph_piece : 0;
	if (ph_style == 2 && m > 0 && ch == C_RESP[m] && conv.pending && (cp2_b ? (s16 & 3) == 0 : s16 == 0) && c->hq_i >= c->hq_n) {
		/* C: the Rhodes answers the lead, single notes, the call's last ones an octave or two down,
		 * a beat apart, a little behind the bar */
		conv.pending = 0;
		const int n = conv.n < 3 ? conv.n : 3, from = conv.n - n;
		for (int k = 0; k < n; k++) {
			int x = conv.notes[from + k] - 12;
			while (x > base + 10) x -= 12;
			while (x < base - 7) x += 12;
			c->hq[k] = (int8_t)x;
		}
		c->hq_n = (uint8_t)n;
		c->hq_i = 0;
		c->hq_t = 0.08f;
		c->hq_dt = 60.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
		c->hq_vel = 0.42f;
		return;
	}
	if (ph_d) {
		rhodes_d(c, step, act, base);
		return;
	}
	if (s16 == 0 && (c->seen_chord != chord_count || rnd() < 0.15f * act)) {
		const int fresh = c->seen_chord != chord_count;
		c->seen_chord = chord_count;
		rhodes_voicing(c, base, 0.55f + 0.15f * rnd(), fresh);
	} else if (s16 == 8 && rnd() < 0.45f * act)
		rhodes_voicing(c, base, 0.35f + 0.1f * rnd(), 0);
	(void)ch;
}

/* ================================================================ the tide (the space pieces) */
/* Audition: a piece's own slow shape for its space. The hits never stop (every channel keeps at
 * least four fifths of its activity, so the echo's tape and the reverb always have something for
 * the grains); what moves is how loud each channel is dry, as song mode moves its levels: pulled
 * back, its echoes and the reverb's tail and the grains come forward. Sections, each so many bars:
 * every channel's dry level, activity and echo and reverb sends (percent of the piece's own), the
 * delay and reverb amounts (added), the echo's time walking a step longer or shorter every so many
 * bars as the Harmony page's FFWD and RWD do (the heads swooping to each new length), and something
 * at its start (a throw into the echo, the reverb or echo held, the tape repeating, stopping or
 * reversing for two beats). The first is a seed: two bars of hits thrown into the echo and reverb,
 * so the grains have something from the start. Each time round: the lengths by a bar or two, each
 * channel's share, the event now and then another, which channel is thrown. Channels by
 * convention: two struck voices, the Grains (the echo's tape), Haze (the reverb's tail) */
enum { TK_SEED, TK_HUSH, TK_STIR, TK_BUILD, TK_GAP, TK_PEAK, TK_FALL, TK_RING, TK_N };
enum { TE_NONE, TE_THROW, TE_HOLDV, TE_HOLDE, TE_REPEAT, TE_STOP, TE_REV };
const char *const GL_TIDE_KIND[TK_N] = {"seed", "hush", "stir", "build", "gap", "peak", "fall", "ring"};
typedef struct {
	uint8_t kind, bars, glide;
	uint8_t dry[4], act[4], echo[4], verb[4];
	int8_t dl, rv;
	int8_t walk;                           /* the echo's time: 0 still, 1 longer, -1 shorter, 2 back and forth */
	uint8_t every;                         /* (bars between its steps) */
	uint8_t ev;
} tide_sec;
#define E100 {100, 100, 100, 100}
#define SEED {TK_SEED, 2, 0, {100, 100, 30, 30}, {110, 110, 60, 60}, {160, 160, 100, 100}, {150, 150, 100, 100}, 10, 10, 0, 1, TE_THROW}
static const tide_sec TD_ARC[] = {        /* one long arc */
	SEED,
	{TK_HUSH, 8, 4, {35, 30, 95, 100}, {90, 85, 80, 100}, {130, 130, 100, 100}, {150, 150, 100, 100}, 5, 12, 1, 4, TE_NONE},
	{TK_STIR, 6, 4, {70, 60, 85, 90}, {100, 95, 95, 100}, {140, 140, 100, 100}, {120, 120, 100, 100}, 10, 5, 1, 2, TE_THROW},
	{TK_BUILD, 4, 3, {100, 90, 75, 80}, {115, 110, 110, 100}, {160, 150, 120, 100}, {95, 95, 100, 100}, 18, 0, 2, 1, TE_NONE},
	{TK_GAP, 1, 0, {12, 12, 100, 110}, {100, 100, 100, 100}, {160, 160, 100, 100}, {150, 150, 100, 120}, 18, 15, 0, 1, TE_HOLDV},
	{TK_PEAK, 4, 0, {110, 100, 90, 90}, {120, 115, 115, 110}, {170, 150, 130, 110}, E100, 25, 0, -1, 2, TE_THROW},
	{TK_FALL, 2, 0, {55, 55, 100, 110}, {90, 90, 100, 100}, {130, 130, 140, 120}, {150, 150, 120, 130}, 15, 20, 0, 1, TE_STOP},
	{TK_RING, 6, 2, {22, 18, 100, 110}, {85, 80, 80, 100}, {120, 120, 100, 100}, {170, 170, 120, 120}, 12, 25, -1, 2, TE_NONE}};
static const tide_sec TD_WAVES[] = {      /* two swells */
	SEED,
	{TK_HUSH, 6, 4, {35, 30, 90, 100}, {90, 85, 80, 100}, {130, 130, 100, 100}, {140, 140, 100, 100}, 5, 10, 1, 3, TE_NONE},
	{TK_STIR, 4, 3, {90, 80, 85, 90}, {105, 100, 95, 100}, {150, 140, 120, 100}, E100, 15, 0, 2, 1, TE_THROW},
	{TK_RING, 4, 2, {25, 20, 100, 110}, {85, 80, 85, 100}, {120, 120, 110, 100}, {160, 160, 110, 120}, 10, 20, -1, 2, TE_NONE},
	{TK_HUSH, 4, 3, {35, 30, 90, 100}, {90, 85, 80, 100}, {130, 130, 100, 100}, {140, 140, 100, 100}, 5, 10, 0, 1, TE_NONE},
	{TK_BUILD, 4, 3, {100, 90, 80, 85}, {115, 110, 110, 105}, {160, 150, 130, 100}, E100, 18, 0, 1, 1, TE_REPEAT},
	{TK_PEAK, 2, 0, {110, 100, 90, 90}, {120, 115, 115, 110}, {170, 150, 140, 110}, E100, 25, 0, 0, 1, TE_THROW},
	{TK_RING, 6, 1, {20, 15, 100, 110}, {85, 80, 80, 100}, {120, 120, 100, 100}, {170, 170, 120, 120}, 12, 25, -1, 2, TE_REV}};
static const tide_sec TD_STORM[] = {      /* a long build */
	SEED,
	{TK_HUSH, 8, 4, {30, 25, 90, 100}, {90, 85, 75, 100}, {130, 130, 100, 100}, {150, 150, 100, 100}, 5, 12, 0, 1, TE_NONE},
	{TK_STIR, 8, 6, {60, 50, 85, 95}, {100, 95, 90, 100}, {130, 125, 110, 100}, {120, 120, 100, 100}, 8, 5, 1, 4, TE_NONE},
	{TK_BUILD, 8, 6, {90, 80, 80, 90}, {110, 105, 105, 100}, {150, 130, 120, 100}, {100, 100, 100, 100}, 15, 0, -1, 2, TE_THROW},
	{TK_BUILD, 4, 3, {110, 100, 75, 85}, {120, 115, 120, 110}, {170, 150, 140, 100}, {90, 90, 100, 100}, 25, 0, 2, 1, TE_REPEAT},
	{TK_GAP, 1, 0, {10, 10, 100, 110}, {100, 100, 100, 100}, {170, 170, 100, 100}, {160, 160, 100, 120}, 25, 20, 0, 1, TE_HOLDV},
	{TK_PEAK, 6, 0, {115, 105, 90, 95}, {120, 120, 120, 115}, {180, 160, 150, 110}, E100, 28, 0, -1, 3, TE_THROW},
	{TK_FALL, 2, 0, {50, 50, 100, 110}, {90, 90, 100, 100}, E100, {160, 160, 120, 130}, 15, 22, 0, 1, TE_STOP},
	{TK_RING, 8, 2, {18, 15, 100, 110}, {85, 80, 80, 100}, {120, 120, 100, 100}, {180, 180, 120, 120}, 12, 28, 1, 3, TE_HOLDE}};
static const tide_sec TD_BREATH[] = {     /* swells out of the tails */
	SEED,
	{TK_HUSH, 4, 2, {30, 25, 95, 100}, {90, 85, 80, 100}, {130, 130, 100, 100}, {140, 140, 100, 100}, 5, 10, 0, 1, TE_NONE},
	{TK_PEAK, 2, 0, {110, 100, 85, 90}, {115, 110, 110, 105}, {160, 150, 130, 100}, E100, 20, 0, 1, 1, TE_THROW},
	{TK_RING, 4, 0, {20, 15, 100, 110}, {85, 80, 85, 100}, {120, 120, 100, 100}, {170, 170, 120, 120}, 10, 22, -1, 2, TE_HOLDV},
	{TK_HUSH, 4, 2, {35, 30, 95, 100}, {90, 85, 80, 100}, {130, 130, 100, 100}, {140, 140, 100, 100}, 5, 10, 0, 1, TE_NONE},
	{TK_STIR, 2, 1, {80, 70, 85, 95}, {105, 100, 95, 100}, {140, 130, 110, 100}, E100, 10, 0, 2, 1, TE_NONE},
	{TK_GAP, 1, 0, {12, 12, 100, 110}, {100, 100, 100, 100}, {160, 160, 100, 100}, {150, 150, 100, 120}, 15, 15, 0, 1, TE_HOLDV},
	{TK_PEAK, 2, 0, {110, 100, 90, 90}, {120, 115, 115, 110}, {170, 150, 140, 110}, E100, 25, 0, -1, 1, TE_REPEAT},
	{TK_RING, 6, 0, {20, 15, 100, 110}, {85, 80, 80, 100}, {120, 120, 100, 100}, {175, 175, 120, 120}, 12, 25, 1, 2, TE_STOP}};
static const struct { const tide_sec *s; uint8_t n; } TIDES[4] = {
	{TD_ARC, 8}, {TD_WAVES, 8}, {TD_STORM, 9}, {TD_BREATH, 9}};
/* the space pieces (145 on): their progression (0 the drift) and their tide */
static const uint8_t PIECE_SPACE[10][2] = {
	{0, 1}, {0, 2}, {1, 4}, {0, 3}, {0, 1}, {0, 2}, {0, 3}, {3, 4}, {0, 2}, {5, 1}};
static void space_derive(float bpm);
static uint8_t tide_on = 1, tide_s, tide_bars, tide_len, tide_held, tide_swap, tide_started;
static float tide_cur[4][4], tide_tgt[4][4], tide_cdl, tide_crv, tide_tdl, tide_trv, tide_k;
static int8_t tide_wdir = 1;
static float tide_f[4] = {1.0f, 1.0f, 1.0f, 1.0f}, tide_throw[4], tide_head_t, tide_dt_acc;
static uint8_t tide_echo_t = 255;
static float tide_holdv_t;
/* an accent: the section's first beat struck on a channel, in its own voice (a drum's kick or its
 * sweep; a struck voice a chord tone at its home) */
static nvoice *voice_note(chan *c, int ch, int note, float vel, float gate);
static void midi_drum(chan *c, int ch, int note, float vel);
static void tide_accent(int ch, float vel)
{
	chan *c = &CH[ch];
	if (P.ch[ch][CP_LEVEL] < 0.05f || c->fading)
		return;
	switch (c->voice) {
	case GV_GRAINS:
	case GV_HAZE:
		return;
	case GV_PULSE:
	case GV_KIT:
	case GV_LITEKIT:
		midi_drum(c, ch, 36, vel);
		if (c->voice == GV_LITEKIT)
			midi_drum(c, ch, 39, vel * 0.8f);      /* (and the clap) */
		return;
	case GV_BRUSH:
		midi_drum(c, ch, 41, vel);                 /* a sweep, and the felt kick */
		midi_drum(c, ch, 36, vel * 0.7f);
		return;
	default: {
		const int base = HOME[c->voice] + 12 * (stepped(P.ch[ch][CP_REGISTER], 5) - 2);
		const int k = rnd() < 0.6f ? 0 : 1 + rndi(chord_n - 1);
		voice_note(c, ch, place(chord_pc[k], (float)base, base - 5, base + 7), vel, 1.5f);
		return;
	}
	}
}
static void tide_release(void)
{
	if (tide_held & 1u)
		gl_perform(GF_HOLD_VERB, 0.0f);
	if (tide_held & 2u)
		gl_perform(GF_HOLD_ECHO, 0.0f);
	if (tide_held & 4u)
		gl_perform(GF_HEAD, 0.0f);
	tide_held = 0;
	tide_head_t = 0.0f;
}
static void tide_enter(int s, int now)
{
	const tide_sec *t = &TIDES[tide_x - 1].s[s];
	const float beat = 60.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
	tide_s = (uint8_t)s;
	tide_bars = 0;
	tide_len = t->bars;
	if (t->bars >= 4)
		tide_len = (uint8_t)(t->bars - 1 + rndi(3));    /* a bar more or less */
	if (s <= 1) {                                     /* a new time round: new shares */
		for (int c = 0; c < 4; c++)
			tide_f[c] = 0.8f + 0.4f * rnd();
		tide_swap = rnd() < 0.3f;
	}
	for (int c = 0; c < 4; c++) {
		const int cc = tide_swap && c < 2 ? 1 - c : c;   /* (the first two trading the lead) */
		const float f = 0.85f + 0.15f * tide_f[c];   /* (each channel's share this time round) */
		tide_tgt[0][c] = (float)t->act[cc] * 0.01f * f;
		if (c < 2 && tide_tgt[0][c] < 0.8f)
			tide_tgt[0][c] = 0.8f;                       /* the hits never stop */
		tide_tgt[1][c] = (float)t->echo[c] * 0.01f;
		tide_tgt[2][c] = (float)t->verb[c] * 0.01f;
		tide_tgt[3][c] = (float)t->dry[cc] * 0.01f * (t->kind == TK_GAP ? 1.0f : tide_f[c]);
	}
	tide_tdl = (float)t->dl * 0.01f;
	tide_trv = (float)t->rv * 0.01f;
	const float gs = (float)t->glide * 4.0f * beat;
	/* a section that cuts in (a gap, a peak, a fall) still takes 40 ms: levels stepped at once
	 * clicked on whatever was ringing (Music Box Fog) */
	tide_k = gs > 0.01f ? gs : 0.04f;
	if (now) {
		for (int k = 0; k < 4; k++)
			for (int c = 0; c < 4; c++)
				tide_cur[k][c] = tide_tgt[k][c];
		tide_cdl = tide_tdl;
		tide_crv = tide_trv;
	}
	/* its event: now and then another than written */
	int ev = t->ev;
	if (!now && rnd() < 0.35f) {
		static const uint8_t ALT[TK_N][3] = {
			{TE_THROW, TE_THROW, TE_THROW},
			{TE_NONE, TE_NONE, TE_HOLDE}, {TE_THROW, TE_NONE, TE_REPEAT}, {TE_REPEAT, TE_THROW, TE_NONE},
			{TE_HOLDV, TE_HOLDV, TE_NONE}, {TE_THROW, TE_REPEAT, TE_NONE}, {TE_STOP, TE_REV, TE_HOLDE},
			{TE_NONE, TE_HOLDE, TE_REV}};
		ev = ALT[t->kind][rndi(3)];
	}
	tide_release();
	tide_holdv_t = 0.0f;
	/* the impact: a gap opens with a stab thrown into the echo, the reverb held a third of a beat
	 * later so the stab hangs in it; a peak lands on a struck downbeat; a fall on a last hit */
	if (!now && (t->kind == TK_GAP || t->kind == TK_PEAK || t->kind == TK_FALL)) {
		const float av = t->kind == TK_PEAK ? 0.95f : t->kind == TK_GAP ? 0.55f : 0.5f;
		tide_accent(0, av);
		tide_accent(1, av * 0.85f);
		if (t->kind == TK_GAP) {
			tide_throw[rndi(2)] = beat;                /* (one of them into the echo) */
			if (ev == TE_HOLDV) {
				tide_holdv_t = 0.35f * beat;
				ev = TE_NONE;
			}
		}
	}
	switch (now ? TE_NONE : ev) {
	case TE_THROW: {                                  /* one channel (not a grain) into the echo, a beat */
		int c = rndi(2);
		if (P.ch[c][CP_LEVEL] < 0.05f)
			c ^= 1;
		tide_throw[c] = beat;
		break;
	}
	case TE_HOLDV: gl_perform(GF_HOLD_VERB, 1.0f); tide_held |= 1u; break;
	case TE_HOLDE: gl_perform(GF_HOLD_ECHO, 1.0f); tide_held |= 2u; break;
	case TE_REPEAT: case TE_STOP: case TE_REV:
		gl_perform(GF_HEAD, ev == TE_REPEAT ? 1.0f : ev == TE_STOP ? 2.0f : 3.0f);
		tide_held |= 4u;
		tide_head_t = 2.0f * beat;
		break;
	default: break;
	}
}
static void tide_reset(void)
{
	tide_release();
	tide_started = 0;
	for (int c = 0; c < 4; c++) {
		tide_a[c] = 1.0f;
		tide_d[c] = 1.0f;
		arc_d[c] = 1.0f;
		tide_throw[c] = 0.0f;
	}
	tide_echo_t = 255;
	conv.pending = 0;
}
/* each bar */
static void tide_bar(void)
{
	if (!tide_x || !tide_on)
		return;
	if (!tide_started) {
		tide_started = 1;
		tide_enter(0, 1);
		return;
	}
	if (++tide_bars >= tide_len) {
		const int nx = (tide_s + 1) % TIDES[tide_x - 1].n;
		tide_enter(nx ? nx : 1, 0);                      /* (the seed only opens the piece) */
		return;
	}
	/* the echo's time walking, as FFWD and RWD on the Harmony page: a step through the lengths
	 * (an eighth to a bar), the heads swooping to each */
	const tide_sec *t = &TIDES[tide_x - 1].s[tide_s];
	if (t->walk && t->every && tide_bars % t->every == 0) {
		const uint8_t cur = tide_echo_t == 255 ? Pb.space[GL_SP_ECHO] : tide_echo_t;
		int pos = 4;
		for (int k = 1; k < GL_NECHO; k++)
			if (GL_ECHO_ORDER[k] == cur)
				pos = k;
		int d = t->walk == 2 ? tide_wdir : t->walk;
		if (pos + d < 1 || pos + d > GL_NECHO - 2) {
			d = -d;                                    /* (at the end of the lengths: back the other way) */
			tide_wdir = (int8_t)-tide_wdir;
		}
		if (t->walk == 2)
			tide_wdir = (int8_t)-tide_wdir;
		tide_echo_t = GL_ECHO_ORDER[pos + d];
	}
}
/* each control tick: glide, and lay it onto the playing patch (the posted one, Pb, is the centre) */
static void tide_control(float dt)
{
	if (!tide_x || !tide_on || !tide_started) {
		if (tide_a[0] != 1.0f || tide_a[1] != 1.0f || tide_a[2] != 1.0f || tide_a[3] != 1.0f ||
		    tide_d[0] != 1.0f || tide_d[1] != 1.0f || tide_d[2] != 1.0f || tide_d[3] != 1.0f) {
			tide_reset();                          /* (off: everything back as posted) */
			for (int c = 0; c < GL_NCH; c++) {
				P.ch[c][CP_ECHO] = Pb.ch[c][CP_ECHO];
				P.ch[c][CP_VERB] = Pb.ch[c][CP_VERB];
			}
			P.g[GP_DELAY] = Pb.g[GP_DELAY];
			P.g[GP_REVERB] = Pb.g[GP_REVERB];
			P.space[GL_SP_ECHO] = Pb.space[GL_SP_ECHO];
			space_derive(gl_tempo_bpm(P.g[GP_TEMPO]));
		}
		return;
	}
	const float k = tide_k > 0.0f ? 1.0f - fexp2(-1.4427f * 3.0f * dt / tide_k) : 1.0f;
	for (int j = 0; j < 4; j++)
		for (int c = 0; c < 4; c++)
			tide_cur[j][c] += (tide_tgt[j][c] - tide_cur[j][c]) * k;
	tide_cdl += (tide_tdl - tide_cdl) * k;
	tide_crv += (tide_trv - tide_crv) * k;
	for (int c = 0; c < GL_NCH; c++) {
		tide_a[c] = tide_cur[0][c] > 0.0005f ? tide_cur[0][c] : 0.0005f;
		tide_d[c] = tide_cur[3][c];
		float th = 0.0f;
		if (tide_throw[c] > 0.0f) {
			tide_throw[c] -= dt;
			th = 0.65f;
		}
		P.ch[c][CP_ECHO] = clampf(Pb.ch[c][CP_ECHO] * tide_cur[1][c] + th, 0.0f, 1.0f);
		P.ch[c][CP_VERB] = clampf(Pb.ch[c][CP_VERB] * tide_cur[2][c], 0.0f, 1.0f);
	}
	if (tide_holdv_t > 0.0f) {
		tide_holdv_t -= dt;
		if (tide_holdv_t <= 0.0f) {
			gl_perform(GF_HOLD_VERB, 1.0f);
			tide_held |= 1u;
		}
	}
	if (tide_head_t > 0.0f) {
		tide_head_t -= dt;
		if (tide_head_t <= 0.0f && (tide_held & 4u)) {
			gl_perform(GF_HEAD, 0.0f);
			tide_held &= (uint8_t)~4u;
		}
	}
	/* the delay and reverb amounts, the echo's time: re-derived every 30 ms as they move */
	tide_dt_acc += dt;
	if (tide_dt_acc >= 0.03f) {
		tide_dt_acc = 0.0f;
		const float dl = clampf(Pb.g[GP_DELAY] + tide_cdl, 0.0f, 0.95f), rv = clampf(Pb.g[GP_REVERB] + tide_crv, 0.0f, 0.97f);
		const uint8_t et = tide_echo_t == 255 ? Pb.space[GL_SP_ECHO] : tide_echo_t;
		const float ddl = dl - P.g[GP_DELAY], drv = rv - P.g[GP_REVERB];
		if (ddl > 0.004f || ddl < -0.004f || drv > 0.004f || drv < -0.004f || et != P.space[GL_SP_ECHO]) {
			P.g[GP_DELAY] = dl;
			P.g[GP_REVERB] = rv;
			P.space[GL_SP_ECHO] = et;
			space_derive(gl_tempo_bpm(P.g[GP_TEMPO]));
		}
	}
}
void gl_tide(int what, float v)
{
	switch (what) {
	case 0: tide_on = v > 0.5f; if (!tide_on) tide_release(); break;   /* the tide on (1) or held where it is (0) */
	case 1: {                                         /* a throw, now: channel v (-1 the first two) */
		const float beat = 60.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
		const int c = (int)v;
		if (c >= 0 && c < GL_NCH)
			tide_throw[c] = beat;
		else
			tide_throw[0] = tide_throw[1] = beat;
		break;
	}
	case 2:                                           /* on to the next section */
		if (tide_x && tide_started)
			tide_enter((tide_s + 1) % TIDES[tide_x - 1].n, 0);
		break;
	default: break;
	}
}
int gl_tide_info(int *sec, int *nsec, int *kind, int *bar, int *len)
{
	if (!tide_x) {
		*sec = *nsec = *kind = *bar = *len = 0;
		return 0;
	}
	*sec = tide_s;
	*nsec = TIDES[tide_x - 1].n;
	*kind = TIDES[tide_x - 1].s[tide_s].kind;
	*bar = tide_bars;
	*len = tide_len;
	return tide_x;
}
int gl_tide_kind_at(int s) { return tide_x ? TIDES[tide_x - 1].s[s % TIDES[tide_x - 1].n].kind : 0; }
int gl_tide_bars_at(int s) { return tide_x ? TIDES[tide_x - 1].s[s % TIDES[tide_x - 1].n].bars : 0; }
/* what the space is doing now, for the page: 0 the delay amount, 1 the reverb's, 2 the echo's time,
 * 3..6 each channel's echo send, 7..10 its reverb send, 11 the holds (1 reverb, 2 echo, 4.. the
 * tape head), 12..15 each channel's activity under the tide */
float gl_space_now(int k)
{
	if (k == 0) return P.g[GP_DELAY];
	if (k == 1) return P.g[GP_REVERB];
	if (k == 2) return (float)P.space[GL_SP_ECHO];
	if (k >= 3 && k < 7) return P.ch[k - 3][CP_ECHO];
	if (k >= 7 && k < 11) return P.ch[k - 7][CP_VERB];
	if (k == 11) return (float)(pf.hold_verb | (pf.hold_echo << 1) | (pf.head << 2));
	if (k >= 12 && k < 16) return tide_a[k - 12];
	return 0.0f;
}
#ifdef GL_HOST_CROSS
/* ---- City to Noir under a host's clock: its calls (glag_engine.h; the form is above) ---- */
void gl_cross_begin(int key, int comp)
{
	static const float UPN[GL_NCP] = {0.3f, 0.3f, 0.85f, 0.5f, 0.0f, 0.18f, 0.5f, 0.1f, 1.0f};   /* (f2_world's) */
	float up[GL_NCP];
	gl_cross_end();
	xc_on = 1;
	xc_own = 15;
	xc_ring = 1;
	xc_due = xc_want = xc_there = 0;
	xc_echo = echo_x;
	xc_ps = ph_style;
	xc_epc = esh_pc;
	const float wet = cp2_wet;
	f2_reset();
	cp2_wet = wet;
	cp2_wett = 0.0f;
	gl_cp2_style(4);
	cp2_on = 1;
	cp2_pc = cp2_fretless = cp2_disco = cp2_epm = cp2_adv = 0;
	cp2_tk = cp2_tkt = 1.0f;
	cp2_ex0 = 0.75f;                                   /* (the song's echo, let up for the dub) */
	ph_d = 1;
	ph_piece = 24;
	ph_style = 2;
	esh_pc = 1;
	ph_p = 0.5f;
	memset(&conv, 0, sizeof conv);
	memset(esh, 0, sizeof esh);
	d_push = d_odd = d_odd_left = d_rep = 0;
	step_n = 0;
	f2_shift = 1;
	f2_dub = f2_dswap = f2_dprop = 0;
	for (int s = 0; s < 4; s++)
		f2_cform[s] = XC_FORM[s];
	f2_cn = 4;
	/* the city: its key, and the old band's drums (the host's: no notes of theirs come from here) and comping voice */
	P.g[GP_ROOT] = Pb.g[GP_ROOT] = (float)key * (1.0f / 11.0f);
	P.g[GP_MODE] = Pb.g[GP_MODE] = f2_mode0 = 0.0f;
	P.g[GP_MOTION] = Pb.g[GP_MOTION] = 0.35f;
	Pb.space[GL_SP_ECHO] = 6;
	f2_mv[0] = GV_KIT;
	f2_mv[1] = Pb.voice[comp & 3];
	f2_mchx = f2_epm0 = 0;
	for (int k = 0; k < GL_NCP; k++) {
		f2_mp[0][k] = Pb.ch[0][k];
		f2_mp[1][k] = Pb.ch[comp & 3][k];
		up[k] = UPN[k];
	}
	up[CP_LEVEL] *= XC_UP * fexp2(-0.00830482f * (float)F2_SHIFT[0].trim);
	f2_swap(1, GV_UPRIGHT, up, 0);                     /* (ready, and silent till the drift) */
	f2_swap(2, f2_mv[1], f2_mp[1], 0);
	for (int c = 0; c < GL_NCH; c++) {
		w_act[c] = xc_lv[c] = 1.0f;
		cp2_mute[c] = 1;
	}
	prog_x = F2_SHIFT[0].pivot;
	prog_i = prog_bars = 0;
	harmony_update();
	chord_build();
	chord_pending = 0;
}
void gl_cross_want(int w) { xc_want = (uint8_t)(w < 0 || w > GL_CROSS_STAY ? 0 : w); }
void gl_cross_level(int c, float x) { xc_lv[c & 3] = x; }
void gl_cross_step(void) { xc_due += xc_on; }
void gl_cross_give(int mask)
{
	if (!xc_on)
		return;
	xc_own &= (uint8_t)~mask;
	xc_ring &= (uint8_t)~mask;
	for (int c = 0; c < GL_NCH; c++)
		if ((mask >> c) & 1)
			cp2_mute[c] = 1;
}
void gl_cross_room(float u)
{
	room_x = xc_room + (0.7f - xc_room) * clampf(u, 0.0f, 1.0f);
}
void gl_cross_end(void)
{
	if (!xc_on)
		return;
	const float wet = cp2_wet, wo = cp2_wo;
	xc_on = xc_own = xc_due = xc_ring = 0;
	f2_reset();
	cp2_wet = wet;
	cp2_wo = wo;
	cp2_on = 0;
	gl_cp2_style(0);
	cp2_tk = cp2_tkt = 1.0f;
	ph_d = ph_piece = 0;
	ph_style = xc_ps;
	esh_pc = xc_epc;
	prog_x = f2_shift = 0;
	d_push = d_odd = d_odd_left = d_rep = 0;
	memset(esh, 0, sizeof esh);
	for (int c = 0; c < GL_NCH; c++)
		w_act[c] = 1.0f;
	echo_x = xc_echo;
	post_seen = post_seq - 1u;                         /* (the host's last patch, all of it) */
}
void gl_cross_look(gl_cross_t *o)
{
	o->on = xc_on;
	o->section = f2_s;
	o->bar = f2_bar;
	o->bars = f2_cform[f2_s & 3u].bars;
	o->drums = xc_on && P.voice[0] == GV_KIT;
	o->plays = !cp2_mute[0];
	o->noir = f2_wn;
	o->prog = prog_x;
	o->chord = prog_i;
	o->step = step_n;
	o->level = cp2_g[0];
	o->tk = cp2_tk;
}
#endif
