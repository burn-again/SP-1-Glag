/* SPDX-License-Identifier: MIT
 * The tuning pages' small instruments, as voices of Glag's (the end of tune_glag2.h; numbers from GV_TINY on). Never in the firmware.
 *
 *   Tiny ones      the light drums' ways of making a sound (drums.c, after TINY's Lich drums in glag_kit.h) with the key's pitch: a skin, a wooden
 *                  bar, a bell, iron, a string, a low drum, the NES's triangle, a drop, a breath, beads, two 1-bit squares, the NES's short noise,
 *                  a rungler, a gendy. The last two are held to the key as well: the rungler's leaps are octaves and fifths, the gendy's round is as
 *                  long as the note's.
 *   Caught notes   the last third of a second of everything else that plays (12 kHz, 16 bits: 8 KB), a wave of it at a time, once a period of the
 *                  note: the music's colour now, at the key's pitch. It never hears itself.
 *   Caught kit     the same sound as a kick, a snare and a hat.
 * And Glag's own Grains: with keys here they read what everything has played, not only what was sent to the echo, and at an octave, a fifth, a fourth,
 * so that they stay in the music's key. */
#define HT_SR VSR
#define HT_V 4
#define HT_LONG (KS_BUF / HT_V)         /* a string's memory is the channel's own: down to 31 Hz */
#ifdef CX_DEVICE
#define EAR_N 2u                        /* (nobody in these pieces catches anything) */
#else
#define EAR_N 4096u
#endif
typedef struct {
	uint8_t on, key, stage, fresh;  /* stage: 0 struck, 1 to 4 a key's: up, down to where it stays, let go */
	int left, late;
	float f, env, dec, amp, a, b, lo, ba, l2, last;       /* f: turns a sample */
	uint32_t p, q, ip, iq;
	float c[4], r[4], y1[4], y2[4];
	int m, n, i;
	int32_t x, w0, w1;
	uint32_t flip;
	uint8_t reg, pt;
	float dac, y[6], d[6], sum;
	float ph, at[2], g[2], mu[2], src, sg, smu;            /* a wave of what was caught, and the one before it */
	int age;
} hit_v;
#ifndef HT_X
#define HT_X 0                          /* places beside Glag's channels (side C's tuner; hx_... at the end): these players need nothing of a channel but a string's memory */
#endif
#define HT_N (GL_NCH + HT_X)
static struct { hit_v v[HT_V]; float dc; uint8_t voice; } ht[HT_N];
typedef struct { float a, d, s, r; } ht_keys;
#if HT_X
typedef struct { uint8_t voice; int who; float len, chr, tone, echo, verb, echo0, verb0, pan, host, was, seen; ht_keys k; tune_eq q; float dim; uint8_t dimv; } hx_place;
static hx_place hx[HT_X];
static int ht_voice(int ch) { return ch < GL_NCH ? CH[ch].voice : hx[ch - GL_NCH].voice; }
static float ht_len(int ch) { return ch < GL_NCH ? P.ch[ch][CP_LENGTH] : hx[ch - GL_NCH].len; }
static float ht_chr(int ch) { return ch < GL_NCH ? P.ch[ch][CP_CHAR] : hx[ch - GL_NCH].chr; }
static float ht_tone(int ch) { return ch < GL_NCH ? eff_tone(ch) : hx[ch - GL_NCH].tone; }
static ht_keys ht_key(int ch) { return ch < GL_NCH ? (ht_keys){held[ch].a, held[ch].d, held[ch].s, held[ch].r} : hx[ch - GL_NCH].k; }
#else
static int ht_voice(int ch) { return CH[ch].voice; }
static float ht_len(int ch) { return P.ch[ch][CP_LENGTH]; }
static float ht_chr(int ch) { return P.ch[ch][CP_CHAR]; }
static float ht_tone(int ch) { return eff_tone(ch); }
static ht_keys ht_key(int ch) { return (ht_keys){held[ch].a, held[ch].d, held[ch].s, held[ch].r}; }
#endif
#ifdef CX_DEVICE                         /* (the strings' memory: one of the two blocks the channels share) */
#define HT_KS(ch) ks_pool[0]
#else
#define HT_KS(ch) CH[(ch) < GL_NCH ? (ch) : 0].ks
#endif
static uint32_t ht_rn = 0x9E3779B9u;
static inline float ht_white(void) { ht_rn = ht_rn * 1664525u + 1013904223u; return (float)(int32_t)ht_rn * (1.0f / 2147483648.0f); }
static float ht_sin(float x) { const float y = x * x; return x * (1.0f - y * (1.0f / 6.0f) * (1.0f - y * (1.0f / 20.0f) * (1.0f - y * (1.0f / 42.0f)))); }
static float ht_fall(float t) { return fexp2(-9.96578f / (HT_SR * (t < 0.002f ? 0.002f : t))); }
static inline float ht_sine(uint32_t p) { const float x = (float)(int32_t)p * (1.0f / 536870912.0f); return x - 0.25f * x * __builtin_fabsf(x); }
/* one pole's step at hz */
static float ht_pole(float hz) { const float w = 6.2831853f * (hz > 7000.0f ? 7000.0f : hz) * (1.0f / HT_SR); return w * (1.0f - 0.5f * w * (1.0f - w * (1.0f / 3.0f))); }

/* ---- what everything else plays ---- */
#ifdef GL_HOST_DESCENTS
extern
#endif
float gl_heard_in[12];                  /* and what plays outside this Glag: 12 kHz, this ms's (added to, then taken) */
static int16_t ear[EAR_N];
#ifdef CX_DEVICE
static uint8_t mono_was;                /* (glag_engine.c: one speaker) */
#endif
static float ear_own[VSUB], ear_lv, ear_hot, ear_top, own_lv, far_lv, far_ph;
static uint32_t ear_w, ear_end, ear_at;          /* ear_end: where sound ended last, ear_at: its loudest moment of late */
#ifdef CX_DEVICE
#define FAR_N 2u                        /* (nobody in these pieces reads it) */
#else
#define FAR_N 32768u
#endif
static int16_t far_[FAR_N];             /* the echo's tape, as Grains have it: 4 s at 8 kHz */
static uint32_t far_w;
static float far_acc;
static void hits_own(const float *a, float g)
{
	for (uint32_t i = 0; i < VSUB; i++)
		ear_own[i] += a[i] * g;
}
static void hits_hear(const float *l, const float *r)
{
#ifdef GL_HOST_DESCENTS                 /* (the second Glag has no such players: what it plays is heard by the first) */
	for (int i = 0; i < 12; i++)
		gl_heard_in[i] += 0.25f * (l[2 * i] + r[2 * i] + l[2 * i + 1] + r[2 * i + 1]);
	return;
#endif
	float x[12], e = 0.0f, o = 0.0f;
	for (int i = 0; i < 12; i++) {
		const float w = 0.25f * (ear_own[2 * i] + ear_own[2 * i + 1]);
		o += w * w;
		x[i] = 0.25f * (l[2 * i] + r[2 * i] + l[2 * i + 1] + r[2 * i + 1]) - w + gl_heard_in[i];
		gl_heard_in[i] = 0.0f;
		ear_own[2 * i] = ear_own[2 * i + 1] = 0.0f;
		e += x[i] * x[i];
	}
	/* (while nothing plays it keeps what it has: a sound's last 20 dB down are not taken, or it would fill up with silence) */
	ear_lv = e > ear_lv ? ear_lv + 0.3f * (e - ear_lv) : ear_lv * 0.95f;
	ear_top = ear_lv > ear_top ? ear_lv : ear_top * 0.9998f;
	own_lv = o > own_lv ? own_lv + 0.1f * (o - own_lv) : own_lv * 0.9995f;      /* (its own echo and room come back in the mix: not to be caught again) */
	ear_hot *= 0.988f;
	if (ear_lv > 12.0f * 4e-7f && ear_lv > 0.01f * ear_top && ear_lv > 0.05f * own_lv) {
		if (e > ear_hot) {
			ear_hot = e;
			ear_at = ear_w;
		}
		for (int i = 0; i < 12; i++) {
			const float y = 24000.0f * x[i];
			ear[ear_w++ & (EAR_N - 1u)] = (int16_t)(y > 32767.0f ? 32767.0f : y < -32767.0f ? -32767.0f : y);
		}
		if (e > 0.01f * ear_top)
			ear_end = ear_w;
	} else
		ear_w = ear_end;
	if (ear_lv < 12.0f * 4e-7f || ear_lv < 0.001f * ear_top || ear_lv < 0.05f * own_lv)
		return;                         /* (nor does the longer tape take silence) */
	far_lv += 0.002f * (e - far_lv);
	for (int i = 0; i < 12; i++) {          /* (three samples into two) */
		far_acc += 0.5f * (x[i] - far_acc);
		far_ph += 2.0f / 3.0f;
		if (far_ph >= 1.0f) {
			far_ph -= 1.0f;
			const float y = 24000.0f * far_acc;
			far_[far_w++ & (FAR_N - 1u)] = (int16_t)(y > 32767.0f ? 32767.0f : y < -32767.0f ? -32767.0f : y);
		}
	}
}
static uint32_t far_now(void) { return far_w; }
static float far_read(uint32_t i, float f)
{
	const float a = (float)far_[i & (FAR_N - 1u)], b = (float)far_[(i + 1u) & (FAR_N - 1u)];
	return (a + (b - a) * f) * (1.0f / 24000.0f);
}
/* a grain's level: what it reads brought to about as loud whatever it is */
static float far_gain(void) { const float x = far_lv * (1.0f / 12.0f); return 0.035f * fexp2(-0.5f * flog2(x + 2e-6f)); }
/* a key's grains: the nearest of the pitches Glag's own have */
static float far_rate(int note)
{
	const int d = note - 60;
	return d < -8 ? 0.5f : d < -2 ? 0.75f : d < 4 ? 1.0f : d < 10 ? 1.5f : 2.0f;
}
static inline float ear_read(float at)
{
	const uint32_t i = (uint32_t)at;
	const float f = at - (float)i, a = (float)ear[i & (EAR_N - 1u)], b = (float)ear[(i + 1u) & (EAR_N - 1u)];
	return a + (b - a) * f;
}
/* the wave a caught note reads from now on: n samples of the ear, r a sample's step */
static void ear_take(hit_v *v, float n)
{
	const float back = n + 40.0f + 500.0f * (0.5f + 0.5f * ht_white());
	const uint32_t s = (ear_end - (uint32_t)back) & (EAR_N - 1u);
	float mu = 0.0f, e = 0.0f, k = 0.0f;
	const int step = n > 256.0f ? 6 : 2;
	for (int i = 0; i < (int)n; i += step) {
		const float w = (float)i / n, h = w * (1.0f - w), y = 0.25f * (float)(ear[(s + (uint32_t)i) & (EAR_N - 1u)] + ear[(s + (uint32_t)i + 1u) & (EAR_N - 1u)] + ear[(s + (uint32_t)i + 2u) & (EAR_N - 1u)] + ear[(s + (uint32_t)i + 3u) & (EAR_N - 1u)]);      /* (as loud as it is under 2 kHz: the note's own filter takes the rest) */
		mu += h * y;
		e += h * y * y;
		k += h;
	}
	mu /= k > 0.0f ? k : 1.0f;
	e = e / (k > 0.0f ? k : 1.0f) - mu * mu;
	v->src = (float)s;
	v->smu = mu;
	v->sg = fexp2(-0.5f * flog2((e > 0.0f ? e : 0.0f) + 60.0f));
	v->age = 0;
}
/* a ms of it: v->f turns a sample, k its colour's own step through the ear */
static void ear_wave(hit_v *v, float *o, float k, const float turn, const uint32_t many)
{
	const float span = 2.0f * k / turn;
	float ph = v->ph, a = v->at[0], b = v->at[1], ga = v->g[0], gb = v->g[1], ma = v->mu[0], mb = v->mu[1];
	for (uint32_t i = 0; i < many; i++) {
		ph += turn;
		if (ph >= 1.0f) {
			ph -= 1.0f;
			if (v->age > 3900 || v->age < 0)
				ear_take(v, span);
			b = a, gb = ga, mb = ma;
			a = v->src, ga = v->sg, ma = v->smu;
		}
		const float w = ph * ph * (3.0f - 2.0f * ph), x = (ear_read(a) - ma) * ga, y = (ear_read(b) - mb) * gb;
		o[i] = y + (x - y) * w;
		a += k;
		b += k;
	}
	v->age += VSUB;
	v->ph = ph, v->at[0] = a, v->at[1] = b, v->g[0] = ga, v->g[1] = gb, v->mu[0] = ma, v->mu[1] = mb;
}

/* ---- a note ---- */
/* partials over the first, their loudness, and how long they ring against it (drums.c) */
static const float HT_PART[4][3][4] = {
	{{1.0f, 1.593f, 2.136f, 2.653f}, {1.0f, 0.55f, 0.35f, 0.22f}, {1.0f, 0.60f, 0.45f, 0.35f}},
	{{1.0f, 3.98f, 10.1f, 0.0f}, {1.0f, 0.30f, 0.10f, 0.0f}, {1.0f, 0.30f, 0.12f, 0.0f}},
	{{1.0f, 2.756f, 5.404f, 8.933f}, {1.0f, 0.60f, 0.35f, 0.15f}, {1.0f, 0.75f, 0.45f, 0.25f}},
	{{1.0f, 1.51f, 2.42f, 3.76f}, {0.7f, 1.0f, 0.75f, 0.55f}, {1.0f, 0.80f, 0.65f, 0.50f}},
};
/* how long each rings (s, at LENGTH's middle and C4), and how loud it is (as loud as the marimba over the same line) */
static const float HT_T[16] = {0.55f, 0.5f, 2.4f, 1.6f, 1.4f, 0.5f, 0.6f, 0.22f, 0.0f, 0.9f, 0.5f, 0.45f, 0.7f, 0.0f, 0.0f, 0.0f};
static const float HT_G[16] = {1.35f, 1.57f, 0.62f, 0.64f, 2.57f, 1.51f, 1.68f, 2.4f, 2.32f, 2.32f, 1.43f, 2.19f, 3.1f, 1.08f, 0.68f, 1.0f};
static int ht_held(int k) { return k == GV_TINY_BREATH - GV_TINY || k == GV_TINY_GENDY - GV_TINY || k == GV_CAUGHT - GV_TINY; }
static void hits_cut(int ch)
{
	for (int i = 0; i < HT_V; i++)
		ht[ch].v[i].on = 0;
	ht[ch].dc = 0.0f;
}
static void hits_let(int ch, int note)
{
	for (int i = 0; i < HT_V; i++)
		if (ht[ch].v[i].key == note + 1) {
			ht[ch].v[i].key = 0;
			if (ht[ch].v[i].stage)
				ht[ch].v[i].stage = 4;
		}
}
static void ht_note(int ch, int note, float vel)
{
	const int voice = ht_voice(ch), k = voice - GV_TINY;
	if (ht[ch].voice != voice) {
		hits_cut(ch);
		ht[ch].voice = (uint8_t)voice;
	}
	const float len = ht_len(ch), chr = ht_chr(ch), tone = ht_tone(ch);
	int best = 0, again = 0;
	if (voice == GV_CAUGHTKIT)
		best = note == 36 ? 0 : note == 42 || note == 46 ? 2 : 1;
	else {
		float least = 1e9f;
		for (int i = 0; i < HT_V && !again; i++) {
			const hit_v *u = &ht[ch].v[i];
			const float x = !u->on ? -1.0f : u->env * u->amp * (u->stage == 4 || !u->key ? 0.3f : 1.0f);
			if (u->on && (int)u->l2 == note && u->on == k + 1)
				best = i, again = 1;
			else if (x < least)
				least = x, best = i;
		}
	}
	hit_v *v = &ht[ch].v[best];
	if (v->on)
		ht[ch].dc += v->last;
	const float f = mtof((float)note), key = clampf(fexp2((60.0f - (float)note) * (1.0f / 30.0f)), 0.5f, 1.7f);
	const float t = HT_T[k] * expmap(len, 0.3f, 3.33f) * key;
	const hit_v was = *v;
	*v = (hit_v){.on = (uint8_t)(k + 1), .key = (uint8_t)(note + 1), .f = f * (1.0f / HT_SR), .env = 1.0f, .dec = ht_fall(t), .amp = HT_G[k] * vel, .fresh = 1};
	v->l2 = (float)note;
	v->left = (int)(0.85f * t * HT_SR);
	v->ip = (uint32_t)(v->f * 4294967296.0f);
	notes_fired++;
	switch (voice) {
	case GV_TINY: case GV_TINY_BAR: case GV_TINY_BELL: case GV_TINY_IRON: {
		const float (*p)[4] = HT_PART[k], br = 0.45f + 0.95f * tone, st = 0.8f + 0.4f * chr;
		float b = v->amp;
		v->late = (int)(0.4f * (float)v->left);
		for (int i = 0; i < 4; i++, b *= br) {
			const float fi = f * (1.0f + (p[0][i] - 1.0f) * st);
			if (p[0][i] <= 0.0f || fi > 8000.0f)
				break;
			const float half = 3.14159265f * fi * (1.0f / HT_SR), s = ht_sin(half < 1.1f ? half : 1.1f), r = ht_fall(t * p[2][i]);
			const float cs = 1.0f - 2.0f * s * s, sn = 2.0f * s * __builtin_sqrtf(1.0f - s * s);
			v->c[i] = 2.0f * r * cs;
			v->r[i] = r * r;
			v->y2[i] = -p[1][i] * b * sn;
			if (again && was.m > i) {       /* (struck while it rings: the stroke is added) */
				v->y1[i] = was.y1[i];
				v->y2[i] += was.y2[i];
			}
			v->m = i + 1;
		}
		if (again)
			ht[ch].dc -= v->last = was.last;
		v->a = k == 0 ? 0.05f * vel * (0.4f + tone) : 0.0f;      /* (the hand on the skin) */
		break;
	}
	case GV_TINY_STRING: {
		const float T = HT_SR / f;
		int n = (int)(T - 0.1f);
		n = n < 8 ? 8 : n > HT_LONG ? HT_LONG : n;
		const float a = clampf(T - (float)n, 0.1f, 0.95f), g = 32768.0f * fexp2(-9.96578f * T / (HT_SR * 1.6f * t));
		v->n = v->late = n;
		v->m = best * HT_LONG;
		v->w0 = (int32_t)((1.0f - a) * g);
		v->w1 = (int32_t)(a * g);
		const float x = chr * chr * chr;
		v->flip = (uint32_t)(65535.0f * 0.5f * x * x * x);
		v->b = 0.12f + 0.75f * tone * tone;
		v->dec = 1.0f;
		v->left = (int)(1.6f * t * HT_SR);
		break;
	}
	case GV_TINY_LOW: case GV_TINY_TRI: case GV_TINY_DROP:
		v->a = k == GV_TINY_DROP - GV_TINY ? -(0.25f + 0.5f * chr) : k == GV_TINY_LOW - GV_TINY ? 1.8f * chr : 0.8f * chr;
		v->b = 1.0f;
		v->c[0] = fexp2(-1.0f / (k == GV_TINY_DROP - GV_TINY ? 26.0f : 11.0f));
		v->p = again ? was.p : 0;
		if (again) {
			ht[ch].dc -= was.last;
			v->last = was.last;
		}
		v->lo = was.on ? was.lo : 0.0f, v->ba = was.on ? was.ba : 0.0f;
		break;
	case GV_TINY_BEADS: {
		const float fc = f < 110.0f ? 2.0f * f : f > 6000.0f ? 6000.0f : f, half = 3.14159265f * fc * (1.0f / HT_SR), s = ht_sin(half < 1.1f ? half : 1.1f), r = 1.0f - 0.13f * fc * (1.0f / HT_SR) - 0.0004f;
		v->c[0] = 2.0f * r * (1.0f - 2.0f * s * s);
		v->r[0] = r * r;
		v->a = (30.0f + 500.0f * chr * chr) * (1.0f / HT_SR);
		v->amp *= __builtin_sqrtf(1.0f - r) * fexp2(-0.5f * flog2(v->a * HT_SR * (1.0f / 155.0f)));
		if (was.on) {
			v->y1[0] = was.y1[0] * was.amp / v->amp;
			v->y2[0] = was.y2[0] * was.amp / v->amp;
			ht[ch].dc -= was.last;
			v->last = was.last;
		}
		break;
	}
	case GV_TINY_CLANK: {
		static const float R[5] = {1.4983f, 1.0031f, 2.0034f, 2.9966f, 4.0075f};
		v->iq = (uint32_t)(v->f * R[(int)(4.99f * clampf(chr, 0.0f, 1.0f))] * 4294967296.0f);
		v->q = 0x40000000u;
		break;
	}
	case GV_TINY_CHIP:
		v->n = chr < 0.34f ? 15 : chr < 0.67f ? 31 : 127;
		break;
	case GV_TINY_RUNG:
		v->reg = (uint8_t)(1u | (ht_rn >> 24));
		v->dac = 0.4f;
		v->n = f > 4000.0f ? 250 : 1 + (int)(0.06f * f);
		v->a = chr < 0.25f ? 0.5f : chr < 0.45f ? 0.75f : chr < 0.7f ? 1.5f : chr < 0.9f ? 2.0f : 1.37f;
		v->b = 1.0f;
		break;
	case GV_TINY_GENDY:
		for (int i = 0; i < 6; i++) {
			v->y[i] = ht_sin(1.0471976f * (float)(i < 3 ? i : i - 3) * 0.9f) * (i < 3 ? 1.0f : -1.0f) + 0.35f * ht_white();
			v->d[i] = 1.0f;
		}
		v->sum = 6.0f;
		break;
	case GV_CAUGHT:
		v->age = -1 - best * 700;
		ear_take(v, HT_SR / f);
		v->age = best * 900;
		v->at[0] = v->at[1] = v->src;
		v->g[0] = v->sg;
		v->mu[0] = v->smu;
		break;
	case GV_CAUGHTKIT: {
		static const float T[3] = {0.34f, 0.16f, 0.055f};
		const float len_ = expmap(len, 0.4f, 2.5f) * (note == 46 ? 3.5f : note == 37 || note == 40 ? 0.6f : 1.0f) * T[best];
		v->dec = ht_fall(2.0f * len_);
		v->left = (int)(2.0f * len_ * HT_SR);
		v->m = best;
		uint32_t s = ear_at - 60u;
		if (ear_end - s > EAR_N - 1300u || ear_end - s < 2000u)
			s = ear_end - 2400u;
		v->src = (float)(s & (EAR_N - 1u));
		if (best == 0) {
			v->f = 52.0f * (1.0f / HT_SR);
			v->ip = (uint32_t)(v->f * 4294967296.0f);
			v->a = 2.2f;
			v->b = 1.0f;
			ear_take(v, 0.5f * HT_SR / 100.0f);
			v->at[0] = v->at[1] = v->src;
			v->g[0] = v->sg;
			v->mu[0] = v->smu;
			v->age = 0;
		} else {
			float e = 0.0f;
			for (int i = 0; i < 960; i += 8) {
				const float y = (float)ear[(s + (uint32_t)i) & (EAR_N - 1u)];
				e += y * y;
			}
			v->sg = fexp2(-0.5f * flog2(e * (1.0f / 120.0f) + 60.0f));
			v->at[0] = v->src;
		}
		v->amp = (best == 0 ? 0.48f : 1.2f) * HT_G[k] * vel;
		break;
	}
	default: ;
	}
	if (ht_held(k)) {
		v->stage = 1;
		v->env = again && was.stage ? was.env : 0.0f;
		v->left = 1 << 30;
		if (again) {                            /* (a key struck again while it sounds goes on from there) */
			hit_v u = was;
			u.key = v->key, u.stage = 1, u.amp = v->amp;
			*v = u;
			ht[ch].dc -= was.last;
		}
	}
}

/* ---- a ms of each ---- */
#define HT_PAIR(m) const float c##m = v->c[m], r##m = v->r[m]; float a##m = v->y1[m], b##m = v->y2[m];
#define HT_NEXT(m, y1, y2) y2##m = c##m * y1##m - r##m * y2##m;
static void ht_modes(hit_v *v, float *o)
{
	HT_PAIR(0)
	HT_PAIR(1)
	if (v->m > 2 && v->left > v->late) {
		HT_PAIR(2)
		HT_PAIR(3)
		for (uint32_t i = 0; i < VSUB; i += 2) {
			HT_NEXT(0, a, b) HT_NEXT(1, a, b) HT_NEXT(2, a, b) HT_NEXT(3, a, b)
			o[i] = b0 + b1 + b2 + b3;
			HT_NEXT(0, b, a) HT_NEXT(1, b, a) HT_NEXT(2, b, a) HT_NEXT(3, b, a)
			o[i + 1] = a0 + a1 + a2 + a3;
		}
		v->y1[2] = a2, v->y2[2] = b2, v->y1[3] = a3, v->y2[3] = b3;
	} else
		for (uint32_t i = 0; i < VSUB; i += 2) {
			HT_NEXT(0, a, b) HT_NEXT(1, a, b)
			o[i] = b0 + b1;
			HT_NEXT(0, b, a) HT_NEXT(1, b, a)
			o[i + 1] = a0 + a1;
		}
	v->y1[0] = a0, v->y2[0] = b0, v->y1[1] = a1, v->y2[1] = b1;
	if (v->a > 0.002f) {
		float k = v->a, l = v->lo;
		for (uint32_t i = 0; i < VSUB; i++) {
			l += 0.4f * (k * ht_white() - l);
			o[i] += l;
			k *= 0.97f;
		}
		v->a *= 0.4814f;
		v->lo = l;
	}
	v->env *= v->dec * v->dec * v->dec * v->dec;    /* (only to know which is quietest) */
}
static void ht_string(int16_t *ks, hit_v *v, float *o)
{
	int16_t *b = ks + v->m;
	const int n = v->n;
	int i0 = v->i;
	if (v->late > 0) {                      /* its first time round it is plucked: noise, as bright as the tone */
		float z = v->lo;
		for (int i = 0, j = i0; i < (int)VSUB; i++) {
			z += v->b * (ht_white() - z);
			b[j] = (int16_t)(16000.0f * z);
			j = j + 1 < n ? j + 1 : 0;
		}
		v->late -= VSUB;
		v->lo = z;
	}
	const float g = v->amp * (1.0f / 16000.0f);
	const int32_t w0 = v->w0, w1 = v->w1;
	const uint32_t p = v->flip;
	int32_t x = v->x;
	if (p > 2000u) {
		uint32_t r = ht_rn;
		for (uint32_t i = 0; i < VSUB; i++) {
			const int32_t y = b[i0], w = (y * w0 + x * w1 + 16384) >> 15;
			r = r * 1664525u + 1013904223u;
			b[i0] = (int16_t)(r >> 16 < p ? -w : w);
			x = y;
			i0 = i0 + 1 < n ? i0 + 1 : 0;
			o[i] = g * (float)y;
		}
		ht_rn = r;
	} else {                                /* (to the end of the string, then from its start) */
		for (int left = VSUB; left;) {
			const int run = n - i0 < left ? n - i0 : left;
			int16_t *q = b + i0, *const end = q + run;
			for (; q < end; q++) {
				const int32_t y = *q;
				*q = (int16_t)((y * w0 + x * w1 + 16384) >> 15);
				x = y;
				*o++ = g * (float)y;
			}
			left -= run;
			i0 = i0 + run == n ? 0 : i0 + run;
		}
		ht_rn = ht_rn * 1664525u + 1013904223u;
		if (ht_rn >> 16 < 24u * p)      /* (now and then one of its samples turns over) */
			b[i0] = (int16_t)-b[i0];
	}
	v->i = i0;
	v->x = x;
	v->env *= 0.997f;
}
static void ht_body(hit_v *v, float *o, const int tri, float k)
{
	float q = v->b, env = v->env * v->amp, lo = v->lo, ba = v->ba;
	const float dec = v->dec, env0 = env;
	uint32_t ph = v->p;
	q *= v->c[0];
	const uint32_t inc = (uint32_t)(v->f * (1.0f + v->a * q) * 4294967296.0f);
	if (tri)
		for (uint32_t i = 0; i < VSUB; i++) {      /* 32 steps, 4 bits; and what is sharp about them taken off */
			const int s = (int)((ph + 0x40000000u) >> 27);
			lo += k * (env * ((float)(s < 16 ? 2 * s - 15 : 47 - 2 * s) * (1.0f / 15.0f)) - lo);
			ba += k * (lo - ba);
			o[i] = ba;
			ph += inc;
			env *= dec;
		}
	else
		for (uint32_t i = 0; i < VSUB; i++) {
			ph += inc;
			o[i] = env * ht_sine(ph);
			env *= dec;
		}
	v->env *= env0 > 0.0f ? env / env0 : 0.0f;
	v->p = ph;
	v->b = q;
	v->lo = lo;
	v->ba = ba;
}
static void ht_beads(hit_v *v, float *o)
{
	float env = v->env, s = v->lo, y1 = v->y1[0], y2 = v->y2[0];
	const float dec = v->dec, a = v->amp, c = v->c[0], r = v->r[0];
	const uint32_t p = (uint32_t)(v->a * 4294967295.0f);
	for (uint32_t i = 0; i < VSUB; i++) {
		ht_rn = ht_rn * 1664525u + 1013904223u;
		if (ht_rn < p)
			s += env;
		s *= 0.985f;
		const float y = c * y1 - r * y2 + s * ht_white();
		o[i] = a * (y - y2);
		y2 = y1;
		y1 = y;
		env *= dec;
	}
	v->lo = s;
	v->y1[0] = y1;
	v->y2[0] = y2;
	v->env = env;
}
/* two 1-bit squares, one against the other; or a row of n random bits, as long as the note's turn: through two poles at k */
static void ht_bits(hit_v *v, float *o, const int row, float k)
{
	static const uint32_t W15 = 0x00002C9Au, W31 = 0x2C6E8AF9u, W127[4] = {0x5DB3D3AEu, 0x90B1F06Fu, 0x3A42C7D4u, 0x67E508DBu};
	float env = v->env * v->amp, lo = v->lo, ba = v->ba, hp = v->c[0];
	const float dec = v->dec, env0 = env;
	uint32_t p = v->p, q = v->q;
	const uint32_t n = (uint32_t)v->n, *w = n == 15 ? &W15 : n == 31 ? &W31 : W127;
	float up = v->fresh ? 0.0f : 1.0f;
	const float du = v->fresh ? 1.0f / 24.0f : 0.0f;
	for (uint32_t i = 0; i < VSUB; i++) {
		p += v->ip;
		int s;
		if (row) {
			const uint32_t j = ((p >> 16) * n) >> 16;
			s = (w[j >> 5] >> (j & 31u)) & 1u;
		} else {
			q += v->iq;
			s = (p ^ q) >> 31;
		}
		up += du;
		const float x = s ? env * up : -env * up;
		hp += 0.012f * (x - hp);
		lo += k * (x - hp - lo);
		ba += k * (lo - ba);
		o[i] = ba;
		env *= dec;
	}
	v->env *= env0 > 0.0f ? env / env0 : 0.0f;
	v->p = p, v->q = q, v->lo = lo, v->ba = ba, v->c[0] = hp;
}
/* the next ones have nothing above 5 kHz: they run at 12 kHz, 12 samples a ms, and are drawn out to 24 */
#define HT_H (VSUB / 2)
static inline void ht_twice(hit_v *v, const float *x, float *o)
{
	float a = v->last;
	for (uint32_t i = 0; i < HT_H; i++) {
		o[2 * i] = 0.5f * (a + x[i]);
		o[2 * i + 1] = a = x[i];
	}
}
static void ht_rungler(hit_v *v, float *o, float tone)
{
	static const float LEAP[8] = {1.0f, 1.0f, 2.0f, 0.5f, 1.0f, 1.5f, 1.0f, 2.0f};
	float env = v->env, lo = v->lo, ba = v->ba, c = v->c[0];
	uint32_t p = v->p, q = v->q;
	uint32_t ip = (uint32_t)(2.0f * (float)v->ip * v->b), iq = (uint32_t)(2.0f * v->f * v->a * 4294967296.0f);
	const float dec = v->dec * v->dec, a = v->amp;
	float z[HT_H];
	for (uint32_t i = 0; i < HT_H; i++) {
		const uint32_t was = p;
		p += ip;
		q += iq;
		if (p < was || c == 0.0f) {             /* the first one's turn takes in a bit of the second */
			v->pt = (uint8_t)(v->pt + 1u);
			if (v->pt >= v->n || c == 0.0f) {
				v->pt = 0;
				v->reg = (uint8_t)(v->reg << 1 | ((q >> 31) ^ (v->reg >> 7)));
				v->dac = (float)(v->reg & 7u) * (1.0f / 7.0f);
				v->b = LEAP[v->reg & 7u];
				ip = (uint32_t)(2.0f * (float)v->ip * v->b);
				const float x = v->f * HT_SR * (1.5f + 9.0f * tone) * (0.4f + 1.2f * v->dac) * (0.4f + 0.6f * env);
				c = 2.0f * ht_sin(6.2831853f * (x > 2600.0f ? 2600.0f : x) * (1.0f / HT_SR));
			}
		}
		const float ta = 1.0f - (float)__builtin_abs((int32_t)p >> 1) * (1.0f / 536870912.0f), tb = 1.0f - (float)__builtin_abs((int32_t)q >> 1) * (1.0f / 536870912.0f);
		env *= dec;
		lo += c * ba;
		ba += c * (ta * (0.55f + 0.45f * tb) * env - lo - 0.7f * ba);
		z[i] = a * (0.7f * lo + ba);
	}
	v->c[0] = c, v->p = p, v->q = q, v->lo = lo, v->ba = ba, v->env = env;
	ht_twice(v, z, o);
}
/* a key's shape: a ms of it, from env to what this gives */
static float ht_shape(hit_v *v, int ch, float dt)
{
	const ht_keys k = ht_key(ch);
	float e = v->env;
	if (v->stage == 1) {
		e += dt / k.a;
		if (e >= 1.0f) {
			e = 1.0f;
			v->stage = 2;
		}
	} else if (v->stage == 2)
		e += (k.s - e) * (1.0f - dcoef(k.d, dt));
	else {
		e *= dcoef(k.r, dt);
		if (e < 0.0008f) {
			e = 0.0f;
			v->left = 0;
		}
	}
	return e;
}
static void ht_breath(hit_v *v, float *o, float e1, float chr)
{
	const float q = 0.03f + 0.3f * chr * chr, x = v->f * 6.2831853f, f = 2.0f * ht_sin(x > 0.6f ? 0.6f : x), de = (e1 - v->env) * (1.0f / HT_H), a = 0.75f * v->amp * __builtin_sqrtf(q / (v->f * 20.0f + 0.05f));
	float z[HT_H];
	float env = v->env, lo = v->lo, ba = v->ba;
	for (uint32_t i = 0; i < HT_H; i++) {
		env += de;
		lo += f * ba;
		ba += f * (ht_white() * env - lo - q * ba);
		z[i] = a * ba;
	}
	v->lo = lo, v->ba = ba;
	ht_twice(v, z, o);
}
static void ht_gendy(hit_v *v, float *o, float e1, float chr, float k)
{
	const float de = (e1 - v->env) * (1.0f / HT_H), a = v->amp, w = 0.03f + 0.5f * chr * chr, turn = 2.0f * v->f;
	float z[HT_H];
	float env = v->env, ph = v->ph, lo = v->lo, ba = v->ba;
	int i0 = v->pt;
	for (uint32_t i = 0; i < HT_H; i++) {
		ph += turn * v->sum * v->a;
		if (v->a == 0.0f || ph >= 1.0f) {       /* the point just left takes a step of its own */
			ph = v->a == 0.0f ? 0.0f : ph - 1.0f;
			float y = 0.985f * v->y[i0] + w * ht_white();
			v->y[i0] = y > 1.0f ? 2.0f - y : y < -1.0f ? -2.0f - y : y;
			y = v->d[i0] + 0.2f * w * ht_white();
			y = y < 0.6f ? 0.6f : y > 1.5f ? 1.5f : y;
			v->sum += y - v->d[i0];
			v->d[i0] = y;
			i0 = i0 == 5 ? 0 : i0 + 1;
			v->a = 1.0f / v->d[i0];
		}
		const float y0 = v->y[i0], y1 = v->y[i0 == 5 ? 0 : i0 + 1];
		env += de;
		lo += k * (env * (y0 + (y1 - y0) * ph) - lo);
		ba += k * (lo - ba);
		z[i] = a * ba;
	}
	v->ph = ph, v->lo = lo, v->ba = ba, v->pt = (uint8_t)i0;
	ht_twice(v, z, o);
}
static void ht_kit(hit_v *v, float *o, float tone, float chr)
{
	float env = v->env, lo = v->lo, ba = v->ba, hp = v->c[0];
	const float dec = v->dec, a = v->amp;
	if (v->m == 0) {                        /* a kick: a wave of it once a turn, falling, and a sine under it */
		float x[VSUB];
		v->b *= 0.955f;
		const float f = (52.0f + 26.0f * (tone - 0.5f)) * (1.0f / HT_SR) * (1.0f + v->a * v->b), k = ht_pole(140.0f + 700.0f * tone * tone);
		v->f = f;
		v->age = 0;
		ear_wave(v, x, 0.5f, f, VSUB);
		uint32_t p = v->p;
		const uint32_t ip = (uint32_t)(f * 4294967296.0f);
		const float w = 0.5f + 0.9f * chr;
		for (uint32_t i = 0; i < VSUB; i++) {
			p += ip;
			lo += k * (w * x[i] * env - lo);
			ba += k * (lo - ba);
			o[i] = a * (1.6f * ba + 0.9f * env * ht_sine(p));
			env *= dec;
		}
		v->p = p;
	} else {                                /* a snare: as it was, half of it torn; a hat: three times as fast, all of it torn, its lows gone */
		const int hat = v->m == 2;
		const float st = hat ? 1.5f : 0.5f, k = ht_pole((hat ? 6500.0f : 2200.0f) * (0.4f + 1.2f * tone)), h = hat ? 0.75f : 0.06f, w = (hat ? 1.3f : 0.4f + 1.4f * chr) * v->sg, d = hat ? 0.0f : 0.9f * v->sg;
		float at = v->at[0], up = v->fresh ? 0.0f : 1.0f;
		const float du = v->fresh ? 1.0f / 24.0f : 0.0f;
		for (uint32_t i = 0; i < VSUB; i++) {
			const float x = ear_read(at);
			at += st;
			up += du;
			const float y = (d * x + w * x * ht_white()) * env * up;
			hp += h * (y - hp);
			lo += k * (y - hp - lo);
			ba += k * (lo - ba);
			o[i] = a * ba;
			env *= dec;
		}
		v->at[0] = at;
	}
	v->env = env, v->lo = lo, v->ba = ba, v->c[0] = hp;
}
static int ht_render(int ch, float *A)
{
	const int voice = ht_voice(ch);
	if (ht[ch].voice != voice) {
		hits_cut(ch);
		ht[ch].voice = (uint8_t)voice;
	}
	int any = 0;
	const float tone = ht_tone(ch), chr = ht_chr(ch), dt = 0.001f;
	for (int i = 0; i < HT_V; i++) {
		hit_v *v = &ht[ch].v[i];
		if (!v->on)
			continue;
		float o[VSUB];
		const float hz = v->f * HT_SR, up = 300.0f + hz * (1.0f + 1.5f * tone) + 5200.0f * tone * tone;
		any = 1;
		if (v->stage) {
			const float e = ht_shape(v, ch, dt);
			if (voice == GV_TINY_BREATH)
				ht_breath(v, o, e, chr);
			else if (voice == GV_TINY_GENDY)
				ht_gendy(v, o, e, chr, ht_pole(2.0f * up));
			else {
				float x[HT_H], env = v->env, lo = v->lo, ba = v->ba;
				const float de = (e - env) * (1.0f / HT_H), q = ht_pole(2.0f * up), a = v->amp;
				ear_wave(v, x, fexp2(2.0f * chr - 1.0f), 2.0f * v->f, HT_H);
				for (uint32_t j = 0; j < HT_H; j++) {
					env += de;
					lo += q * (env * x[j] - lo);
					ba += q * (lo - ba);
					x[j] = a * ba;
				}
				v->lo = lo, v->ba = ba;
				ht_twice(v, x, o);
			}
			v->env = e;
		} else
			switch (voice) {
			case GV_TINY_STRING: ht_string(HT_KS(ch), v, o); break;
			case GV_TINY_LOW: case GV_TINY_DROP: ht_body(v, o, 0, 0.0f); break;
			case GV_TINY_TRI: ht_body(v, o, 1, ht_pole(1.4f * up)); break;
			case GV_TINY_BEADS: ht_beads(v, o); break;
			case GV_TINY_CLANK: ht_bits(v, o, 0, ht_pole(0.7f * up)); break;
			case GV_TINY_CHIP: ht_bits(v, o, 1, ht_pole(0.7f * up)); break;
			case GV_TINY_RUNG: ht_rungler(v, o, tone); break;
			case GV_CAUGHTKIT: ht_kit(v, o, tone, chr); break;
			default: ht_modes(v, o);
			}
		v->fresh = 0;
		v->last = o[VSUB - 1];
		if ((v->left -= VSUB) <= 0) {
			v->on = 0;
			ht[ch].dc += v->last;
		}
		for (uint32_t j = 0; j < VSUB; j++)
			A[j] += o[j];
	}
	if (ht[ch].dc > 1e-5f || ht[ch].dc < -1e-5f) {   /* (one that was cut short goes in a ms or two) */
		float d = ht[ch].dc;
		for (uint32_t j = 0; j < VSUB; j++) {
			d *= 0.93f;
			A[j] += d;
		}
		ht[ch].dc = d;
		any = 1;
	}
	return any;
}
static void hits_note(chan *c, int ch, int note, float vel)
{
	c->glow = vel;
	ht_note(ch, note, vel);
}
static int hits_render(chan *c, float *A) { return ht_render((int)(c - CH), A); }
static int hits_units(int ch)
{
	int n = 0;
	for (int i = 0; i < HT_V; i++)
		n += ht[ch].v[i].on != 0;
	return n;
}
static void hits_init(uint32_t seed)
{
	ht_rn = seed ^ 0x9E3779B9u;
	for (int c = 0; c < HT_N; c++)
		hits_cut(c);
	/* (before anything has played there is a breath of noise to catch) */
	float l = 0.0f;
#ifdef CX_SAME                          /* (for a comparison: the same dice as the page) */
	for (int i = 0; i < 4096 + 32768 - 4; i++)
		ht_white();
#endif
	for (uint32_t i = 0; i < EAR_N; i++) {
		l += 0.15f * (ht_white() - l);
		ear[i] = (int16_t)(1500.0f * l);
	}
	float e = 0.0f;
	for (int i = 0; i < (int)FAR_N; i++) {
		l += 0.15f * (ht_white() - l);
		far_[i] = (int16_t)(1500.0f * l);
		e += l * l;
	}
	ear_w = ear_end = EAR_N, ear_at = EAR_N - 2400u;
	far_w = 32768u;
	far_lv = 12.0f * (1500.0f / 24000.0f) * (1500.0f / 24000.0f) * e * (1.0f / 32768.0f);
	ear_lv = ear_hot = ear_top = own_lv = far_acc = far_ph = 0.0f;
}
#if HT_X
/* ---- places of their own ----
 * These players beside the four channels: each with a level, a pan, sends, cuts and a key's shape as a channel has them, and as loud. A place is 1 KB. All of them but
 * the string, whose memory is a channel's */
int hx_can(int v) { return v >= GV_TINY && v < GV_COUNT && v != GV_TINY_STRING; }
void hx_wear(int x, int v)
{
	const int c = GL_NCH + x;
	if (hx[x].voice == v)
		return;
	for (int i = 0; i < HT_V; i++)
		if (ht[c].v[i].on) {
			ht[c].v[i].on = 0;
			ht[c].dc += ht[c].v[i].last;
		}
	hx[x].voice = ht[c].voice = (uint8_t)v;
	hx[x].q.on = 0;
	hx[x].host = hx[x].was = 1.0f;
}
void hx_set(int x, const float *ch, float gain, float lp, float hp, float tone, float echo, float verb, int mute)
{
	hx_place *p = &hx[x];
	p->len = ch[CP_LENGTH], p->chr = ch[CP_CHAR], p->tone = clampf(ch[CP_TONE] + tone, 0.0f, 1.0f), p->pan = ch[CP_PAN];
	p->echo0 = ch[CP_ECHO], p->verb0 = ch[CP_VERB], p->echo = clampf(ch[CP_ECHO] + echo, 0.0f, 1.0f), p->verb = clampf(ch[CP_VERB] + verb, 0.0f, 1.0f);
	te_set(&p->q, mute ? 0.0f : gain, lp, hp);
}
void hx_held(int x, float a, float d, float s, float r) { hx[x].k = (ht_keys){a > 0.004f ? a : 0.004f, d > 0.02f ? d : 0.02f, s, r > 0.05f ? r : 0.05f}; }
void hx_gain(int x, float g) { hx[x].host = g; }
void hx_who(int x, int s) { hx[x].who = s; }
void hx_note(int x, int note, int v)
{
	const float vel = (float)v * (1.0f / 127.0f);
	if (v > 0)
		ht_note(GL_NCH + x, note, hx[x].voice == GV_CAUGHTKIT ? vel : 0.3f + 0.7f * vel);
	else
		hits_let(GL_NCH + x, note);
}
int hx_units(int x) { return hits_units(GL_NCH + x); }
float hx_seen(int x)
{
	const float s = hx[x].seen;
	hx[x].seen = 0.0f;
	return s;
}
/* a ms of all of them into the mix and the two sends (gl_ext_pre), as render() does it for a channel */
void hx_mix(float *hl, float *hr, float *e, float *v)
{
	static float d1, d2;
	float dark[VSUB];
	int any = 0;
#ifdef CX_DEVICE
	const int one = mono_was;
	int in12 = 0;
	float e12[VSUB / 2], v12[VSUB / 2];
#endif
	for (int x = 0; x < HT_X; x++) {
		hx_place *p = &hx[x];
#ifdef CX_DEVICE
		{
			const int c = GL_NCH + x;
			if (!(ht[c].v[0].on | ht[c].v[1].on | ht[c].v[2].on | ht[c].v[3].on) && ht[c].dc == 0.0f && ht[c].voice == ht_voice(c)) {
				te_there(&p->q);
				p->was = p->host;
				continue;
			}
		}
#else
		if (p->voice)
			gl_tail_dial(p->who, p->q.gt, p->echo, p->verb, p->q.lpt < 8800.0f ? p->q.lpt : 0.0f, p->q.hpt >= 10.0f ? p->q.hpt : 0.0f);
#endif
		float a[VSUB];
		for (uint32_t i = 0; i < VSUB; i++)
			a[i] = 0.0f;
		if (!ht_render(GL_NCH + x, a)) {
			te_there(&p->q);
			p->was = p->host;
			continue;
		}
#ifdef CX_DEVICE
		if (one) {
			tune_eq *const q = &p->q;
			const int on = te_tick(q), bright = !p->voice || PLUCK[p->voice];
			float g0 = p->was, g1 = p->host;
			p->was = p->host;
			if (on) {
				g0 *= q->g;
				te_done(q);
				g1 *= q->g;
			}
			if (p->dimv != p->voice) {
				p->dimv = p->voice;
				p->dim = !bright && HOME[p->voice] > 60 ? fexp2(-(float)(HOME[p->voice] - 60) * (1.0f / 24.0f)) : 1.0f;
			}
			if (!in12)
				for (uint32_t i = 0; i < VSUB / 2; i++)
					e12[i] = v12[i] = 0.0f;
			in12 = 1;
			if (!bright && !any) {
				any = 1;
				for (uint32_t i = 0; i < VSUB / 2; i++)
					dark[i] = 0.0f;
			}
			te_into(q, on, a, g0 * 0.245f, (g1 - g0) * (0.245f / VSUB), 1.0f, 4.0f * p->echo, 4.0f * p->verb * p->dim, hl, e12, bright ? v12 : dark);
			continue;
		}
#endif
		if (te_tick(&p->q)) {
			te_run(&p->q, 0, a, (int)VSUB);
			te_done(&p->q);
		}
		const float g = 0.5f * 0.7f * 0.7f, all = g * p->host, pan = p->pan;
		for (uint32_t i = 0; i < VSUB; i += 3) {
			const float y = (a[i] < 0.0f ? -a[i] : a[i]) * all;
			p->seen = y > p->seen ? y : p->seen;
		}
		gl_tail_in(p->who, 0, a, (int)VSUB, 4.0f * all * p->echo, 4.0f * all * p->verb, p->q.g, p->echo, p->verb, &p->q);
		float h = p->was;
		const float dh = (p->host - h) * (1.0f / VSUB);
		p->was = p->host;
		for (uint32_t i = 0; i < VSUB; i++) {
			h += dh;
			a[i] *= h * g;
		}
		if (p->voice == GV_CAUGHT || p->voice == GV_CAUGHTKIT)
			hits_own(a, 1.0f);
		const int bright = !p->voice || PLUCK[p->voice];
		const int hn = p->voice ? HOME[p->voice] : 60;
		const float es = 4.0f * p->echo, vs = 4.0f * p->verb * (!bright && hn > 60 ? fexp2(-(float)(hn - 60) * (1.0f / 24.0f)) : 1.0f);
		if (!bright && !any) {
			any = 1;
			for (uint32_t i = 0; i < VSUB; i++)
				dark[i] = 0.0f;
		}
		float *to = bright ? v : dark;
		for (uint32_t i = 0; i < VSUB; i++) {
			hl[i] += (1.0f - pan) * a[i];
			hr[i] += pan * a[i];
			e[i] += es * a[i];
			to[i] += vs * a[i];
		}
	}
#ifdef CX_DEVICE
	if (one) {
		if (in12)
			for (uint32_t i = 0; i < VSUB / 2; i++) {
				e[2 * i] += e12[i], e[2 * i + 1] += e12[i];
				v[2 * i] += v12[i], v[2 * i + 1] += v12[i];
			}
		if (any)
			for (int i = VSUB / 2 - 1; i >= 0; i--)
				dark[2 * i + 1] = dark[2 * i] = dark[i];
	}
#endif
	if (!any && d1 * d1 + d2 * d2 < 1e-12f)
		return;
	for (uint32_t i = 0; i < VSUB; i++) {
		d1 += 0.3245f * ((any ? dark[i] : 0.0f) - d1);
		d2 += 0.3245f * (d1 - d2);
		v[i] += d2;
	}
}
#endif
