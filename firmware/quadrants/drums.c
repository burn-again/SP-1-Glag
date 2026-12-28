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
#define VOICES 5
#define STRINGS 3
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
	uint32_t ph;
	int late;                       /* what is left when the upper partials have gone; samples of a string still to pluck */
} voice;
static voice V[VOICES];
static int16_t string_[STRINGS][LONG];
static struct { float pa, pb; uint8_t reg; float dac; } rung;
static struct { float y[6], d[6], ph; uint8_t i; } gendy;
static uint32_t rn = 1;
static float bus[QD_LANES][N];
static uint8_t used;                    /* voices sounding */
static struct { float l, r, e, v; } to[QD_LANES];

static inline float white(void) { rn = rn * 1664525u + 1013904223u; return (float)(int32_t)rn * (1.0f / 2147483648.0f); }
static float unit(void) { rn = rn * 1664525u + 1013904223u; return (float)(rn >> 8) * (1.0f / 16777216.0f); }
/* sin x up to 1.1 */
static float sin_(float x) { const float y = x * x; return x * (1.0f - y * (1.0f / 6.0f) * (1.0f - y * (1.0f / 20.0f) * (1.0f - y * (1.0f / 42.0f)))); }
/* the factor a sample that falls 60 dB in t seconds */
static float fall(float t)
{
	const float x = -9.96578f / (SR * (t < 0.002f ? 0.002f : t));
	return sidec.on ? sidec_fall(x) : exp2_(x);
}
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
/* from y to nothing, if a voice is free: a body that stands still at the top of its wave, or the bottom */
static void fade(int l, float y)
{
	for (int i = 0; i < VOICES; i++)
		if (!V[i].kind && y != 0.0f) {
			V[i] = (voice){.kind = BODY_, .bus = (uint8_t)l, .left = 10 * N, .env = 1.0f, .dec = fall(0.012f), .amp = y < 0.0f ? -y : y, .soft = 1.0f, .ph = y < 0.0f ? 0xC0000000u : 0x40000000u};
			used++;
			return;
		}
}
static void start(int l, const drum_def *d, float note, float vel, float ring, float bright)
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
	const voice was = *v;
	used += !v->kind;
	const float t = d->ring * ring, f = d->hz > 0.0f ? d->hz : hz(note);
	*v = (voice){.kind = d->kind, .bus = (uint8_t)l, .env = 1.0f, .up = 1.0f, .dec = fall(t), .amp = d->level * vel, .f = f, .click = d->hit};
	v->rise = (int)(d->rise * SR);
	v->hold = v->rise + (int)(d->hold * SR);
	v->left = v->hold + (int)(0.85f * t * SR);         /* (to -51 dB) */
	if (v->rise) {
		v->env = 0.0f;
		v->up = 1.0f / (float)v->rise;
	}
	switch (d->kind) {
	case BODY_:
		v->f = f * (1.0f / SR);
		v->bend = d->a;
		v->soft = fall(d->b * 3.0f);
		for (int i = 0; i < 3; i++)             /* (a step of eight samples) */
			v->soft *= v->soft;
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
		float b = v->amp;
		v->m = 0;
		for (int i = 0; i < 4; i++)
			v->c[i] = v->r[i] = v->y1[i] = v->y2[i] = 0.0f;
		v->late = (int)(0.4f * (float)v->left);
		for (int i = 0; i < 4; i++, b *= d->a * (bright < 1.4f ? bright : 1.4f)) {
			const float fi = f * p[0][i];
			if (fi <= 0.0f || fi > 9500.0f)
				break;
			const float half = 3.14159265f * fi * (1.0f / SR), s = sin_(half < 1.1f ? half : 1.1f), r = fall(t * p[2][i]);
			const float cs = 1.0f - 2.0f * s * s, sn = 2.0f * s * exp2_(-0.72134752f * s * s * (1.0f + 0.5f * s * s));
			v->c[i] = 2.0f * r * cs;
			v->r[i] = r * r;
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
		v->m = v->late = n < 8 ? 8 : n > LONG ? LONG : n;
		v->bend = d->a;                         /* the share of samples that stay the right way up */
		v->q = 0.35f + 0.4f * (bright > 1.0f ? 1.0f : bright);
		break;
	}
	case RUNGLER_:
		v->f = f * (1.0f / SR);
		v->bend = d->a;                         /* the second one's pitch over the first's */
		v->soft = d->b * bright;                /* the filter over the pitch */
		v->q = d->c;
		/* side C strikes two in one moment, and there is one of each. The same drum goes on from the first's wave; another one's
		 * fades beside it in a few ms. Or it would click */
		if (sidec.on && was.kind == RUNGLER_ && was.env > 0.5f && v->amp > 0.01f) {
			if (was.bus == l && was.f == v->f && was.bend == v->bend) {
				v->s[0] = was.s[0] * was.amp / v->amp;
				v->s[1] = was.s[1] * was.amp / v->amp;
				v->c[0] = was.c[0];
			} else
				fade(was.bus, was.amp * (0.7f * was.s[0] + was.s[1]));
		}
		break;
	default:
		v->f = f * 6.0f * (1.0f / SR);
		v->bend = d->a;                         /* how far the points wander */
		v->soft = 0.15f + 0.6f * (bright > 1.0f ? 1.0f : bright);
	}
}

/* ---- a ms of each ---- */
static void body(voice *v, float *o)
{
	const float dec = v->dec;
	float q = v->q, env = v->env * v->amp, k = v->click;
	uint32_t ph = v->ph;
	const float env0 = env;
	for (int n = 0; n < N; n += 8) {
		q *= v->soft;
		const uint32_t inc = (uint32_t)(v->f * (1.0f + v->bend * q) * 4294967296.0f);
		float *p = o + n;
		for (int i = 0; i < 8; i++) {           /* a parabola for a sine */
			const float x = (float)(int32_t)ph * (1.0f / 536870912.0f);
			ph += inc;
			p[i] += env * (x - 0.25f * x * __builtin_fabsf(x));
			env *= dec;
		}
	}
	if (k > 0.002f) {
		k *= v->amp;
		for (int i = 0; i < N; i++) {
			o[i] += k * white();
			k *= 0.985f;
		}
		v->click *= 0.6959f;
	}
	v->env *= env0 > 0.0f ? env / env0 : 0.0f;
	v->ph = ph;
	v->q = q;
}
__attribute__((always_inline)) static inline void noise_(voice *v, float *o, const int out)
{
	float lo = v->s[0], ba = v->s[1], env = v->env;
	const int n = v->m;
	const float up = n < v->rise ? v->up : 0.0f, dec = n < v->hold ? 1.0f : v->dec, a = v->amp, q = v->q;
	/* (the filter follows the shape, a step a ms) */
	float f = v->f * (1.0f + v->bend * env);
	f = f > 1.2f ? 1.2f : f;
	for (int i = 0; i < N; i++) {
		env = env * dec + up;
		lo += f * ba;
		const float hi = white() * env - lo - q * ba;
		ba += f * hi;
		o[i] += a * (out == 0 ? lo : out == 1 ? ba : hi);
	}
	v->s[0] = lo;
	v->s[1] = ba;
	v->env = env > 1.0f ? 1.0f : env;
	v->m = n + N;
}
static void noise(voice *v, float *o)
{
	if (v->at == 0)
		noise_(v, o, 0);
	else if (v->at == 1)
		noise_(v, o, 1);
	else
		noise_(v, o, 2);
}
/* two partials, a pair of samples at a time so that nothing has to be moved along */
#define PAIR(m)                                                                                                         \
	const float c##m = v->c[m], r##m = v->r[m];                                                                     \
	float a##m = v->y1[m], b##m = v->y2[m];
#define NEXT(m, y1, y2) y2##m = c##m * y1##m - r##m * y2##m;
static void modes(voice *v, float *o)
{
	PAIR(0)
	PAIR(1)
	if (v->m > 2 && v->left > v->late) {
		PAIR(2)
		PAIR(3)
		for (int i = 0; i < N; i += 2) {
			NEXT(0, a, b) NEXT(1, a, b) NEXT(2, a, b) NEXT(3, a, b)
			const float x = b0 + b1 + b2 + b3;
			NEXT(0, b, a) NEXT(1, b, a) NEXT(2, b, a) NEXT(3, b, a)
			o[i] += x;
			o[i + 1] += a0 + a1 + a2 + a3;
		}
		v->y1[2] = a2, v->y2[2] = b2, v->y1[3] = a3, v->y2[3] = b3;
	} else
		for (int i = 0; i < N; i += 2) {
			NEXT(0, a, b) NEXT(1, a, b)
			const float x = b0 + b1;
			NEXT(0, b, a) NEXT(1, b, a)
			o[i] += x;
			o[i + 1] += a0 + a1;
		}
	v->y1[0] = a0, v->y2[0] = b0, v->y1[1] = a1, v->y2[1] = b1;
	if (v->click > 0.002f) {
		float k = v->amp * v->click;
		for (int i = 0; i < N; i++) {
			o[i] += k * white();
			k *= 0.97f;
		}
		v->click *= 0.4814f;
	}
	float d = v->dec * v->dec;              /* (only to know which is quietest) */
	d *= d;
	d *= d;
	v->env *= d * d * d;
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
	int16_t *const b = string_[v->buf];
	const int m = v->m;
	int i0 = v->hold;                       /* (a string has no use for its shape: this is where it is) */
	if (v->late > 0) {                      /* its first time round it is plucked: noise, as bright as the hit */
		float z = v->s[1];
		for (int i = 0, j = i0; i < N; i++) {
			z += v->q * (white() - z);
			b[j] = (int16_t)(20000.0f * z);
			j = j + 1 < m ? j + 1 : 0;
		}
		v->late -= N;
		v->s[1] = z;
	}
	const float dec = v->dec, dec2 = dec * dec;
	float env = v->env * v->amp * (1.0f / 20000.0f);
	const float env0 = env;
	const uint32_t p = v->bend >= 1.0f ? 0xFFFFu : (uint32_t)(v->bend * 65535.0f);
	uint32_t r = rn;
	int32_t x = (int32_t)v->s[0];
	for (int left = N; left;) {             /* (to the end of the string, then from its start) */
		int n = m - i0 < left ? m - i0 : left;
		int16_t *a = b + i0;
		left -= n;
		i0 += n;
		i0 = i0 == m ? 0 : i0;
		for (; n > 1; n -= 2) {         /* (two samples to a throw of the dice) */
			const int32_t y = a[0], z = a[1], w = ((x + y) * 16335 + 16384) >> 15, w2 = ((y + z) * 16335 + 16384) >> 15;
			x = z;
			r = r * 1664525u + 1013904223u;
			a[0] = (int16_t)(r >> 16 > p ? -w : w);
			a[1] = (int16_t)((r & 0xFFFFu) > p ? -w2 : w2);
			a += 2;
			o[0] += env * (float)y;
			o[1] += env * dec * (float)z;
			o += 2;
			env *= dec2;
		}
		if (n) {
			const int32_t y = *a, w = ((x + y) * 16335 + 16384) >> 15;
			x = y;
			r = r * 1664525u + 1013904223u;
			*a = (int16_t)(r >> 16 > p ? -w : w);
			*o++ += env * (float)y;
			env *= dec;
		}
	}
	rn = r;
	v->hold = i0;
	v->s[0] = (float)x;
	v->env *= env0 > 0.0f ? env / env0 : 0.0f;
}
static void rungler(voice *v, float *o)
{
	float pa = rung.pa, pb = rung.pb, lo = v->s[0], ba = v->s[1], env = v->env;
	const float a = v->amp, dec = v->dec, q = v->q;
	float ia = v->f * (0.6f + 1.6f * rung.dac), ib = v->f * v->bend * (1.3f - 0.8f * rung.dac), c = v->c[0];
	for (int i = 0; i < N; i++) {
		pa += ia;
		pb += ib;
		if (pb >= 1.0f)
			pb -= 1.0f;
		if (pa >= 1.0f) {               /* the first one's turn takes in a bit of the second */
			pa -= 1.0f;
			rung.reg = (uint8_t)(rung.reg << 1 | ((pb > 0.5f) ^ (rung.reg >> 7)));
			rung.dac = (float)(rung.reg & 7u) * (1.0f / 7.0f);
			const float x = v->f * SR * v->soft * (0.5f + 1.5f * rung.dac) * (0.4f + 0.6f * env);
			c = 2.0f * sin_(3.14159265f * (x > 5000.0f ? 5000.0f : x) * (1.0f / SR));
			ia = v->f * (0.6f + 1.6f * rung.dac);
			ib = v->f * v->bend * (1.3f - 0.8f * rung.dac);
		}
		const float ta = 1.0f - 4.0f * __builtin_fabsf(pa - 0.5f), tb = 1.0f - 4.0f * __builtin_fabsf(pb - 0.5f);
		env *= dec;
		lo += c * ba;
		ba += c * (ta * tb * env - lo - q * ba);
		o[i] += a * (0.7f * lo + ba);
	}
	v->c[0] = c;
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
/* a hit: a sound (kits.c), its MIDI note, how loud, its ring and its brightness against the sound's own. What is struck
 * together starts 2 ms apart, as a hit's sums are the dearest moment of a drum */
#define LINE 6
static struct { const drum_def *d; float note, vel, ring, bright; uint8_t l; } line[LINE];
static uint8_t first, waiting, odd;
void drum_hit(int l, const drum_def *d, float note, float vel, float ring, float bright)
{
	if (waiting == LINE)
		return;
	const int i = (first + waiting++) % LINE;
	line[i].d = d;
	line[i].l = (uint8_t)l;
	line[i].note = note;
	line[i].vel = vel;
	line[i].ring = ring;
	line[i].bright = bright;
}
/* one, two or three lanes into the sides and, every other sample, the echo and the reverb */
__attribute__((always_inline)) static inline void lanes(const uint8_t *w, const int n, float *hl, float *hr, float *e, float *v)
{
	const float *b[3] = {bus[w[0]], bus[w[1]], bus[w[2]]};
	const float l0 = to[w[0]].l, l1 = to[w[1]].l, l2 = to[w[2]].l, r0 = to[w[0]].r, r1 = to[w[1]].r, r2 = to[w[2]].r;
	const float e0 = 2.0f * to[w[0]].e, e1 = 2.0f * to[w[1]].e, e2 = 2.0f * to[w[2]].e;
	const float v0 = 2.0f * to[w[0]].v, v1 = 2.0f * to[w[1]].v, v2 = 2.0f * to[w[2]].v;
	for (int i = 0; i < N; i += 2) {
		const float x = b[0][i], y = n > 1 ? b[1][i] : 0.0f, z = n > 2 ? b[2][i] : 0.0f;
		const float x2 = b[0][i + 1], y2 = n > 1 ? b[1][i + 1] : 0.0f, z2 = n > 2 ? b[2][i + 1] : 0.0f;
#define INTO(to, k, x, y, z) \
		do { \
			float a = to + k##0 * x; \
			if (n > 1) \
				a += k##1 * y; \
			if (n > 2) \
				a += k##2 * z; \
			to = a; \
		} while (0)
		INTO(hl[i], l, x, y, z);
		INTO(hr[i], r, x, y, z);
		INTO(e[i], e, x, y, z);
		INTO(v[i], v, x, y, z);
		INTO(hl[i + 1], l, x2, y2, z2);
		INTO(hr[i + 1], r, x2, y2, z2);
	}
}
int drums_busy(void) { return used || waiting; }
#ifdef QD_SIDEC
void drums_cut(void)
{
	for (int i = 0; i < VOICES; i++)
		V[i].kind = 0;
	used = waiting = 0;
}
#endif
/* into Glag's mix, a ms at 24 kHz */
void drums_mix(float *hl, float *hr, float *e, float *v)
{
	static void (*const RUN[8])(voice *, float *) = {0, body, noise, modes, shaker, string, rungler, gendyn};
	odd ^= 1;
	if (waiting && odd) {
		start(line[first].l, line[first].d, line[first].note, line[first].vel, line[first].ring, line[first].bright);
		first = (uint8_t)((first + 1) % LINE);
		waiting--;
	}
	if (!used)
		return;
	uint8_t w[QD_LANES] = {0}, heard = 0;
	int n = 0;
	for (int i = 0; i < VOICES; i++) {
		voice *p = &V[i];
		if (!p->kind)
			continue;
		if (!((heard >> p->bus) & 1)) {
			heard |= (uint8_t)(1u << p->bus);
			w[n++] = p->bus;
			for (float *b = bus[p->bus], *end = b + N; b < end; b += 6)
				b[0] = b[1] = b[2] = b[3] = b[4] = b[5] = 0.0f;
		}
		RUN[p->kind](p, bus[p->bus]);
		if ((p->left -= N) <= 0) {
			p->kind = 0;
			used--;
		}
	}
	if (n == 1)
		lanes(w, 1, hl, hr, e, v);
	else if (n == 2)
		lanes(w, 2, hl, hr, e, v);
	else
		lanes(w, 3, hl, hr, e, v);
}

void drums_init(uint32_t seed)
{
	for (int i = 0; i < VOICES; i++)
		V[i].kind = 0;
	used = first = waiting = odd = 0;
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
}
