/* SPDX-License-Identifier: MIT
 * Light drums, made here at 24 kHz and mixed in before Glag's echo and reverb, as the hammer is. No samples and no
 * square waves. Eight ways of making a sound:
 *
 *   BODY     a sine whose pitch falls (a kick, a low drum) or rises (a drop of water)
 *   NOISE    white noise in a shape, through a filter: a gated snare, a hat, a breath; ringing, a thump
 *   MODES    a struck thing as its first four partials: a skin, a wooden bar, a bell, iron
 *   SHAKER   beads: each sample one may hit the wall, and the sound is their sum (Cook's PhISEM)
 *   STRING   a plucked string that turns over now and then, and so becomes a drum (Karplus and Strong)
 *   RUNGLER  two oscillators and a shift register, each deciding for the next (Hordijk). It runs on between hits, so no
 *            two are alike
 *   GENDY    a wave drawn between points that wander (Xenakis)
 *
 * What plays them is in kits.c. */
#include "qd_core.h"

#define SR 24000.0f
#define N 24                            /* a ms */
#define VOICES 8
#define STRINGS 5
#define LONG 256

typedef struct {
	uint8_t kind, bus;
	int left;                       /* samples until it is over */
	int rise, hold;                 /* samples its shape takes to come up, and stays */
	float env, up, dec, amp;
	float f, q, bend, soft;         /* a frequency or a filter's; its damping; the pitch's bend and how that dies away */
	float s[4], c[4], r[4], y1[4], y2[4];
	float click;
	int m;                          /* partials; a string's length */
	uint8_t at, buf;
} voice;
static voice V[VOICES];
static int16_t string_[STRINGS][LONG];
static struct { float pa, pb; uint8_t reg; float dac; } rung;
static struct { float y[6], d[6], ph; uint8_t i; } gendy;
static uint32_t rn = 1;
static float bus[QD_LANES][N];
static uint8_t used, rings[QD_LANES];   /* voices sounding; ms a lane is still worth mixing */
static struct { float l, r, e, v; } to[QD_LANES];

static inline float white(void) { rn = rn * 1664525u + 1013904223u; return (float)(int32_t)rn * (1.0f / 2147483648.0f); }
static float unit(void) { rn = rn * 1664525u + 1013904223u; return (float)(rn >> 8) * (1.0f / 16777216.0f); }
/* sin x up to 1.1 */
static float sin_(float x) { const float y = x * x; return x * (1.0f - y * (1.0f / 6.0f) * (1.0f - y * (1.0f / 20.0f) * (1.0f - y * (1.0f / 42.0f)))); }
/* the factor a sample that falls 60 dB in t seconds */
static float fall(float t) { return exp2_(-9.96578f / (SR * (t < 0.002f ? 0.002f : t))); }
static float hz(float note) { return 440.0f * exp2_((note - 69.0f) * (1.0f / 12.0f)); }

/* partials over the first, their loudness, and how long they ring against it */
static const float PART[4][3][4] = {
	{{1.0f, 1.593f, 2.136f, 2.653f}, {1.0f, 0.55f, 0.35f, 0.22f}, {1.0f, 0.60f, 0.45f, 0.35f}},     /* a skin */
	{{1.0f, 3.98f, 10.1f, 0.0f}, {1.0f, 0.30f, 0.10f, 0.0f}, {1.0f, 0.30f, 0.12f, 0.0f}},           /* a wooden bar */
	{{1.0f, 2.756f, 5.404f, 8.933f}, {1.0f, 0.60f, 0.35f, 0.15f}, {1.0f, 0.75f, 0.45f, 0.25f}},     /* a bell */
	{{1.0f, 1.51f, 2.42f, 3.76f}, {0.7f, 1.0f, 0.75f, 0.55f}, {1.0f, 0.80f, 0.65f, 0.50f}},         /* iron */
};

void drum_bus(int l, float left, float right, float echo, float verb)
{
	to[l].l = left;
	to[l].r = right;
	to[l].e = echo;
	to[l].v = verb;
}
/* a hit: a sound (kits.c), its MIDI note, how loud, its ring and its brightness against the sound's own */
void drum_hit(int l, const drum_def *d, float note, float vel, float ring, float bright)
{
	int best = 0;
	for (int i = 0; i < VOICES; i++) {
		if (!V[i].kind) {
			best = i;
			break;
		}
		if (d->kind >= RUNGLER_ && V[i].kind == d->kind) {      /* (there is one of each) */
			best = i;
			break;
		}
		if (V[i].env * V[i].amp < V[best].env * V[best].amp)
			best = i;
	}
	voice *v = &V[best];
	used += !v->kind;
	const float t = d->ring * ring, f = d->hz > 0.0f ? d->hz : hz(note);
	*v = (voice){.kind = d->kind, .bus = (uint8_t)l, .env = 1.0f, .up = 1.0f, .dec = fall(t), .amp = d->level * vel, .f = f, .click = d->hit};
	v->rise = (int)(d->rise * SR);
	v->hold = v->rise + (int)(d->hold * SR);
	v->left = v->hold + (int)(1.1f * t * SR);
	if (v->rise) {
		v->env = 0.0f;
		v->up = 1.0f / (float)v->rise;
	}
	switch (d->kind) {
	case BODY_:
		v->f = f * (1.0f / SR);
		v->bend = d->a;
		v->soft = fall(d->b * 3.0f);
		v->q = 1.0f;
		break;
	case NOISE_: {
		/* a: the filter, times the note's pitch if it is small; b: its fall; c: its damping */
		float x = (d->a < 40.0f ? d->a * f : d->a) * bright;
		x = x > 5500.0f ? 5500.0f : x;
		v->f = 2.0f * sin_(3.14159265f * x * (1.0f / SR));
		v->bend = d->b;
		v->q = d->c;
		v->at = d->out;
		v->left += d->c < 0.1f ? (int)(13.8f * SR / (d->c * 6.2831853f * x)) : 200;
		break;
	}
	case MODES_: {
		const float (*p)[4] = PART[d->out & 3];
		float b = 1.0f;
		v->m = 0;
		for (int i = 0; i < 4; i++, b *= d->a * (bright < 1.4f ? bright : 1.4f)) {
			const float fi = f * p[0][i];
			if (fi <= 0.0f || fi > 9500.0f)
				break;
			const float half = 3.14159265f * fi * (1.0f / SR), s = sin_(half < 1.1f ? half : 1.1f), r = fall(t * p[2][i]);
			const float cs = 1.0f - 2.0f * s * s, sn = 2.0f * s * exp2_(-0.72134752f * s * s * (1.0f + 0.5f * s * s));
			v->c[i] = 2.0f * r * cs;
			v->r[i] = r * r;
			v->y1[i] = 0.0f;
			v->y2[i] = -p[1][i] * b * sn;
			v->m++;
		}
		break;
	}
	case SHAKER_: {
		/* a: beads a second; b: what they ring at; c: how sharply */
		float x = d->b * (0.7f + 0.3f * bright);
		x = x > 9000.0f ? 9000.0f : x;
		const float half = 3.14159265f * x * (1.0f / SR), s = sin_(half < 1.1f ? half : 1.1f);
		v->c[0] = 2.0f * d->c * (1.0f - 2.0f * s * s);
		v->r[0] = d->c * d->c;
		v->f = d->a * (1.0f / SR);
		v->amp *= 1.0f - d->c;                  /* (as loud however sharply it rings) */
		break;
	}
	case STRING_: {
		v->buf = 0;
		for (int i = 1; i < STRINGS; i++) {     /* the one that has rung longest */
			int a = 0, b = 0;
			for (int j = 0; j < VOICES; j++)
				if (j != best && V[j].kind == STRING_) {
					a = V[j].buf == v->buf ? V[j].left : a;
					b = V[j].buf == i ? V[j].left : b;
				}
			if (b < a)
				v->buf = (uint8_t)i;
		}
		for (int j = 0; j < VOICES; j++)
			if (j != best && V[j].kind == STRING_ && V[j].buf == v->buf) {
				V[j].kind = 0;
				used--;
			}
		const int n = (int)(SR / f + 0.5f);
		v->m = n < 8 ? 8 : n > LONG ? LONG : n;
		v->bend = d->a;                         /* the share of samples that stay the right way up */
		v->q = 0.35f + 0.4f * (bright > 1.0f ? 1.0f : bright);
		float x = 0.0f;
		for (int i = 0; i < v->m; i++) {
			x += v->q * (white() - x);
			string_[v->buf][i] = (int16_t)(20000.0f * x);
		}
		break;
	}
	case RUNGLER_:
		v->f = f * (1.0f / SR);
		v->bend = d->a;                         /* the second one's pitch over the first's */
		v->soft = d->b * bright;                /* the filter over the pitch */
		v->q = d->c;
		break;
	default:
		v->f = f * 6.0f * (1.0f / SR);
		v->bend = d->a;                         /* how far the points wander */
		v->soft = 0.15f + 0.6f * (bright > 1.0f ? 1.0f : bright);
	}
	rings[l] = 60;
}

/* ---- a ms of each ---- */
static void body(voice *v, float *o)
{
	const float a = v->amp;
	float ph = v->s[0], q = v->q, env = v->env, k = v->click;
	for (int i = 0; i < N; i++) {
		q *= v->soft;
		ph += v->f * (1.0f + v->bend * q);
		if (ph >= 1.0f)
			ph -= 1.0f;
		const float x = 2.0f * ph - 1.0f, p = 4.0f * x * (1.0f - (x < 0.0f ? -x : x));
		float y = -(0.775f * p + 0.225f * p * (p < 0.0f ? -p : p)) * env;
		if (k > 0.001f) {
			y += k * white();
			k *= 0.985f;
		}
		env *= v->dec;
		o[i] += a * y;
	}
	v->s[0] = ph;
	v->q = q;
	v->env = env;
	v->click = k;
}
static void noise(voice *v, float *o)
{
	float lo = v->s[0], ba = v->s[1], env = v->env;
	const int n = v->m;
	const float up = n < v->rise ? v->up : 0.0f, dec = n < v->hold ? 1.0f : v->dec, a = v->amp, q = v->q;
	/* (the filter follows the shape, a step a ms) */
	float f = v->f * (1.0f + v->bend * env);
	f = f > 1.2f ? 1.2f : f;
	const int out = v->at;
	for (int i = 0; i < N; i++) {
		env = env * dec + up;
		const float x = white() * env;
		lo += f * ba;
		const float hi = x - lo - q * ba;
		ba += f * hi;
		o[i] += a * (out == 0 ? lo : out == 1 ? ba : hi);
	}
	v->s[0] = lo;
	v->s[1] = ba;
	v->env = env > 1.0f ? 1.0f : env;
	v->m = n + N;
}
static void modes(voice *v, float *o)
{
	const float a = v->amp;
	for (int m = 0; m < v->m; m++) {
		const float c = v->c[m], r = v->r[m];
		float y1 = v->y1[m], y2 = v->y2[m];
		for (int i = 0; i < N; i++) {
			const float y = c * y1 - r * y2;
			y2 = y1;
			y1 = y;
			o[i] += a * y;
		}
		v->y1[m] = y1;
		v->y2[m] = y2;
	}
	if (v->click > 0.001f)
		for (int i = 0; i < N; i++) {
			o[i] += a * v->click * white();
			v->click *= 0.97f;
		}
	for (int i = 0; i < 5; i++)             /* (only to know which is quietest) */
		v->env *= v->dec * v->dec * v->dec * v->dec * v->dec;
}
static void shaker(voice *v, float *o)
{
	float env = v->env, s = v->s[0], y1 = v->y1[0], y2 = v->y2[0];
	const int n = v->m;
	const float up = n < v->rise ? v->up : 0.0f, dec = n < v->hold ? 1.0f : v->dec, a = v->amp, c = v->c[0], r = v->r[0];
	const uint32_t p = (uint32_t)(v->f * 4294967295.0f);
	for (int i = 0; i < N; i++) {
		env = env * dec + up;
		rn = rn * 1664525u + 1013904223u;
		if (rn < p)
			s += env;
		s *= 0.985f;
		const float y = c * y1 - r * y2 + s * white();
		o[i] += a * (y - y2);           /* (nothing at the bottom) */
		y2 = y1;
		y1 = y;
	}
	v->s[0] = s;
	v->y1[0] = y1;
	v->y2[0] = y2;
	v->env = env > 1.0f ? 1.0f : env;
	v->m = n + N;
}
static void string(voice *v, float *o)
{
	int16_t *b = string_[v->buf];
	int i0 = v->hold;                       /* (a string has no use for its shape: this is where it is) */
	float env = v->env, x = v->s[0];
	const float a = v->amp * (1.0f / 20000.0f);
	const uint32_t p = v->bend >= 1.0f ? 0xFFFFFFFFu : (uint32_t)(v->bend * 4294967040.0f);
	for (int i = 0; i < N; i++) {
		const float y = b[i0];
		float z = 0.4985f * (y + x);
		x = y;
		rn = rn * 1664525u + 1013904223u;
		if (rn > p)
			z = -z;
		b[i0] = (int16_t)z;
		if (++i0 >= v->m)
			i0 = 0;
		env *= v->dec;
		o[i] += a * env * y;
	}
	v->hold = i0;
	v->s[0] = x;
	v->env = env;
}
static void rungler(voice *v, float *o)
{
	float pa = rung.pa, pb = rung.pb, lo = v->s[0], ba = v->s[1], env = v->env;
	const float a = v->amp;
	for (int i = 0; i < N; i++) {
		pa += v->f * (0.6f + 1.6f * rung.dac);
		pb += v->f * v->bend * (1.3f - 0.8f * rung.dac);
		if (pb >= 1.0f)
			pb -= 1.0f;
		if (pa >= 1.0f) {               /* the first one's turn takes in a bit of the second */
			pa -= 1.0f;
			rung.reg = (uint8_t)(rung.reg << 1 | ((pb > 0.5f) ^ (rung.reg >> 7)));
			rung.dac = (float)(rung.reg & 7u) * (1.0f / 7.0f);
			const float x = v->f * SR * v->soft * (0.5f + 1.5f * rung.dac) * (0.4f + 0.6f * env);
			v->c[0] = 2.0f * sin_(3.14159265f * (x > 5000.0f ? 5000.0f : x) * (1.0f / SR));
		}
		const float ta = pa < 0.5f ? 4.0f * pa - 1.0f : 3.0f - 4.0f * pa, tb = pb < 0.5f ? 4.0f * pb - 1.0f : 3.0f - 4.0f * pb;
		env *= v->dec;
		lo += v->c[0] * ba;
		ba += v->c[0] * (ta * tb * env - lo - v->q * ba);
		o[i] += a * (0.7f * lo + ba);
	}
	rung.pa = pa;
	rung.pb = pb;
	v->s[0] = lo;
	v->s[1] = ba;
	v->env = env;
}
static void gendyn(voice *v, float *o)
{
	float env = v->env, ph = gendy.ph, lo = v->s[0];
	int i0 = gendy.i;
	const float a = v->amp;
	for (int i = 0; i < N; i++) {
		ph += v->f * gendy.d[i0];
		if (ph >= 1.0f) {               /* the point just left takes a step of its own */
			ph -= 1.0f;
			float y = gendy.y[i0] + v->bend * white();
			gendy.y[i0] = y > 1.0f ? 2.0f - y : y < -1.0f ? -2.0f - y : y;
			y = gendy.d[i0] + 0.3f * v->bend * white();
			gendy.d[i0] = y < 0.6f ? 0.6f : y > 1.5f ? 1.5f : y;
			i0 = i0 == 5 ? 0 : i0 + 1;
		}
		const float y0 = gendy.y[i0], y1 = gendy.y[i0 == 5 ? 0 : i0 + 1];
		env *= v->dec;
		lo += v->soft * (y0 + (y1 - y0) * ph - lo);
		o[i] += a * env * lo;
	}
	gendy.ph = ph;
	gendy.i = (uint8_t)i0;
	v->s[0] = lo;
	v->env = env;
}
/* into Glag's mix, a ms at 24 kHz; the echo and the reverb take every other sample */
void drums_mix(float *hl, float *hr, float *e, float *v)
{
	if (!used && !rings[0] && !rings[1] && !rings[2])
		return;
	static void (*const RUN[8])(voice *, float *) = {0, body, noise, modes, shaker, string, rungler, gendyn};
	for (int l = 0; l < QD_LANES; l++)
		for (int i = 0; i < N && rings[l]; i++)
			bus[l][i] = 0.0f;
	for (int i = 0; i < VOICES && used; i++) {
		voice *p = &V[i];
		if (!p->kind)
			continue;
		RUN[p->kind](p, bus[p->bus]);
		rings[p->bus] = 2;
		if ((p->left -= N) <= 0) {
			p->kind = 0;
			used--;
		}
	}
	for (int l = 0; l < QD_LANES; l++) {
		if (!rings[l])
			continue;
		rings[l]--;
		const float *b = bus[l], gl = to[l].l, gr = to[l].r, ge = 2.0f * to[l].e, gv = 2.0f * to[l].v;
		for (int i = 0; i < N; i += 2) {
			hl[i] += gl * b[i];
			hr[i] += gr * b[i];
			e[i] += ge * b[i];
			v[i] += gv * b[i];
			hl[i + 1] += gl * b[i + 1];
			hr[i + 1] += gr * b[i + 1];
		}
	}
}
void drums_init(uint32_t seed)
{
	for (int i = 0; i < VOICES; i++)
		V[i].kind = 0;
	used = 0;
	rn = seed ^ 0xA54FF53Au;
	rung.reg = (uint8_t)(1u + (seed & 0x7Fu));
	rung.pa = rung.pb = 0.0f;
	rung.dac = 0.4f;
	for (int i = 0; i < 6; i++) {
		gendy.y[i] = 0.8f * (2.0f * unit() - 1.0f);
		gendy.d[i] = 1.0f;
	}
	gendy.ph = 0.0f;
	gendy.i = 0;
	for (int l = 0; l < QD_LANES; l++)
		rings[l] = 0;
}
