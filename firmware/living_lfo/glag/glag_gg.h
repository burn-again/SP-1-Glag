/* Glag: the giallo and girl-group pieces (171 to 178, audition builds only). Included by
 * glag_engine.c after glag_new2.h.
 *
 * Four after the giallo scores (Italy, the late 60s and the 70s): a wordless soprano over a
 * lullaby, prog rock's ostinato and organ under a music box, the floor falling away by semitones,
 * a minor bossa in a lounge. Four after the girl groups and the Wall of Sound (the early 60s):
 * the drum intro's three kicks and a snare on four, pianos pounding eighths in an echo chamber, a
 * 12/8 ballad's triplets, a teen melodrama in minor, pop's secondary dominants. Glag has no singer:
 * the choir sings one line, wordless, where the lead would be.
 *
 * The devices (gg_f, GGF_*): the soprano (vox_*), the music box's phrases (gg_step), the pounding
 * piano (gg_piano_*), the key lifted a semitone every third round round all twelve (gg_round),
 * and the swoon: the whole band sagging in pitch and coming back (gg_swoon). None of it runs
 * unless one of these pieces is loaded (gg_x), so every other piece renders as it did. */

/* the eight: progression, phrase-engine manner, devices, the room's and the echo's scale, the scale */
typedef struct { uint8_t prog, f; float room, echo; uint8_t scale; } gg_def;
static const gg_def GG[8] = {
	{49, GGF_VOX | GGF_SWOON, 1.0f, 0.85f, 1},                         /* Ninna Nanna: harmonic minor */
	{50, GGF_BOX, 0.7f, 0.8f, 1},                                      /* Profondo: harmonic minor */
	{51, GGF_SWOON | GGF_DEEP, 1.25f, 0.95f, 5},                       /* Vertigine: Hungarian minor */
	{52, GGF_VOX, 0.6f, 0.7f, 2},                                      /* Bossa Macabra: melodic minor */
	{53, GGF_VOX | GGF_POUND | GGF_LIFT, 1.0f, 0.6f, 0},               /* Echo Chamber Heart */
	{54, GGF_VOX | GGF_POUND | GGF_TRIP, 0.9f, 0.6f, 0},               /* Tomorrow Night */
	{55, GGF_VOX | GGF_POUND | GGF_TRIP | GGF_LIFT, 1.15f, 0.8f, 0},   /* Rain on the Boulevard */
	{56, GGF_LIFT, 1.0f, 0.6f, 0},                                     /* Chapel Bells */
};

static int gg_vox_on(int ch)
{
	return (gg_x && (gg_f & GGF_VOX) && CH[ch].voice == GV_CHOIR && ch == C_LEAD[32 + gg_x - 1]) || wm_vox_on(ch);   /* (and the world pieces' singer) */
}

/* ---- the rounds: every third round the chorus (the snare on two as well as four), and with
 * GGF_LIFT the next round a semitone up, the key climbing on through all twelve and never coming
 * down (back where it began after twelve lifts: the stair that only goes up) ---- */
static void gg_round(void)
{
	gg_rounds++;
	gg_chorus = (uint8_t)(gg_rounds % 3u == 2u);
	if ((gg_f & GGF_LIFT) && gg_rounds % 3u == 0u) {
		gg_key = (int8_t)((gg_key + 1) % 12);
		harmony_update();
	}
}

/* ---- the soprano: one voice (v[0]), a wordless "ah" (CHARACTER toward "eh"), the phrase engine's
 * lines. A note sung while the last still sounds is slurred to (a portamento across, as a singer
 * carries the voice); after a rest it starts afresh, scooped up into from a little below. A
 * soprano's vibrato, 5.5 to 6 Hz, from a quarter second in, wider on the long notes. Its first
 * formant raised to sit above the note up high, as a soprano's is. Mono, in the channel's middle.
 * fk fq bend: the first formant (a, b, gain); idx fb iinc2 the second; f1 f2 idx2 menv2 their
 * states; gli the slur still to go; pm2 the vibrato; ratio the emphasis ---- */
static void vox_fire(chan *c, int ch, int note, float vel, float hold, float emph)
{
	nvoice *v = &c->v[0];
	const float n = ivl_note(ch, (float)note);
	const int legato = (v->stage == ST_ATT || v->stage == ST_DEC) && v->amp > 0.02f;
#ifdef GL_NOTE_TRACE
	note_trace(ch, n, vel, legato);
#endif
	if (legato) {
		const float d = v->note + v->gli - n;
		v->gli = d <= 7.0f && d >= -7.0f ? d : 0.0f;
		v->t = v->t < 0.15f ? v->t : 0.15f;          /* (the vibrato grows again on the new note) */
	} else {
		v->gli = 0.0f;
		v->t = 0.0f;
		if (v->amp < 0.0005f)
			v->f1 = v->f2 = v->idx2 = v->menv2 = 0.0f;
	}
	v->note = n;
	v->vel = 0.42f + 0.55f * (vel < 1.0f ? vel : 1.0f);   /* (a singer's dynamics, closer than a struck note's: compressed, as they were) */
	v->hold = hold;
	v->ratio = emph;
	v->mnote = 0;
	v->sfade = 0.0f;
	v->stage = ST_ATT;
	notes_fired++;
	c->glow = vel;
}
static void vox_control(chan *c, int ch, float dt)
{
	const float chr = P.ch[ch][CP_CHAR], tone = eff_tone(ch), len = P.ch[ch][CP_LENGTH];
	const float sdt = dt * speed;
	ph_pending(c, ch, sdt);
	const float att = 0.05f + 0.2f * (1.0f - tone), rel = 0.3f + 1.4f * len;
	c->cyc[0] += sdt / 11.0f;                         /* the vowel's slow drift */
	c->cyc[0] -= c->cyc[0] >= 1.0f ? 1.0f : 0.0f;
	for (int i = 1; i < 3; i++) {                    /* (one singer: anything the held chord left, gone) */
		nvoice *w = &c->v[i];
		w->stage = ST_IDLE;
		w->env = w->amp = w->ainc = 0.0f;
	}
	nvoice *v = &c->v[0];
	if (v->stage == ST_IDLE && v->amp <= 0.0f) {
		v->ainc = 0.0f;
		return;
	}
	v->t += sdt;
	if (v->stage == ST_ATT) {
		v->env += sdt / att;
		if (v->env >= 1.0f) {
			v->env = 1.0f;
			v->stage = ST_DEC;
		}
	} else if (v->stage == ST_DEC) {
		v->env += (0.82f + 0.18f * lean(v) - v->env) * (1.0f - dcoef(1.2f, sdt));
		v->hold -= sdt;
		if (v->hold <= 0.0f)
			v->stage = ST_REL;
	} else if (v->stage == ST_REL) {
		v->env *= dcoef(v->hold < -0.5f ? 0.25f : rel, sdt);
		if (v->env < 0.0005f) {
			v->env = 0.0f;
			v->stage = ST_IDLE;
		}
	}
	if (v->gli != 0.0f)
		v->gli = v->gli < 0.003f && v->gli > -0.003f ? 0.0f : v->gli * dcoef(0.16f, sdt);
	const float scoop = -0.35f * fexp2(-v->t * (1.4427f / 0.06f));
	const float vg = clampf((v->t - 0.25f) * 1.6f, 0.0f, 1.0f) * (0.7f + 0.3f * clampf(v->ratio, 0.0f, 1.0f));
	v->pm2 += (uint32_t)(sdt * (5.5f + 0.4f * chr) * 4294967296.0f);
	const float vib = vg * (0.17f + 0.12f * chr) * sin_u(v->pm2);
	const float hz = mtof(v->note + v->gli + scoop + vib) * speed * pbend;
	v->ic = hz_inc(hz);
	const float f0 = mtof(v->note);
	const float u = 0.5f + 0.5f * sin_u((uint32_t)(c->cyc[0] * 4294967295.0f));
	float f1 = (720.0f + 160.0f * chr) * (0.94f + 0.12f * u);
	if (f1 < f0 * 1.1f)
		f1 = f0 * 1.1f;
	float f2 = (1100.0f + 650.0f * chr) * (0.95f + 0.1f * u);
	if (f2 < f1 * 1.45f)
		f2 = f1 * 1.45f;
	float g1, g2;
	band_set(f1, 110.0f, &v->fk, &v->fq, &g1);
	band_set(f2, 160.0f, &v->idx, &v->fb, &g2);
	v->bend = g1 * 2.4f;
	v->iinc2 = g2 * (0.9f + 0.8f * tone);
	const float e2 = v->env * v->env;
	const float a = e2 * v->vel * 0.8f * clampf(1.0f - (v->note - 76.0f) * 0.03f, 0.6f, 1.0f);
	v->ainc = (a - v->amp) * ctl_inv;
	if (a <= 0.0f && v->amp < 0.0002f)
		v->amp = v->ainc = 0.0f;
}
static int vox_render(chan *c, float *A, float *B)
{
	nvoice *v = &c->v[0];
	if (v->amp <= 0.0f && v->ainc <= 0.0f)
		return 0;
	uint32_t pc = v->pc;
	const uint32_t ic = v->ic;
	float amp = v->amp, y1 = v->f1, y2 = v->f2, z1 = v->idx2, z2 = v->menv2;
	const float ai = v->ainc, a1 = v->fk, b1 = v->fq, g1 = v->bend, a2 = v->idx, b2 = v->fb, g2 = v->iinc2;
	for (uint32_t j = 0; j < VSUB; j++) {
		const float s = nb_saw(pc, ic);
		const float n1 = a1 * y1 - b1 * y2 + g1 * s;
		const float n2 = a2 * z1 - b2 * z2 + g2 * s;
		y2 = y1; y1 = n1;
		z2 = z1; z1 = n2;
		const float y = (n1 + n2) * amp * 0.7071f;
		A[j] += y;
		B[j] += y;
		pc += ic;
		amp += ai;
	}
	v->f1 = y1; v->f2 = y2; v->idx2 = z1; v->menv2 = z2;
	v->pc = pc; v->amp = amp;
	return 1;
}

/* ---- the pounding piano: the right hand's two notes (the chord's third and its fifth or seventh,
 * each led to the nearest of the last) on every eighth (ACTIVITY under 0.4: every beat), the beats
 * leaned on and two and four a little more; the left hand's root an octave under on one and three.
 * In 12/8 (GGF_TRIP) the right hand in triplets, each beat's second and third waiting their moment
 * (gg_pt). v[0] v[1] the right hand, v[2] the left ---- */
static int8_t gg_pn[GL_NCH][2];
static float gg_pt[GL_NCH][2], gg_pv[GL_NCH][2];
static void gg_strike(chan *c, int ch, int k, int note, float vel)
{
	nvoice *v = &c->v[k];
	if (!sounding(v))
		make_room(v);
	nv_trigger(v, (float)note, vel, (float)(1 + stepped(P.ch[ch][CP_CHAR], 3)), k & 1);
}
static void gg_piano_step(chan *c, int ch, uint32_t step, float act, int base)
{
	const int s16 = (int)(step & 15u), trip = (gg_f & GGF_TRIP) != 0;
	const int every = trip || act < 0.4f ? 4 : 2;
	if ((step % (uint32_t)every) != 0u)
		return;
	const int top = chord_n > 3 ? 3 : 2;
	int a = place(chord_pc[1], gg_pn[ch][0] > 0 ? (float)gg_pn[ch][0] : (float)(base + 4), base, base + 12);
	int b = place(chord_pc[top], (float)(a + 4), a + 1, a + 12);
	gg_pn[ch][0] = (int8_t)a;
	gg_pn[ch][1] = (int8_t)b;
	float vel = (s16 & 3) ? 0.46f : (s16 == 4 || s16 == 12) ? 0.66f : 0.6f;
	vel = (vel + 0.06f * rnd()) * (gg_chorus ? 1.08f : 1.0f);
	gg_strike(c, ch, 0, a, vel * 1.3f);
	gg_strike(c, ch, 1, b, vel * 1.25f);
	if ((s16 & 7) == 0)                               /* the left hand: the root, on one and three */
		gg_strike(c, ch, 2, place(chord_pc[0], (float)(base - 12), base - 17, base - 6), (0.62f + 0.06f * rnd()) * 1.35f);
	if (trip) {
		const float beat = 60.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
		gg_pt[ch][0] = beat * (1.0f / 3.0f);
		gg_pt[ch][1] = beat * (2.0f / 3.0f);
		gg_pv[ch][0] = (0.44f + 0.05f * rnd()) * 1.3f;
		gg_pv[ch][1] = (0.48f + 0.05f * rnd()) * 1.3f;
	}
	c->glow = vel;
}
static void gg_piano_control(chan *c, int ch, float sdt)
{
	for (int k = 0; k < 2; k++)
		if (gg_pt[ch][k] > 0.0f) {
			gg_pt[ch][k] -= sdt;
			if (gg_pt[ch][k] <= 0.0f && playing) {
				gg_pt[ch][k] = 0.0f;
				gg_strike(c, ch, 0, gg_pn[ch][0], gg_pv[ch][k]);
				gg_strike(c, ch, 1, gg_pn[ch][1], gg_pv[ch][k] * 0.96f);
			}
		}
}
/* the sequencer's share: the piano's pounding, the music box's phrases on the lead's channel.
 * 1: done (the voice's own way skipped) */
static int gg_step(chan *c, int ch, uint32_t step, float act, int base)
{
	if (c->voice == GV_PIANO && (gg_f & GGF_POUND)) {
		gg_piano_step(c, ch, step, act, base);
		return 1;
	}
	if (c->voice == GV_MBOX && (gg_f & GGF_BOX) && ch == C_LEAD[32 + gg_x - 1]) {
		phrase_step(c, ch, step, base);
		return 1;
	}
	return 0;
}

/* ---- the swoon: now and then (every 30 to 60 s; deep, 14 to 30) the whole band's pitch sags, a
 * quarter to half a semitone (deep, half to nearly a whole one), over 5 to 9 s (deep, 7 to 13),
 * with a seasick wobble on it, and comes back. The reverb and the echo keep what they were given
 * at the old pitch, so the room smears against the band as it bends: the floor tilting ---- */
static float gg_sw_t = -1.0f, gg_sw_len, gg_sw_depth, gg_sw_wait = 20.0f, gg_sw_now;   /* (now: the sag, semitones) */
static void gg_swoon_reset(void)
{
	gg_sw_t = -1.0f;
	gg_sw_len = gg_sw_depth = gg_sw_now = 0.0f;
	gg_sw_wait = gg_f & GGF_DEEP ? 12.0f : 24.0f;
}
static float gg_swoon(float dt)
{
	if (!(gg_f & GGF_SWOON))
		return 1.0f;
	const int deep = (gg_f & GGF_DEEP) != 0;
	if (gg_sw_t < 0.0f) {
		gg_sw_wait -= dt;
		if (gg_sw_wait > 0.0f)
			return 1.0f;
		gg_sw_t = 0.0f;
		gg_sw_len = deep ? 7.0f + 6.0f * rnd() : 5.0f + 4.0f * rnd();
		gg_sw_depth = deep ? 0.55f + 0.35f * rnd() : 0.25f + 0.2f * rnd();
	}
	gg_sw_t += dt;
	if (gg_sw_t >= gg_sw_len) {
		gg_sw_t = -1.0f;
		gg_sw_wait = deep ? 14.0f + 16.0f * rnd() : 30.0f + 30.0f * rnd();
		gg_sw_now = 0.0f;
		return 1.0f;
	}
	const float x = gg_sw_t / gg_sw_len;
	float x3 = 3.0f * x;
	x3 -= (float)(int)x3;
	const float sag = 0.5f - 0.5f * sin_u((uint32_t)(x * 4294967295.0f) + 0x40000000u);   /* 0 .. 1 .. 0 */
	const float wob = 0.25f * sin_u((uint32_t)(x3 * 4294967295.0f));
	gg_sw_now = gg_sw_depth * sag * (1.0f + wob);
	return fexp2(-gg_sw_now * (1.0f / 12.0f));
}

/* a fresh start: the swoon's clock, the piano's hands and waiting triplets, as at power-on */
static void gg_fresh(void)
{
	gg_swoon_reset();
	memset(gg_pn, 0, sizeof gg_pn);
	memset(gg_pt, 0, sizeof gg_pt);
	memset(gg_pv, 0, sizeof gg_pv);
}

/* (for a page: 0 the key's lift so far, semitones; 1 the rounds played; 2 1 in a chorus round;
 * 3 the swoon's sag now, cents; 4 which of the eight, 1 to 8, or 0) */
int gl_gg_info(int k)
{
	switch (k) {
	case 0: return gg_key;
	case 1: return gg_rounds;
	case 2: return gg_chorus;
	case 3: return (int)(gg_sw_now * 100.0f + 0.5f);
	case 4: return gg_x;
	default: return 0;
	}
}
