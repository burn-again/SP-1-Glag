/* SPDX-License-Identifier: MIT
 * The light drums of Quadrants (drums.c, kits.c), as they are there: a ms at a time at 24 kHz. Made by tools, not by hand:
 * only the names differ, and each lane here may take any sound. */
#define DN 24
#define DSR 24000.0f
#define VOICES 5
#define STRINGS 3
#define LONG 256
enum { NONE_, BODY_, NOISE_, MODES_, SHAKER_, STRING_, RUNGLER_, GENDY_ };
enum { LOW, BAND, HIGH };
enum { SKIN, WOOD, BELLS, METAL };
typedef struct { uint8_t kind, out, with; float hz, level, ring, rise, hold, a, b, c, hit; } drum_def;
typedef struct {
	uint8_t kind, bus;
	int left;                       /* samples until it is over */
	int rise, hold;                 /* samples its shape takes to come up, and stays */
	float env, up, dec, amp;
	float f, q, bend, soft;         /* a frequency or a filter's; its damping; the pitch's bend and how that dies away */
	float s[4], c[4], r[4], y1[4], y2[4];
	float click;
	int m;                          /* partials; a dstring's length */
	uint8_t at, buf;
	uint32_t ph;
	int late;                       /* what is left when the upper partials have gone; samples of a dstring still to pluck */
} dvoice;
static dvoice DV[VOICES];
static int16_t string_[STRINGS][LONG];
static struct { float pa, pb; uint8_t reg; float dac; } drung;
static struct { float y[6], d[6], ph; uint8_t i; } dgendy;
static uint32_t rn = 1;
static uint8_t dused;                    /* voices sounding */

static inline float white(void) { rn = rn * 1664525u + 1013904223u; return (float)(int32_t)rn * (1.0f / 2147483648.0f); }
/* sin x up to 1.1 */
static float sin_(float x) { const float y = x * x; return x * (1.0f - y * (1.0f / 6.0f) * (1.0f - y * (1.0f / 20.0f) * (1.0f - y * (1.0f / 42.0f)))); }
/* the factor a sample that falls 60 dB in t seconds */
static float dfall(float t)
{
	const float x = -9.96578f / (DSR * (t < 0.002f ? 0.002f : t));
	return ex2(x);
}

/* partials over the first, their loudness, and how long they ring against it */
static const float DPART[4][3][4] = {
	{{1.0f, 1.593f, 2.136f, 2.653f}, {1.0f, 0.55f, 0.35f, 0.22f}, {1.0f, 0.60f, 0.45f, 0.35f}},     /* a skin */
	{{1.0f, 3.98f, 10.1f, 0.0f}, {1.0f, 0.30f, 0.10f, 0.0f}, {1.0f, 0.30f, 0.12f, 0.0f}},           /* a wooden bar */
	{{1.0f, 2.756f, 5.404f, 8.933f}, {1.0f, 0.60f, 0.35f, 0.15f}, {1.0f, 0.75f, 0.45f, 0.25f}},     /* a bell */
	{{1.0f, 1.51f, 2.42f, 3.76f}, {0.7f, 1.0f, 0.75f, 0.55f}, {1.0f, 0.80f, 0.65f, 0.50f}},         /* iron */
};

/* from y to nothing, if a dvoice is free: a dbody that stands still at the top of its wave, or the bottom */
static void dfade(int l, float y)
{
	for (int i = 0; i < VOICES; i++)
		if (!DV[i].kind && y != 0.0f) {
			DV[i] = (dvoice){.kind = BODY_, .bus = (uint8_t)l, .left = 10 * DN, .env = 1.0f, .dec = dfall(0.012f), .amp = y < 0.0f ? -y : y, .soft = 1.0f, .ph = y < 0.0f ? 0xC0000000u : 0x40000000u};
			dused++;
			return;
		}
}
static void dstart(int l, const drum_def *d, float note, float vel, float ring, float bright)
{
	int best = 0;
	for (int i = 0; i < VOICES; i++) {
		if (!DV[i].kind) {
			best = i;
			break;
		}
		if (d->kind >= RUNGLER_ && DV[i].kind == d->kind) {      /* (there is one of each) */
			best = i;
			break;
		}
		if (DV[i].env * DV[i].amp < DV[best].env * DV[best].amp)
			best = i;
	}
	dvoice *v = &DV[best];
	const dvoice was = *v;
	dused += !v->kind;
	const float t = d->ring * ring, f = d->hz > 0.0f ? d->hz : mtof(note);
	*v = (dvoice){.kind = d->kind, .bus = (uint8_t)l, .env = 1.0f, .up = 1.0f, .dec = dfall(t), .amp = d->level * vel, .f = f, .click = d->hit};
	v->rise = (int)(d->rise * DSR);
	v->hold = v->rise + (int)(d->hold * DSR);
	v->left = v->hold + (int)(0.85f * t * DSR);         /* (to -51 dB) */
	if (v->rise) {
		v->env = 0.0f;
		v->up = 1.0f / (float)v->rise;
	}
	switch (d->kind) {
	case BODY_:
		v->f = f * (1.0f / DSR);
		v->bend = d->a;
		v->soft = dfall(d->b * 3.0f);
		for (int i = 0; i < 3; i++)             /* (a step of eight samples) */
			v->soft *= v->soft;
		v->q = 1.0f;
		break;
	case NOISE_: {
		/* a: the filter, times the note's pitch if it is small; b: its dfall; c: its damping */
		float x = (d->a < 40.0f ? d->a * f : d->a) * bright;
		x = x > 5500.0f ? 5500.0f : x;
		v->f = 2.0f * sin_(3.14159265f * x * (1.0f / DSR));
		v->bend = d->b;
		v->q = d->c;
		v->at = d->out;
		v->left += d->c < 0.1f ? (int)(13.8f * DSR / (d->c * 6.2831853f * x)) : 200;
		break;
	}
	case MODES_: {
		const float (*p)[4] = DPART[d->out & 3];
		float b = v->amp;
		v->m = 0;
		for (int i = 0; i < 4; i++)
			v->c[i] = v->r[i] = v->y1[i] = v->y2[i] = 0.0f;
		v->late = (int)(0.4f * (float)v->left);
		for (int i = 0; i < 4; i++, b *= d->a * (bright < 1.4f ? bright : 1.4f)) {
			const float fi = f * p[0][i];
			if (fi <= 0.0f || fi > 9500.0f)
				break;
			const float half = 3.14159265f * fi * (1.0f / DSR), s = sin_(half < 1.1f ? half : 1.1f), r = dfall(t * p[2][i]);
			const float cs = 1.0f - 2.0f * s * s, sn = 2.0f * s * ex2(-0.72134752f * s * s * (1.0f + 0.5f * s * s));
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
		const float half = 3.14159265f * x * (1.0f / DSR), s = sin_(half < 1.1f ? half : 1.1f);
		v->c[0] = 2.0f * d->c * (1.0f - 2.0f * s * s);
		v->r[0] = d->c * d->c;
		v->f = d->a * (1.0f / DSR);
		v->amp *= 1.0f - d->c;                  /* (as loud however sharply it rings) */
		break;
	}
	case STRING_: {
		v->buf = 0;
		for (int i = 1; i < STRINGS; i++) {     /* the one that has drung longest */
			int a = 0, b = 0;
			for (int j = 0; j < VOICES; j++)
				if (j != best && DV[j].kind == STRING_) {
					a = DV[j].buf == v->buf ? DV[j].left : a;
					b = DV[j].buf == i ? DV[j].left : b;
				}
			if (b < a)
				v->buf = (uint8_t)i;
		}
		for (int j = 0; j < VOICES; j++)
			if (j != best && DV[j].kind == STRING_ && DV[j].buf == v->buf) {
				DV[j].kind = 0;
				dused--;
			}
		const int n = (int)(DSR / f + 0.5f);
		v->m = v->late = n < 8 ? 8 : n > LONG ? LONG : n;
		v->bend = d->a;                         /* the share of samples that stay the right way up */
		v->q = 0.35f + 0.4f * (bright > 1.0f ? 1.0f : bright);
		break;
	}
	case RUNGLER_:
		v->f = f * (1.0f / DSR);
		v->bend = d->a;                         /* the second one's pitch over the first's */
		v->soft = d->b * bright;                /* the filter over the pitch */
		v->q = d->c;
		/* side C strikes two in one moment, and there is one of each. The same drum goes on from the first's wave; another one's
		 * fades beside it in a few ms. Or it would click */
		if (was.kind == RUNGLER_ && was.env > 0.5f && v->amp > 0.01f) {
			if (was.bus == l && was.f == v->f && was.bend == v->bend) {
				v->s[0] = was.s[0] * was.amp / v->amp;
				v->s[1] = was.s[1] * was.amp / v->amp;
				v->c[0] = was.c[0];
			} else
				dfade(was.bus, was.amp * (0.7f * was.s[0] + was.s[1]));
		}
		break;
	default:
		v->f = f * 6.0f * (1.0f / DSR);
		v->bend = d->a;                         /* how far the points wander */
		v->soft = 0.15f + 0.6f * (bright > 1.0f ? 1.0f : bright);
	}
}

/* ---- a ms of each ---- */
static void dbody(dvoice *v, float *o)
{
	const float dec = v->dec;
	float q = v->q, env = v->env * v->amp, k = v->click;
	uint32_t ph = v->ph;
	const float env0 = env;
	for (int n = 0; n < DN; n += 8) {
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
		for (int i = 0; i < DN; i++) {
			o[i] += k * white();
			k *= 0.985f;
		}
		v->click *= 0.6959f;
	}
	v->env *= env0 > 0.0f ? env / env0 : 0.0f;
	v->ph = ph;
	v->q = q;
}
__attribute__((always_inline)) static inline void dnoise_(dvoice *v, float *o, const int out)
{
	float lo = v->s[0], ba = v->s[1], env = v->env;
	const int n = v->m;
	const float up = n < v->rise ? v->up : 0.0f, dec = n < v->hold ? 1.0f : v->dec, a = v->amp, q = v->q;
	/* (the filter follows the shape, a step a ms) */
	float f = v->f * (1.0f + v->bend * env);
	f = f > 1.2f ? 1.2f : f;
	for (int i = 0; i < DN; i++) {
		env = env * dec + up;
		lo += f * ba;
		const float hi = white() * env - lo - q * ba;
		ba += f * hi;
		o[i] += a * (out == 0 ? lo : out == 1 ? ba : hi);
	}
	v->s[0] = lo;
	v->s[1] = ba;
	v->env = env > 1.0f ? 1.0f : env;
	v->m = n + DN;
}
static void dnoise(dvoice *v, float *o)
{
	if (v->at == 0)
		dnoise_(v, o, 0);
	else if (v->at == 1)
		dnoise_(v, o, 1);
	else
		dnoise_(v, o, 2);
}
/* two partials, a pair of samples at a time so that nothing has to be moved along */
#define DPAIR(m)                                                                                                         \
	const float c##m = v->c[m], r##m = v->r[m];                                                                     \
	float a##m = v->y1[m], b##m = v->y2[m];
#define DNEXT(m, y1, y2) y2##m = c##m * y1##m - r##m * y2##m;
static void dmodes(dvoice *v, float *o)
{
	DPAIR(0)
	DPAIR(1)
	if (v->m > 2 && v->left > v->late) {
		DPAIR(2)
		DPAIR(3)
		for (int i = 0; i < DN; i += 2) {
			DNEXT(0, a, b) DNEXT(1, a, b) DNEXT(2, a, b) DNEXT(3, a, b)
			const float x = b0 + b1 + b2 + b3;
			DNEXT(0, b, a) DNEXT(1, b, a) DNEXT(2, b, a) DNEXT(3, b, a)
			o[i] += x;
			o[i + 1] += a0 + a1 + a2 + a3;
		}
		v->y1[2] = a2, v->y2[2] = b2, v->y1[3] = a3, v->y2[3] = b3;
	} else
		for (int i = 0; i < DN; i += 2) {
			DNEXT(0, a, b) DNEXT(1, a, b)
			const float x = b0 + b1;
			DNEXT(0, b, a) DNEXT(1, b, a)
			o[i] += x;
			o[i + 1] += a0 + a1;
		}
	v->y1[0] = a0, v->y2[0] = b0, v->y1[1] = a1, v->y2[1] = b1;
	if (v->click > 0.002f) {
		float k = v->amp * v->click;
		for (int i = 0; i < DN; i++) {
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
static void dshaker(dvoice *v, float *o)
{
	float env = v->env, s = v->s[0], y1 = v->y1[0], y2 = v->y2[0];
	const int n = v->m;
	const float up = n < v->rise ? v->up : 0.0f, dec = n < v->hold ? 1.0f : v->dec, a = v->amp, c = v->c[0], r = v->r[0];
	const uint32_t p = (uint32_t)(v->f * 4294967295.0f);
	for (int i = 0; i < DN; i++) {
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
	v->m = n + DN;
}
static void dstring(dvoice *v, float *o)
{
	int16_t *const b = string_[v->buf];
	const int m = v->m;
	int i0 = v->hold;                       /* (a dstring has no use for its shape: this is where it is) */
	if (v->late > 0) {                      /* its first time round it is plucked: dnoise, as bright as the hit */
		float z = v->s[1];
		for (int i = 0, j = i0; i < DN; i++) {
			z += v->q * (white() - z);
			b[j] = (int16_t)(20000.0f * z);
			j = j + 1 < m ? j + 1 : 0;
		}
		v->late -= DN;
		v->s[1] = z;
	}
	const float dec = v->dec, dec2 = dec * dec;
	float env = v->env * v->amp * (1.0f / 20000.0f);
	const float env0 = env;
	const uint32_t p = v->bend >= 1.0f ? 0xFFFFu : (uint32_t)(v->bend * 65535.0f);
	uint32_t r = rn;
	int32_t x = (int32_t)v->s[0];
	for (int left = DN; left;) {             /* (to the end of the dstring, then from its dstart) */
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
static void drungler(dvoice *v, float *o)
{
	float pa = drung.pa, pb = drung.pb, lo = v->s[0], ba = v->s[1], env = v->env;
	const float a = v->amp, dec = v->dec, q = v->q;
	float ia = v->f * (0.6f + 1.6f * drung.dac), ib = v->f * v->bend * (1.3f - 0.8f * drung.dac), c = v->c[0];
	for (int i = 0; i < DN; i++) {
		pa += ia;
		pb += ib;
		if (pb >= 1.0f)
			pb -= 1.0f;
		if (pa >= 1.0f) {               /* the first one's turn takes in a bit of the second */
			pa -= 1.0f;
			drung.reg = (uint8_t)(drung.reg << 1 | ((pb > 0.5f) ^ (drung.reg >> 7)));
			drung.dac = (float)(drung.reg & 7u) * (1.0f / 7.0f);
			const float x = v->f * DSR * v->soft * (0.5f + 1.5f * drung.dac) * (0.4f + 0.6f * env);
			c = 2.0f * sin_(3.14159265f * (x > 5000.0f ? 5000.0f : x) * (1.0f / DSR));
			ia = v->f * (0.6f + 1.6f * drung.dac);
			ib = v->f * v->bend * (1.3f - 0.8f * drung.dac);
		}
		const float ta = 1.0f - 4.0f * __builtin_fabsf(pa - 0.5f), tb = 1.0f - 4.0f * __builtin_fabsf(pb - 0.5f);
		env *= dec;
		lo += c * ba;
		ba += c * (ta * tb * env - lo - q * ba);
		o[i] += a * (0.7f * lo + ba);
	}
	v->c[0] = c;
	drung.pa = pa;
	drung.pb = pb;
	v->s[0] = lo;
	v->s[1] = ba;
	v->env = env;
}
static void gendyn(dvoice *v, float *o)
{
	float env = v->env, ph = dgendy.ph, lo = v->s[0];
	int i0 = dgendy.i;
	const float a = v->amp;
	for (int i = 0; i < DN; i++) {
		ph += v->f * dgendy.d[i0];
		if (ph >= 1.0f) {               /* the point just left takes a step of its own */
			ph -= 1.0f;
			float y = dgendy.y[i0] + v->bend * white();
			dgendy.y[i0] = y > 1.0f ? 2.0f - y : y < -1.0f ? -2.0f - y : y;
			y = dgendy.d[i0] + 0.3f * v->bend * white();
			dgendy.d[i0] = y < 0.6f ? 0.6f : y > 1.5f ? 1.5f : y;
			i0 = i0 == 5 ? 0 : i0 + 1;
		}
		const float y0 = dgendy.y[i0], y1 = dgendy.y[i0 == 5 ? 0 : i0 + 1];
		env *= v->dec;
		lo += v->soft * (y0 + (y1 - y0) * ph - lo);
		o[i] += a * env * lo;
	}
	dgendy.ph = ph;
	dgendy.i = (uint8_t)i0;
	v->s[0] = lo;
	v->env = env;
}
/* every sound a lane can take, and the note it sits on */
static const struct { drum_def d; uint8_t note; } SND[] = {
	{{BODY_, 0, 0, 0, 0.81f, 0.45f, 0, 0, 0.9f, 0.03f, 0, 0.10f}, 33},   /* 1 kick low */
	{{BODY_, 0, 0, 0, 1.29f, 0.24f, 0, 0, 3.5f, 0.012f, 0, 0.35f}, 33},   /* 2 kick hard */
	{{BODY_, 0, 0, 51.0f, 1.60f, 0.26f, 0, 0, 1.8f, 0.018f, 0, 0.12f}, 33},   /* 3 kick clean */
	{{BODY_, 0, 0, 44.0f, 0.95f, 0.26f, 0, 0, 0.4f, 0.035f, 0, 0.03f}, 33},   /* 4 brush kick */
	{{BODY_, 0, 0, 43.0f, 1.10f, 0.45f, 0, 0, 0.30f, 0.045f, 0, 0.02f}, 33},   /* 5 felt kick */
	{{NOISE_, LOW, 0, 0, 8.67f, 0.012f, 0, 0.004f, 1.0f, 0.8f, 0.055f, 0}, 45},   /* 6 thump */
	{{BODY_, 0, 0, 0, 1.06f, 1.50f, 0, 0, 0.5f, 0.07f, 0, 0.06f}, 33},   /* 7 low drum */
	{{BODY_, 0, 0, 0, 1.15f, 0.55f, 0, 0, 0.35f, 0.04f, 0, 0.04f}, 40},   /* 8 heart */
	{{RUNGLER_, 0, 0, 0, 1.20f, 0.16f, 0, 0, 0.50f, 3.0f, 0.10f, 0}, 30},   /* 9 bit kick */
	{{RUNGLER_, 0, 0, 0, 1.12f, 0.20f, 0, 0, 1.37f, 7.0f, 0.35f, 0}, 45},   /* 10 rung */
	{{RUNGLER_, 0, 0, 0, 1.09f, 0.55f, 0, 0, 0.71f, 11.0f, 0.22f, 0}, 45},   /* 11 rung long */
	{{RUNGLER_, 0, 0, 0, 0.86f, 0.12f, 0, 0, 2.61f, 23.0f, 0.55f, 0}, 43},   /* 12 bit snare */
	{{GENDY_, 0, 0, 0, 0.93f, 0.30f, 0, 0, 0.35f, 0, 0, 0}, 40},   /* 13 growl */
	{{STRING_, 0, 0, 0, 0.81f, 0.35f, 0, 0, 0.80f, 0, 0, 0}, 40},   /* 14 twang */
	{{NOISE_, BAND, 40, 0, 0.42f, 0.03f, 0, 0.085f, 2500.0f, 0, 1.1f, 0}, 50},   /* 15 snare */
	{{NOISE_, BAND, 0, 0, 0.64f, 0.05f, 0, 0, 2700.0f, 0, 1.0f, 0}, 50},   /* 16 snare soft */
	{{NOISE_, BAND, 0, 0, 0.832f, 0.045f, 0, 0.105f, 1250.0f, 0.5f, 0.85f, 0}, 50},   /* 17 gated */
	{{NOISE_, BAND, 0, 0, 1.33f, 0.05f, 0, 0, 1900.0f, 0.6f, 0.7f, 0}, 50},   /* 18 snap */
	{{NOISE_, BAND, 0, 0, 0.79f, 0.13f, 0, 0.004f, 2100.0f, 0.5f, 0.8f, 0}, 50},   /* 19 crack */
	{{NOISE_, BAND, 0, 0, 0.42f, 0.16f, 0.010f, 0.01f, 1900.0f, 0.5f, 0.6f, 0}, 52},   /* 20 brush snare */
	{{NOISE_, BAND, 0, 0, 0.22f, 0.22f, 0.12f, 0, 1500.0f, 0.7f, 0.6f, 0}, 52},   /* 21 brush soft */
	{{NOISE_, LOW, 0, 0, 1.90f, 0.07f, 0.002f, 0.006f, 0.9f, 0.5f, 0.10f, 0}, 52},   /* 22 felt snare */
	{{MODES_, SKIN, 0, 0, 0.55f, 0.26f, 0, 0, 0.65f, 0, 0, 0.12f}, 57},   /* 23 hand */
	{{BODY_, 0, 0, 0, 0.64f, 0.11f, 0, 0, -0.55f, 0.022f, 0, 0}, 76},   /* 24 drip */
	{{NOISE_, HIGH, 0, 0, 0.080f, 0.028f, 0, 0, 5500.0f, 0, 1.0f, 0}, 72},   /* 25 hat */
	{{NOISE_, HIGH, 0, 0, 0.224f, 0.045f, 0, 0, 4800.0f, 0, 0.9f, 0}, 72},   /* 26 hiss */
	{{NOISE_, HIGH, 0, 0, 0.0832f, 0.012f, 0.16f, 0, 3400.0f, 0.5f, 0.8f, 0}, 72},   /* 27 backwards hiss */
	{{NOISE_, HIGH, 0, 0, 0.060f, 0.06f, 0.004f, 0, 4200.0f, 0.2f, 0.8f, 0}, 72},   /* 28 brush hat */
	{{NOISE_, BAND, 0, 0, 0.12f, 0.035f, 0.002f, 0, 2400.0f, 0.3f, 0.6f, 0}, 72},   /* 29 felt hat */
	{{SHAKER_, 0, 0, 0, 0.15f, 0.06f, 0.01f, 0.01f, 2600.0f, 4300.0f, 0.93f, 0}, 72},   /* 30 beads */
	{{SHAKER_, 0, 0, 0, 0.074f, 0.05f, 0.012f, 0.012f, 3400.0f, 5200.0f, 0.88f, 0}, 72},   /* 31 maraca */
	{{SHAKER_, 0, 0, 0, 0.34f, 0.10f, 0.004f, 0.02f, 900.0f, 7600.0f, 0.95f, 0}, 72},   /* 32 tambourine */
	{{SHAKER_, 0, 0, 0, 0.71f, 0.05f, 0, 0.01f, 500.0f, 6200.0f, 0.95f, 0}, 72},   /* 33 dust */
	{{MODES_, METAL, 0, 0, 0.14f, 1.50f, 0, 0, 0.95f, 0, 0, 0.10f}, 45},   /* 34 iron */
	{{NOISE_, BAND, 0, 0, 0.21f, 1.10f, 0.80f, 0.10f, 2.0f, 0, 0.10f, 0}, 57},   /* 35 breath */
	{{SHAKER_, 0, 0, 0, 0.092f, 0.90f, 0.70f, 0, 1300.0f, 3600.0f, 0.90f, 0}, 72},   /* 36 waves */
	{{NOISE_, HIGH, 0, 0, 0.070f, 1.40f, 2.3f, 0, 2600.0f, 0.6f, 0.6f, 0}, 72},   /* 37 swell */
	{{NOISE_, BAND, 0, 0, 0.16f, 0.10f, 0.09f, 0, 2300.0f, 0.7f, 0.25f, 0}, 60},   /* 38 scrape */
	{{MODES_, SKIN, 0, 0, 0.76f, 0.28f, 0, 0, 0.8f, 0, 0, 0.25f}, 45},   /* 39 land */
	{{BODY_, 0, 0, 186.0f, 0.63f, 0.11f, 0, 0, 0.5f, 0.01f, 0, 0}, 50},   /* 40 snare body */
};
#define NSND ((int)(sizeof SND / sizeof SND[0]))
static struct { signed char s, l, pit; float note, vel, ring, bright; } dline[8]; static int dfirst, dwait;
static void drums_seed(void) { ZERO(DV); dused = dfirst = dwait = 0; drung.reg = 0x5B; drung.pa = drung.pb = 0; drung.dac = 0.4f; for (int i = 0; i < 6; i++) { dgendy.y[i] = 0.8f * rb(); dgendy.d[i] = 1; } dgendy.ph = 0; dgendy.i = 0; rn = rnd() | 1; }
static void drum_put(int l, int s, float note, float vel, float ring, float bright) { if (dwait == 8 || s < 1 || s > NSND) return; const int i = (dfirst + dwait++) & 7; dline[i].s = s; dline[i].l = l; dline[i].pit = 0; dline[i].note = note; dline[i].vel = vel; dline[i].ring = ring; dline[i].bright = bright; if (SND[s - 1].d.with) drum_put(l, SND[s - 1].d.with, note, vel, ring, bright); }
/* the kit: four lanes, a sound each */
static void kt_hit(int l, float v, int who)
{
	const float *p = P[HIT], loose = p[3]; const int s = G.dl[l]; if (!s) return;
	const float n = SND[s - 1].note + (p[0] - 0.5f) * 24 + loose * 5 * rb() + (var[HIT] == 3 ? 0 : (hf(l, var[HIT], 21) - 0.5f) * 9), ring = ex2((p[1] - 0.4f) * 3.6f) * (1 + loose * 0.5f * rb()), br = ex2((p[2] - 0.5f) * 2.4f) * (1 + loose * 0.35f * rb());
	if (who > 20) { static const signed char TM[4] = {41, 45, 48, 52}; drum_put(1, 39, TM[(who - 21) & 3], v, ring, br); return; }      /* (the skins of their own fills) */
	drum_put(l, s, n, v, ring, br);
}
/* the lane's own drum on a note: only for the ones that have a pitch */
static void kt_tuned(int l, float v, float m)
{
	const float *p = P[HIT]; const int s = G.dl[l]; if (!s) return; const float n = SND[s - 1].note; while (m < n - 5) m += 12; while (m > n + 19) m -= 12;
	NOTED(2, m, v, 0); const int i = (dfirst + dwait) & 7, was = dwait; drum_put(l, s, m, v, ex2((p[1] - 0.4f) * 3.6f), ex2((p[2] - 0.5f) * 2.4f)); if (dwait > was) dline[i].pit = 1;
}
static void kt_run(const float *p)
{
	(void)p; static void (*const RUN[8])(dvoice *, float *) = {0, dbody, dnoise, dmodes, dshaker, dstring, drungler, gendyn}; static const float PL[4] = {0.72f, 0.85f, 0.45f, 0.62f}, PR[4] = {0.72f, 0.55f, 0.95f, 0.82f};
	if (dwait) { drum_def d = SND[dline[dfirst].s - 1].d; const int n = dfirst; const float up = (dline[n].note - SND[dline[n].s - 1].note) * (1.0f / 12); if (dline[n].pit) d.hz = 0; else if (d.hz > 0) d.hz *= ex2(up); if (d.kind == NOISE_ && d.a >= 40) d.a *= ex2(up * 0.5f); if (d.kind == SHAKER_) d.b *= ex2(up * 0.4f);      /* (tuned, whatever it is made of) */ dstart(dline[n].l, &d, dline[n].note, dline[n].vel, dline[n].ring, dline[n].bright); dfirst = (dfirst + 1) & 7; dwait--; }
	if (!dused) return;
	for (int h = 0; h < 2; h++) for (int i = 0; i < VOICES; i++) { dvoice *v = &DV[i]; if (!v->kind) continue; TL(2 + v->kind); float o[DN] = {0}; RUN[v->kind](v, o); const float l = PL[v->bus], r = PR[v->bus]; for (int j = 0; j < DN; j++) { HL[h * DN + j] += o[j] * l; HR[h * DN + j] += o[j] * r; } if ((v->left -= DN) <= 0) { v->kind = 0; dused--; } }
}
