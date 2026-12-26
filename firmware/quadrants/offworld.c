/* SPDX-License-Identifier: MIT
 * Off-world, harbor 0010: what The Living LFO's harbor 1011 plays (../living_lfo/living_lfo.c and web/ll_synth.c), made light
 * enough for this instrument. Its chords are in quadrants.c, in progressions of eleven and of five. Here are its pad, its
 * music box and its tenor.
 *
 * The pad: the chord's root, fifth, third and seventh, five saws each, 11 and 21 cents apart, and a sine under them. On a
 * new chord it dips for a moment, its notes slide over, and it swells for two and a half seconds; its filter goes from
 * low-pass to band-pass to notch and back in a minute. All of that goes through The Living LFO's chorus. Under it a bass
 * holds the root, an octave below, at times the fifth under that.
 * A saw is the slope of a parabola: each phase is squared, all of them are added up with their loudness, and only the
 * sums are differenced, once a side. So twenty saws cost less than Glag's five-saw voice does, and hardly fold over. */
#include "qd_core.h"

#define SR 24000.0f
#define N 24                            /* a ms */
#define TURNS (4294967296.0f / SR)      /* Hz to a phase's step */
#define SLIDE 2400                      /* ms until a slide is over */
#define TONES 4                         /* root, fifth, third, seventh */

static float quarter(uint32_t p)        /* a sine for 2^32 a turn, within 6 % */
{
	const float x = (float)(int32_t)p * (1.0f / 2147483648.0f);
	return 4.0f * x * (1.0f - __builtin_fabsf(x));
}
static uint32_t rn = 1;
static float unit(void) { rn = rn * 1664525u + 1013904223u; return (float)(rn >> 8) * (1.0f / 16777216.0f); }
static int pick(int n) { rn = rn * 1664525u + 1013904223u; return (int)((rn >> 12) % (uint32_t)n); }

/* ---- the pad ---- */
static struct saws_ {
	uint32_t ph[TONES][5];          /* a tone's saws: the middle one, two left (-11, +21 cents), two right (+11, -21) */
	uint32_t in[TONES][5];          /* and their steps */
	float hz[TONES], to[TONES], w[TONES];   /* where a tone is and is sliding to; how loud it is */
	int32_t wi[TONES];
	float least;                    /* the lowest tone's Hz */
	uint32_t sub, low, says;        /* the sine's, the bass's and the answer's phases */
	float zl, zr, zb;               /* the sine's and the answer's two sides, and the bass, as they were */
	float low_hz, low_next, low_env, low_vel, low_fall, says_hz, says_env, says_vel;
	int low_ms, low_new, says_ms;   /* how long they are held yet; a bass note that waits for the one before to go */
	float env, rel, swell, sweep;
	float g[2], ls[2], bs[2];       /* gains as they were: the saws', the sine's; the filters */
	float lo, ba, hi, loud, f;      /* and what they let through */
	uint8_t on, dip, alone, thin, few, beat, low_up;
	uint16_t moving;                /* ms its notes and their weights may still be changing */
	uint32_t sway;                  /* the chorus's wave */
	float wet[2];
	float d[2];                     /* how far back its taps are */
	int at;                         /* and where its tape is */
} W;
#define BACK (10 * N)                   /* (every other sample: its top is that much softer) */
#define DRY 0.575f                      /* the chorus: 0.85 of it, the dry part half as much less */
#define WET 0.85f
#define UNDER_IT 0.62f                  /* the bass, against the pad */
static float SWAY[2][BACK + N];
/* the products' high halves: one instruction each on the SP-1 */
#if defined(__ARM_FEATURE_DSP)
static inline int32_t high(int32_t a, int32_t b) { int32_t r; __asm__("smmul %0, %1, %2" : "=r"(r) : "r"(a), "r"(b)); return r; }
static inline int32_t more(int32_t a, int32_t b, int32_t s) { int32_t r; __asm__("smmla %0, %1, %2, %3" : "=r"(r) : "r"(a), "r"(b), "r"(s)); return r; }
#else
static inline int32_t high(int32_t a, int32_t b) { return (int32_t)((int64_t)a * b >> 32); }
static inline int32_t more(int32_t a, int32_t b, int32_t s) { return (int32_t)((uint32_t)s + (uint32_t)((int64_t)a * b >> 32)); }
#endif
/* two saws of one tone and two of another, N + 1 points: the first is where they were. (Five a turn: the loop itself costs
 * as much as a saw) */
static void four(int32_t *o, uint32_t *a, uint32_t *b, const uint32_t *ia, const uint32_t *ib, int32_t wa, int32_t wb, int add)
{
	uint32_t p = a[0], q = a[1], r = b[0], s = b[1];
	const uint32_t ip = ia[0], iq = ia[1], ir = ib[0], is = ib[1];
	const int32_t *const end = o + N + 1;
#define POINT more(more((int32_t)s, (int32_t)s, high((int32_t)r, (int32_t)r)), wb, high(more((int32_t)q, (int32_t)q, high((int32_t)p, (int32_t)p)), wa))
#define NEXT (p += ip, q += iq, r += ir, s += is)
#define FIVE(x) x(0); x(1); x(2); x(3); x(4); o += 5
#define SET(n) o[n] = POINT; NEXT
#define ADD(n) o[n] += POINT; NEXT
	if (add)
		while (o < end) {
			FIVE(ADD);
		}
	else
		while (o < end) {
			FIVE(SET);
		}
	a[0] = p - ip;
	a[1] = q - iq;
	b[0] = r - ir;
	b[1] = s - is;
}
/* and one of each */
static void two(int32_t *o, uint32_t *a, uint32_t *b, uint32_t ip, uint32_t iq, int32_t wa, int32_t wb, int add)
{
	uint32_t p = *a, q = *b;
	const int32_t *const end = o + N + 1;
#define PAIR more(high((int32_t)q, (int32_t)q), wb, high(high((int32_t)p, (int32_t)p), wa))
#define SET2(n) o[n] = PAIR; p += ip; q += iq
#define ADD2(n) o[n] += PAIR; p += ip; q += iq
	if (add)
		while (o < end) {
			FIVE(ADD2);
		}
	else
		while (o < end) {
			FIVE(SET2);
		}
	*a = p - ip;
	*b = q - iq;
}
uint8_t saws_on;                        /* anything of it sounds: every harbor asks, every ms */
/* the chord, in MIDI notes: root, fifth, third, seventh */
static float hz_of(int note) { return 440.0f * exp2_(((float)note - 69.0f) * (1.0f / 12.0f)); }
static float deep(float hz)             /* into the octave from 36 Hz */
{
	while (hz >= 72.0f)
		hz *= 0.5f;
	while (hz < 36.0f)
		hz *= 2.0f;
	return hz;
}
void saws_chord(const int n[4])
{
	for (int t = 0; t < TONES; t++) {
		W.to[t] = hz_of(n[t]);
		if (W.env <= 0.0f)
			W.hz[t] = W.to[t];
	}
	if (W.env <= 0.0f) {
		W.swell = 0.12f;
		W.few = W.thin;
	}
	W.dip = 14;
	W.on = saws_on = 1;
	W.moving = SLIDE;
}
void saws_end(float s)
{
	W.on = 0;
	W.low_ms = W.low_new = 0;
	W.rel = exp2_(-0.00996578f / (s > 0.05f ? s : 0.05f));
}
void saws_how(int alone, int thin)
{
	if (W.alone != alone)
		W.moving = SLIDE;
	W.alone = (uint8_t)alone;
	W.thin = (uint8_t)thin;
}
/* the bass, for so many ms: an octave below the pad's root, down to A0, or the fifth below that. Twelve seconds at most */
void saws_bass(int fifth, int ms)
{
	W.low_next = fifth ? 0.25f * W.to[1] : 0.5f * W.to[0];
	W.low_fall = 1.0f / (ms > 24000 ? 12000.0f : 0.5f * (float)ms);
	W.low_new = ms > 12000 ? 12000 : ms;
	W.low_vel = 0.9f + 0.2f * unit();
}
/* the low voice that answers the tenor */
static void says(int note, float vel, int ms)
{
	W.says_hz = hz_of(note);
	W.says_vel = vel;
	saws_on = 1;
	W.says_ms = ms;
}
static float glide(float x, float to, float up, float down) { return x < to ? (x + up > to ? to : x + up) : x - down < to ? to : x - down; }
void saws_mix(float *hl, float *hr, float *e, float *v)
{
	const float *c = pt.ch[3];
	const float slow = vw.stop >= -1 ? (vw.stop == -1 ? 0.5f : 1.0f) : vw.stop == -2 ? 0.33f : 0.25f;
	/* what moves once a ms */
	W.env = W.on ? glide(W.env, 1.0f, 1.0f / 60.0f, 0.0f) : W.env * W.rel;
	if (!W.on && W.env < 0.0005f)
		W.env = 0.0f;
	if (W.dip) {
		if (--W.dip == 0)               /* (where nobody hears them go) */
			W.few = W.thin;
		W.swell += (0.12f - W.swell) * 0.2f;
	} else
		W.swell += (1.0f - W.swell) * (3.0f / 2500.0f) * slow;
	W.sweep += slow * (1.0f / 59000.0f);
	W.sweep -= W.sweep >= 1.0f ? 1.0f : 0.0f;
	/* (the bass is there in 2 ms, sinks to 0.85 and goes in half a second, or in 12 ms when the next one comes) */
	if (W.low_new) {
		W.low_env -= 1.0f / 12.0f;
		if (W.low_env <= 0.0f) {
			W.low_env = 0.0f;
			W.low = 0;
			W.low_hz = W.low_next;
			W.low_ms = W.low_new;
			W.low_new = 0;
			W.low_up = 1;
		}
	} else if (W.low_ms > 0) {
		W.low_ms--;
		if (W.low_up)
			W.low_up = (W.low_env += 0.5f) < 1.0f;
		else
			W.low_env += (0.85f - W.low_env) * W.low_fall;
	} else
		W.low_env = W.low_env < 0.001f ? 0.0f : W.low_env * 0.998f;
	W.says_env = W.says_ms > 0 ? glide(W.says_env, 1.0f, 1.0f / 90.0f, 0.0f) : glide(W.says_env, 0.0f, 0.0f, 1.0f / 700.0f);
	W.says_ms -= W.says_ms > 0;
	/* the filter: how far it is from low-pass (0.5) by band-pass and notch to all of it (1). Every fourth ms, but in a dip */
	if (W.dip || (W.beat++ & 3u) == 0u) {
		float m = 0.81f + 0.31f * quarter((uint32_t)(W.sweep * 4294967040.0f) - 0x40000000u);
		m = m > 1.0f ? 1.0f : m;
		if (m < 0.75f) {
			const uint32_t p = (uint32_t)((m - 0.4f) * (0.25f / 0.35f) * 4294967296.0f);
			W.lo = W.hi = 0.7f * quarter(p);
			W.ba = quarter(p + 0x40000000u);
		} else {
			const uint32_t p = (uint32_t)((m - 0.75f) * 4294967296.0f);
			W.lo = 0.7f + 0.3f * quarter(p);
			W.ba = 0.0f;
			W.hi = 0.7f * quarter(p + 0x40000000u);
		}
		W.lo = W.lo < 0.5f ? 0.5f : W.lo;
		W.loud = 1.0f + 2.5f * W.ba + 1.44f * W.hi;
		W.hi *= 1.6f;
		float fc = W.hz[0] * exp2_(0.2f + 5.0f * m + 2.5f * (c[CP_TONE] - 0.55f)) * (0.35f + 0.65f * W.swell) * chr.f1 * (1.0f / 0.7f);
		fc = fc > 3600.0f ? 3600.0f : fc < 60.0f ? 60.0f : fc;
		const float h = 3.14159265f * fc * (1.0f / SR);
		W.f = 2.0f * h * (1.0f - h * h * (1.0f / 6.0f));
	}
	const float lo = W.lo, ba = W.ba, hi = W.hi, f = W.f, q = 1.48f;
	const float level = 0.39f * c[CP_LEVEL] * drama.dry * gain[3] * stay;
	const float a = level * W.env * W.swell * W.loud;

	/* the tones: their steps, and their weights over their steps (a parabola's slope is as steep as its saw is high) */
	static const float LOUD[TONES] = {1.0f, 0.70f, 0.45f, 0.40f};
	static const float CENTS[5] = {1.0f, 0.993666f, 1.012204f, 1.006374f, 0.987943f};
	int32_t mid[N + 1], left[N + 1], right[N + 1];
	if (W.moving) {
		W.moving--;
		W.least = 1e9f;
		for (int t = 0; t < TONES; t++) {
			W.hz[t] += (W.to[t] - W.hz[t]) * 0.005f;
			W.w[t] = glide(W.w[t], W.alone && t ? 0.0f : LOUD[t], 0.01f, 0.01f);
			W.least = W.hz[t] < W.least ? W.hz[t] : W.least;
			const float step = W.hz[t] * TURNS;
			for (int j = 0; j < 5; j++)
				W.in[t][j] = (uint32_t)(step * CENTS[j]);
		}
		for (int t = 0; t < TONES; t++)
			W.wi[t] = (int32_t)(W.w[t] * W.least / W.hz[t] * 1073741824.0f);
	}
	const int saws = W.env > 0.0f;
	if (saws) {
		two(mid, &W.ph[0][0], &W.ph[1][0], W.in[0][0], W.in[1][0], W.wi[0], W.wi[1], 0);
		two(mid, &W.ph[2][0], &W.ph[3][0], W.in[2][0], W.in[3][0], W.wi[2], W.wi[3], 1);
		if (W.few) {
			two(left, &W.ph[0][1], &W.ph[1][1], W.in[0][1], W.in[1][1], W.wi[0], W.wi[1], 0);
			two(left, &W.ph[2][1], &W.ph[3][1], W.in[2][1], W.in[3][1], W.wi[2], W.wi[3], 1);
			two(right, &W.ph[0][3], &W.ph[1][3], W.in[0][3], W.in[1][3], W.wi[0], W.wi[1], 0);
			two(right, &W.ph[2][3], &W.ph[3][3], W.in[2][3], W.in[3][3], W.wi[2], W.wi[3], 1);
		} else {
			four(left, &W.ph[0][1], &W.ph[1][1], &W.in[0][1], &W.in[1][1], W.wi[0], W.wi[1], 0);
			four(left, &W.ph[2][1], &W.ph[3][1], &W.in[2][1], &W.in[3][1], W.wi[2], W.wi[3], 1);
			four(right, &W.ph[0][3], &W.ph[1][3], &W.in[0][3], &W.in[1][3], W.wi[0], W.wi[1], 0);
			four(right, &W.ph[2][3], &W.ph[3][3], &W.in[2][3], &W.in[3][3], W.wi[2], W.wi[3], 1);
		}
	}
	/* the chorus, as in The Living LFO (ll_synth.c): two taps, 4 to 12 ms back, a quarter turn apart */
	W.sway += (uint32_t)(0.45f * 4294967296.0f / 1000.0f);
	const float d0 = W.d[0], d1 = W.d[1];
	W.d[0] = 96.0f + 48.0f * quarter(W.sway);
	W.d[1] = 96.0f + 48.0f * quarter(W.sway + 0x40000000u);
	const int i0 = (int)d0, i1 = (int)d1;
	const float *t0 = &SWAY[0][W.at + BACK - i0 - 1 - (W.at >= i0 + 1 ? BACK : 0)], *t1 = &SWAY[1][W.at + BACK - i1 - 1 - (W.at >= i1 + 1 ? BACK : 0)];
	float r0 = 1.0f - (d0 - (float)i0), r1 = 1.0f - (d1 - (float)i1);
	const float m0 = (d0 - W.d[0]) * (2.0f / (float)N), m1 = (d1 - W.d[1]) * (2.0f / (float)N);
	float *const w0 = &SWAY[0][W.at], *const w1 = &SWAY[1][W.at];
	/* the sine and the bass under it, and the low voice that answers. (As loud against each other as The Living LFO's) */
	const uint32_t is = (uint32_t)(deep(W.hz[0]) * TURNS), il = (uint32_t)(W.low_hz * TURNS), iy = (uint32_t)(W.says_hz * TURNS);
	uint32_t back0 = (uint32_t)(2.0f * d0 * (float)is), back1 = (uint32_t)(2.0f * d1 * (float)is);
	const int32_t on0 = (int32_t)(-4.0f * m0 * (float)is), on1 = (int32_t)(-4.0f * m1 * (float)is);
	const float g1[2] = {0.1693f * a * SR / (1073741824.0f * W.least), 0.30f * a};
	const float bass = UNDER_IT * level * W.env * W.low_env * W.low_vel, answer = c[CP_LEVEL] * drama.dry * W.says_vel * W.says_vel * W.says_env;
	/* (six points a ms, and straight lines between them: they are far below what that spoils) */
	float g = W.g[0], zl = W.zl, zr = W.zr, zb = W.zb;
	const float dg = (g1[0] - g) * (1.0f / (float)N), ds = (g1[1] - W.g[1]) * (1.0f / 6.0f);
	const float ke = 1.4f * c[CP_ECHO], kv = 1.4f * c[CP_VERB];
	float u0 = W.wet[0], u1 = W.wet[1];
	float s = W.g[1], l0 = W.ls[0], b0 = W.bs[0], l1 = W.ls[1], b1 = W.bs[1];
	/* (what is left of the input after the filter's two, sorted by what each is of) */
	const float gx = hi, gl = lo - hi, gb = (ba - hi) * q;
	for (int n = 0; n < N; n += 4) {
		s += ds;
		W.sub += 4u * is;
		back0 += (uint32_t)on0;
		back1 += (uint32_t)on1;
		float to = DRY * quarter(W.sub), tl = s * (to + WET * quarter(W.sub - back0)), tr = s * (to + WET * quarter(W.sub - back1)), tb = 0.0f;
		if (answer > 0.0f) {
			W.says += 4u * iy;
			to = answer * quarter(W.says);
			tl += to;
			tr += to;
		}
		if (bass > 0.0f) {
			W.low += 4u * il;
			tb = bass * quarter(W.low);
		}
		const float dl = 0.25f * (tl - zl), dr = 0.25f * (tr - zr), db = 0.25f * (tb - zb);
		for (int i = n; i < n + 4; i += 2) {
			float yl0 = 0.0f, yr0 = 0.0f, yl1 = 0.0f, yr1 = 0.0f;
			if (saws) {
				/* one sample of a side's saws, through its filter */
#define SIDE(o, m, side, j, l, b) do { \
					const float x = (float)(side[(j) + 1] - side[j] + (m)) * g; \
					l += f * b; \
					o = gx * x + gl * l + gb * b; \
					b += f * (x - l - q * b); } while (0)
				int32_t k = mid[i + 1] - mid[i];
				k = (k >> 1) + (k >> 3);
				g += dg;
				SIDE(yl0, k, left, i, l0, b0);
				SIDE(yr0, k, right, i, l1, b1);
				k = mid[i + 2] - mid[i + 1];
				k = (k >> 1) + (k >> 3);
				g += dg;
				SIDE(yl1, k, left, i + 1, l0, b0);
				SIDE(yr1, k, right, i + 1, l1, b1);
				const int j = i >> 1;
				w0[j] = yl0 + yl1;
				w1[j] = yr0 + yr1;
				r0 += m0;
				r1 += m1;
				const float a0 = (0.25f * WET) * (t0[j] + r0 * (t0[j + 1] - t0[j])), a1 = (0.25f * WET) * (t1[j] + r1 * (t1[j + 1] - t1[j]));
				yl0 = DRY * yl0 + a0 + u0;
				yr0 = DRY * yr0 + a1 + u1;
				yl1 = DRY * yl1 + a0 + a0;
				yr1 = DRY * yr1 + a1 + a1;
				u0 = a0;
				u1 = a1;
			}
			zl += dl;
			zr += dr;
			zb += db;
			hl[i] += yl0 + zl + zb;
			hr[i] += yr0 + zr + zb;
			zl += dl;
			zr += dr;
			zb += db;
			yl1 += zl;
			yr1 += zr;
			hl[i + 1] += yl1 + zb;
			hr[i + 1] += yr1 + zb;
			/* (the sends take every other sample, twice as loud: texs.c, mix) */
			const float sum = yl1 + yr1 + 0.1f * zb;
			e[i + 1] += ke * sum;
			v[i + 1] += kv * sum;
		}
		zl = tl;
		zr = tr;
		zb = tb;
	}
	/* (its first ms again after its last, so that a tap never has to turn back) */
	if (W.at <= N / 2)
		for (int i = 0; i < N / 2; i++) {
			SWAY[0][W.at + BACK + i] = w0[i];
			SWAY[1][W.at + BACK + i] = w1[i];
		}
	W.at += N / 2;
	W.at -= W.at == BACK ? BACK : 0;
	W.zl = zl;
	W.zr = zr;
	W.zb = zb;
	W.wet[0] = u0;
	W.wet[1] = u1;
	W.g[0] = g1[0];
	W.g[1] = g1[1];
	saws_on = W.on || W.env > 0.0f || W.says_env > 0.0f || W.says_ms > 0;
	W.ls[0] = l0; W.bs[0] = b0; W.ls[1] = l1; W.bs[1] = b1;
}
static void bells_init(void);
void saws_init(uint32_t seed)
{
	static const struct saws_ Z;
	W = Z;
	saws_on = bells_on = 0;
	bells_init();
	rn = seed ^ 0xA54FF53Au;
	for (int t = 0; t < TONES; t++) {
		W.hz[t] = W.to[t] = 100.0f;
		for (int j = 0; j < 5; j++)
			W.ph[t][j] = (uint32_t)pick(1 << 20) << 12;
	}
	W.d[0] = W.d[1] = 96.0f;
	for (int i = 0; i < BACK + N; i++)
		SWAY[0][i] = SWAY[1][i] = 0.0f;
	W.low_hz = W.says_hz = 50.0f;
	W.swell = 1.0f;
	W.moving = 1;
}

typedef struct { uint8_t n, len[6], role; int8_t off[6]; int tone; } motif;
static struct {
	motif now, first;               /* the part being played; the motif it comes from */
	uint8_t part, k, split, gap;    /* 1 the motif, 2 again, 3 the answer, 0 a breath; its next note; a breath inside it */
	uint8_t heard, chord, prog;     /* notes in this phrase; the chord its sets are for */
	int wait, last;                 /* steps until the next thing; the last note */
	uint32_t age;                   /* steps since it came in */
	int hist[4], held[4];           /* the phrase's last notes and their lengths */
	int lag, note, vel, ms;         /* a note a little behind the beat */
	struct { int8_t at; uint8_t note, len; } back[3];
	uint16_t set, home, beauty, role[4];    /* pitch classes: the melody's, the root and the fifth, the rest */
	float arc, breath;
} T;

/* ---- a degree of the chord now, from its root: 7 is an octave ---- */
static int degree(int d)
{
	int n[7], o = 0;
	chord_seven(&PROG(vw.prog)[vw.chord], vw.key, n);
	for (; d < 0; d += 7)
		o -= 12;
	return n[d % 7] + o + 12 * (d / 7);
}

/* ================================================================ the music box (a texture)
 * The Living LFO's, by its own rules (../living_lfo/web/ll_synth.c, tw_start and note_on). Its phrases: six to eight of the
 * chord's tones and colours over G4, up and turning back, ending on a question. A note every 0.36 s with a touch of swing,
 * whatever the rocker does, then 6 to 14 s of nothing. At 1/4 and 1/8 another may follow a new chord or a note of the
 * tenor's; and the slower, the softer its notes come in: over 0.17 s at 1/2, 0.67 s at 1/4, 1.5 s at 1/8. */
static const int8_t PHRASE[4][8] = {{0, 2, 4, 7, 8, 7, 4, 6}, {4, 2, 4, 6, 7, 6, 8, -1}, {7, 4, 2, 4, 5, 4, 8, -1}, {2, 4, 6, 4, 7, 6, 5, -1}};
const lane_def BOX[QD_LANES] = {
	{8, 1, 0, 1, 8, 0, 0.02f, 0.20f, 1.0f, 1, 1}, {1, 16, 0, 1, 1, 0, 2.0f, 3.0f, 1.0f, 1, 1}, {1, 16, 0, 1, 1, 0, 2.0f, 3.0f, 1.0f, 1, 1}};

/* ---- its voice: Glag's music box (../living_lfo/glag/glag_new.h, mbox_control) as The Living LFO sets it, a sine and two
 * partials that are soon gone. Each is a resonator, two multiplications a sample with its decay in them; Glag's low-pass is in
 * how loud each one is; and every note has a place of its own between the sides ---- */
#define NOTES 8
typedef struct { float a, b, c, d; } ring_;     /* the last sample, the one before, and what they are multiplied by */
static struct bell_ {
	ring_ o[3];
	float amp, env, rise, l, r;     /* how loud; how far it has come in, and by how much a ms */
	float gl, gr;                   /* the sides' gains, as they were */
	int ms, more;                   /* until it is too soft to hear, and until its partials are */
	uint8_t on;
} B[NOTES];
static float bells_g;                   /* the box's gain, as it was */
uint8_t bells_on;
static float cosine(float w)            /* 0 .. 2 */
{
	const float x = w * w;
	return 1.0f - x * (0.5f - x * (4.1666667e-2f - x * (1.3888889e-3f - x * (2.4801587e-5f - x * (2.7557319e-7f - x * 2.0876757e-9f)))));
}
/* what a sample leaves of it: 60 dB down in 1.57 s, and the partials in 0.4 and 0.2 s besides */
#define STAYS 0.99981657f
static const float KEEP[2][3] = {{STAYS, 0.99909742f, 0.99837820f}, {1.0f, 0.99928070f, 0.99856192f}};       /* (not while it comes in) */
static void decays(ring_ *o, float r) { o->c *= r; o->d *= r * r; }
static void bell(int note, float amp)
{
	static const float AT[3] = {1.0f, 2.756f, 5.404f};
	struct bell_ *v = &B[0];
	for (int i = 1; i < NOTES && v->on; i++)
		if (!B[i].on || B[i].ms < v->ms)
			v = &B[i];
	const float u = vw.stop < 0 ? (float)-vw.stop * (1.0f / 3.0f) : 0.0f, in = 4.0f + 1500.0f * u * u;       /* ms */
	const float n = (float)note, tilt = 1.0f - (n - 60.0f) * 0.02f, w = hz_of(note) * (6.2831853f / SR);
	const float k = 0.245f * exp2_((48.0f - n) * (1.0f / 24.0f)), G[3] = {1.0f, k, 0.5f * k};       /* (the partials fall away above C3) */
	for (int i = 0; i < 3; i++) {
		const float c = cosine(w * AT[i]), pole = 0.48804f;             /* 2740 Hz */
		const float low = (1.0f - pole) * __builtin_sqrtf(1.0f / (1.0f - 2.0f * pole * c + pole * pole));
		ring_ *o = &v->o[i];
		o->a = 0.0f;                    /* it starts from its zero */
		o->b = -G[i] * low * __builtin_sqrtf(1.0f - c * c);
		o->c = 2.0f * c;
		o->d = 1.0f;
		decays(o, KEEP[u > 0.0f][i]);
	}
	/* (as far under the pad as there, at every stop: the notes that swell in pile up) */
	static const float UNDER[4] = {1.0f, 0.85f, 0.43f, 0.47f};
	v->amp = amp * UNDER[vw.stop < 0 ? -vw.stop : 0] * (tilt > 1.0f ? 1.0f : tilt < 0.55f ? 0.55f : tilt);
	v->env = v->gl = v->gr = 0.0f;
	v->rise = 1.0f / in;
	v->ms = (int)in + 1350;
	v->more = u > 0.4f ? 0 : 250;           /* (coming in for longer than that, nobody hears them) */
	v->on = bells_on = 1;
	const uint32_t at = (uint32_t)(4294967296.0f * (0.05f + 0.15f * unit()));     /* up to six tenths to a side */
	v->l = quarter(at + 0x40000000u);
	v->r = quarter(at);
}
/* a note while it comes in or its partials sound */
static void young(float *l, float *r, struct bell_ *v, float dl, float dr)
{
	float a0 = v->o[0].a, b0 = v->o[0].b, a1 = v->o[1].a, b1 = v->o[1].b, a2 = v->o[2].a, b2 = v->o[2].b, gl = v->gl, gr = v->gr;
	const float c0 = v->o[0].c, d0 = v->o[0].d, c1 = v->o[1].c, d1 = v->o[1].d, c2 = v->o[2].c, d2 = v->o[2].d;
#define RING(x, y, c, d) y = c * x - d * y      /* the sample after x, in place of y */
	for (int i = 0; i < N; i += 2) {
		RING(a0, b0, c0, d0); RING(a1, b1, c1, d1); RING(a2, b2, c2, d2);
		float y = b0 + b1 + b2;
		gl += dl; gr += dr;
		l[i] += gl * y; r[i] += gr * y;
		RING(b0, a0, c0, d0); RING(b1, a1, c1, d1); RING(b2, a2, c2, d2);
		y = a0 + a1 + a2;
		gl += dl; gr += dr;
		l[i + 1] += gl * y; r[i + 1] += gr * y;
	}
	v->o[0].a = a0; v->o[0].b = b0; v->o[1].a = a1; v->o[1].b = b1; v->o[2].a = a2; v->o[2].b = b2;
}
/* two that only ring */
static void old(float *l, float *r, struct bell_ *v, struct bell_ *w)
{
	float a0 = v->o[0].a, b0 = v->o[0].b, a1 = w->o[0].a, b1 = w->o[0].b;
	const float c0 = v->o[0].c, d0 = v->o[0].d, c1 = w->o[0].c, d1 = w->o[0].d, l0 = v->gl, r0 = v->gr, l1 = w->gl, r1 = w->gr;
	for (int i = 0; i < N; i += 2) {
		RING(a0, b0, c0, d0); RING(a1, b1, c1, d1);
		l[i] += l0 * b0 + l1 * b1; r[i] += r0 * b0 + r1 * b1;
		RING(b0, a0, c0, d0); RING(b1, a1, c1, d1);
		l[i + 1] += l0 * a0 + l1 * a1; r[i + 1] += r0 * a0 + r1 * a1;
	}
	v->o[0].a = a0; v->o[0].b = b0; w->o[0].a = a1; w->o[0].b = b1;
}
static void bells_init(void)
{
	for (int i = 0; i < NOTES; i++)
		B[i].on = 0;
	bells_g = 0.0f;
}
/* (most of it is reverb, as there: ten times what the others send) */
void bells_mix(float *hl, float *hr, float *e, float *v)
{
	static struct bell_ none;
	const float *c = pt.ch[2];
	const float to = 0.0265f * c[CP_LEVEL] * drama.dry * gain[2], dg = (to - bells_g) * (1.0f / (float)N), ke = 2.5f * c[CP_ECHO], kv = 14.0f * c[CP_VERB];
	float l[N], r[N], g = bells_g;
	struct bell_ *one = 0;
	for (int i = 0; i < N; i++)
		l[i] = r[i] = 0.0f;
	bells_on = 0;
	for (int i = 0; i < NOTES; i++) {
		struct bell_ *b = &B[i];
		if (!b->on)
			continue;
		if (b->env < 1.0f && (b->env += b->rise) >= 1.0f) {
			b->env = 1.0f;
			if (b->o[0].d == 1.0f)
				decays(&b->o[0], STAYS);
		}
		const float a = b->amp * b->env, gl = a * b->l, gr = a * b->r;
		if (b->more > 0) {
			b->more--;
			young(l, r, b, (gl - b->gl) * (1.0f / (float)N), (gr - b->gr) * (1.0f / (float)N));
			b->gl = gl;
			b->gr = gr;
		} else {
			b->gl = gl;
			b->gr = gr;
			if (one)
				old(l, r, one, b);
			one = one ? 0 : b;
		}
		b->on = --b->ms > 0;
		bells_on = 1;
	}
	if (one)
		old(l, r, one, &none);
	for (int i = 0; i < N; i++) {
		g += dg;
		const float x = g * l[i], y = g * r[i];
		hl[i] += x;
		hr[i] += y;
		if (i & 1) {                    /* (as the saws' sends) */
			e[i] += ke * (x + y);
			v[i] += kv * (x + y);
		}
	}
	bells_g = to;
}

/* ---- its phrases ---- */
static struct {
	uint8_t n, k, chord;            /* a phrase's notes, and how many it has played; the chord there was */
	float wait, own;                /* ms to its next note; to the next phrase of its own accord */
	int cool;                       /* until one may be asked for */
} X;
static void box_start(int ms)
{
	const int8_t *f = PHRASE[pick(4)];
	int off = 0;
	for (X.n = X.k = 0; X.n < 8 && f[X.n] >= 0; X.n++) {
		const int raw = degree(f[X.n]);
		int m = raw;
		if (!X.n) {
			while (m < 67)
				m += 12;
			while (m > 76)
				m -= 12;
			off = m - raw;
		}
		m = raw + off;
		while (m > 88)
			m -= 12;
		vw.lane[6].note[X.n] = (uint8_t)m;
	}
	vw.lane[6].len = X.n;
	vw.lane[6].starts++;
	for (int i = 0; i < 8; i++)
		vw.lane[6].on[i] = i < X.n ? 1 : 2;
	X.wait = (float)ms;
	X.cool = 1500;
}
/* at 1/4 and 1/8, one time in so many, a phrase in so many ms */
static void box_ask(float chance, int ms)
{
	if (vw.stop <= -2 && vw.preset[2] == OFF_BOX && X.k >= X.n && X.cool <= 0 && fs[2] > 0.05f && may(2) && unit() < chance)
		box_start(ms);
}
/* a note of the tenor's, so many ms long */
static void box_heard(int ms)
{
	const int in = (int)(0.35f * (float)ms);
	box_ask(0.15f, in < 300 ? 300 : in > 2500 ? 2500 : in);
}
void box_rolled(void)
{
	X.n = X.k = 0;
	X.own = 3000.0f;
	X.cool = 0;
	X.chord = 255;
	for (int l = 6; l < 9; l++)
		for (int s = 0; s < 16; s++)
			vw.lane[l].note[s] = 0;
}
void box_step(uint32_t k)
{
	const uint8_t c = (uint8_t)(16u * vw.prog + vw.chord);
	if (X.chord != c && X.chord != 255)
		box_ask(0.3f, 600);
	X.chord = c;
	if (!(k & (vw.stop == -3 ? 31u : 15u)))
		box_ask(0.008f, 100);
}
void box_tick(uint32_t inc)
{
	(void)inc;
	if (X.k >= X.n) {                       /* nothing: until its time comes */
		X.cool -= X.cool > 0;
		if ((X.own -= gl_speed) > 0.0f)
			return;
		X.own = 500.0f;
		if (fs[2] <= 0.05f || !may(2))
			return;
		X.own = 6000.0f + 8000.0f * unit();
		box_start(0);
	}
	if ((X.wait -= gl_speed) > 0.0f)
		return;
	const int last = X.k + 1 == X.n, note = vw.lane[6].note[X.k];
	vw.lane[6].pos = X.k;
	if (may(2)) {
		bell(note, last ? 0.85f : 1.0f);
		shown(6, note, last ? 62 : 72, 300);
	}
	X.wait += ++X.k & 1u ? 400.0f : 320.0f;
}
void box_patch(float *c) { c[CP_LEVEL] = TEX[OFF_BOX].level * ramp01(fs[2], 0.02f, 0.70f); }

/* ================================================================ the tenor (an arp)
 * The Living LFO's phrase writer (Glag's, there): a motif of one to five notes that comes to rest on the chord's third,
 * seventh, fifth or a colour; the same again on the chord there is then, changed a little; an answer, now and then home,
 * more often not, or none; and whole bars of breath. A low voice may give the last notes back. How full it is comes and
 * goes over four minutes, and with F1. Its steps are a quarter note, its bar two of ours. Glag's saxophone. */
#define LOW 50
#define TOP 70
const lane_def TENOR[QD_LANES] = {
	{5, 4, 0, 1, 2, 0, 0.04f, 0.25f, 1.0f, 1, 1}, {3, 4, 0, 1, 2, 0, 0.10f, 0.35f, 1.0f, 1, 1}, {1, 16, 0, 1, 1, 0, 2.0f, 3.0f, 1.0f, 1, 1}};
static const uint8_t RHYTHM[14][6] = {{6}, {2, 6}, {1, 7}, {4, 8}, {3, 1, 6}, {1, 1, 6}, {2, 2, 8}, {1, 1, 2, 6}, {1, 1, 2, 6}, {2, 2, 8},
	{1, 1, 1, 1, 8}, {3, 1, 8}, {2, 1, 1, 2, 6}, {4, 2, 8}};
static uint16_t bit(int m) { return (uint16_t)(1u << (m + 120) % 12); }
/* what may be sung on the chord now: the scale (B Lydian, from the key) less what rubs against a chord tone, and the chord with
 * its colours */
static void sets(void)
{
	int n[7];
	if (T.chord == vw.chord && T.prog == vw.prog && T.set)
		return;
	T.chord = vw.chord;
	T.prog = vw.prog;
	chord_seven(&PROG(vw.prog)[vw.chord], vw.key, n);
	const int octave = (n[6] - n[0]) % 12 == 0;
	const uint16_t chord = (uint16_t)(bit(n[0]) | bit(n[2]) | bit(n[4]) | bit(n[6])), color = (uint16_t)((bit(n[1]) | bit(n[3]) | bit(n[5])) & ~chord);
	uint16_t set = (uint16_t)(chord | color);
	for (int p = 0; p < 12; p++)
		if ((0xAD5u >> p & 1u) && !(chord & (bit(vw.key + p + 1) | bit(vw.key + p + 11))))
			set |= bit(vw.key + p);
	T.set = set;
	T.home = (uint16_t)(bit(n[0]) | bit(n[4]));
	T.role[0] = bit(n[2]);
	T.role[1] = octave ? bit(n[2]) : bit(n[6]);
	T.role[2] = bit(n[4]);
	T.role[3] = color ? color : bit(n[2]);
	T.beauty = (uint16_t)(T.role[0] | T.role[1] | T.role[2] | color);
}
static int by(uint16_t set, int m, int n)       /* n steps through a set */
{
	for (; n > 0; n--)
		do m++; while (!(set & bit(m)));
	for (; n < 0; n++)
		do m--; while (!(set & bit(m)));
	return m;
}
static int near(uint16_t set, int m, int lo, int hi)
{
	for (int d = 0; d < 12; d++) {
		if (m - d >= lo && m - d <= hi && (set & bit(m - d)))
			return m - d;
		if (m + d >= lo && m + d <= hi && (set & bit(m + d)))
			return m + d;
	}
	return m;
}
/* over four minutes: sparse, filling, pulling back, fullest, less again; then round from the middle */
static float arc(uint32_t s)
{
	static const uint8_t AT[7] = {0, 35, 75, 110, 150, 195, 240};
	static const float Y[7] = {0.2f, 0.45f, 0.85f, 0.5f, 0.95f, 0.35f, 0.45f};
	const int first = s < 240u;
	const float x = (float)(s % 240u);
	int i = 0;
	while (i < 5 && x >= (float)AT[i + 1])
		i++;
	const float y0 = i == 0 && !first ? 0.45f : Y[i];
	return y0 + (Y[i + 1] - y0) * (x - (float)AT[i]) / (float)(AT[i + 1] - AT[i]);
}
static void motif_new(motif *t)
{
	const uint8_t *r = RHYTHM[T.arc > 0.62f ? 8 + pick(6) : T.arc < 0.35f || unit() < 0.42f || unit() >= (T.arc - 0.35f) * 3.7f ? pick(4) : 4 + pick(4)];
	for (t->n = 0; t->n < 6 && r[t->n]; t->n++)
		t->len[t->n] = r[t->n];
	const float x = unit(), sh = unit();
	t->role = x < 0.29f ? 0 : x < 0.585f ? 1 : x < 0.69f ? 2 : 3;
	t->tone = near(T.role[t->role], LOW + 3 + pick(TOP - LOW - 4), LOW + 3, TOP - 2);
	/* into it: a sigh, an arch, a turn, a rise */
	const int m = t->n - 1, shape = sh < 0.4f ? 0 : sh < 0.7f ? 1 : sh < 0.85f ? 2 : 3;
	int up = 0, down = 0;
	for (int j = 0; j < m; j++) {
		const int o = shape == 0 ? m - j : shape == 1 ? (j == 0 && m > 1 ? -2 : m - j) : shape == 2 ? ((m - j) & 1 ? 1 : -1) : j - m;
		t->off[j] = (int8_t)o;
		up = o > up ? o : up;
		down = o < down ? o : down;
	}
	t->off[m] = 0;
	/* out of its range: the shape in a mirror, or an octave in */
	if (by(T.set, t->tone, up) > TOP + 2 || by(T.set, t->tone, down) < LOW - 2) {
		if (by(T.set, t->tone, -down) <= TOP + 2 && by(T.set, t->tone, -up) >= LOW - 2)
			for (int j = 0; j < m; j++)
				t->off[j] = (int8_t)-t->off[j];
		else if (by(T.set, t->tone, up) > TOP + 2 && t->tone - 12 >= LOW)
			t->tone -= 12;
		else if (t->tone + 12 <= TOP)
			t->tone += 12;
	}
}
static int motif_note(const motif *t, int k, uint16_t last)
{
	int m = k == t->n - 1 ? near(last, t->tone, LOW, TOP) : by(T.set, t->tone, t->off[k]);
	m += m < LOW - 2 ? 12 : 0;
	return m > TOP + 2 ? m - 12 : m;
}
/* the motif again: whole, cut short and held, late, on another colour, or leaning in from the other side. Steps it is late */
static int again(void)
{
	motif *t = &T.now;
	*t = T.first;
	t->tone = near(T.role[t->role], t->tone, LOW, TOP);
	const float r = unit();
	const int n = t->n;
	if (r < 0.3f)
		return 0;
	if (r < 0.5f && n > 2) {
		int held = 0;
		for (int k = 0; k < n - 2; k++)
			held += t->len[k];
		t->len[0] = t->len[n - 2];
		t->off[0] = t->off[n - 2];
		t->len[1] = (uint8_t)(t->len[n - 1] + held);
		t->off[1] = 0;
		t->n = 2;
	} else if (r < 0.7f)
		return 2;
	else if (r < 0.85f) {
		t->role = (uint8_t)((t->role + 1 + pick(3)) & 3);
		t->tone = near(T.role[t->role], t->tone, LOW, TOP);
	} else if (n > 1)
		t->off[n - 2] = (int8_t)(t->off[n - 2] == 1 ? -1 : 1);
	return 0;
}
static int answer(void)
{
	motif *t = &T.now;
	const float q = unit();
	const int last = T.last ? T.last : t->tone;
	if (q >= 1.0f - 0.25f * (1.2f - T.arc))
		return 0;                       /* (none: the space is the answer) */
	t->off[0] = t->off[1] = t->off[2] = 0;
	t->len[0] = t->len[1] = 2;
	if (q < 0.155f) {                       /* down, to the root or the fifth */
		const int three = unit() < 0.5f;
		t->n = three ? 3 : 2;
		t->off[0] = three ? 2 : 1;
		t->off[1] = three ? 1 : 0;
		t->len[t->n - 1] = 8;
		t->tone = near(T.home, last - 3, LOW, last - 1);
	} else if (q < 0.455f) {                /* up, to the third or a colour */
		t->n = 2;
		t->off[0] = -1;
		t->len[1] = 8;
		t->tone = near((uint16_t)(T.role[0] | T.role[3]), last + 3, last + 1, TOP);
	} else {
		t->n = 1;
		t->len[0] = 8;
		t->tone = near((uint16_t)(T.home | T.beauty), last, LOW, TOP);
	}
	return 1;
}
static void inside(void)                        /* a breath inside a part */
{
	const float room = T.arc > 0.7f ? 0.0f : T.arc < 0.35f ? 1.0f : 0.6f * (1.4f - T.arc), long_ = T.arc < 0.35f ? 0.375f : T.arc < 0.55f ? 0.125f : 0.0f;
	T.split = T.gap = 0;
	if (T.now.n < 2 || unit() >= room)
		return;
	T.split = T.now.n >= 3 && unit() < 0.55f ? 2 : 1;
	T.gap = (uint8_t)(unit() < long_ ? 8 + pick(9) : 3 + pick(5));
}
/* the low voice, at the next bar: the phrase's last notes, an octave or two down. How long the tenor waits for it */
static int gives_back(int pos)
{
	if (T.heard < 2 || vw.lane[1].level < 0.02f || unit() >= 0.75f * (0.6f + 0.4f * T.arc))
		return 0;
	const int n = T.heard > 3 ? 3 : T.heard;
	int at = 8 - pos;
	at += at < 2 ? 8 : 0;
	qd_lane_view *v = &vw.lane[1];
	for (int i = 0; i < QD_LANES; i++)
		v->on[i] = 2;
	for (int i = 0; i < n; i++) {
		const int h = (T.heard - n + i) & 3, d = T.held[h] > 6 ? 6 : T.held[h];
		int m = T.hist[h] - 12;
		m += m < 43 ? 12 : 0;
		m -= m > 47 ? 12 : 0;
		T.back[i].at = (int8_t)at;
		T.back[i].note = v->note[i] = (uint8_t)m;
		T.back[i].len = (uint8_t)d;
		v->on[i] = 1;
		at += d;
	}
	return at + 1;
}
static void tenor_view(void)
{
	qd_lane_view *v = &vw.lane[0];
	v->starts++;
	for (int i = 0; i < 5; i++) {
		v->note[i] = i < T.now.n ? (uint8_t)motif_note(&T.now, i, T.role[T.now.role]) : 0;
		v->on[i] = i < T.now.n ? 1 : 2;
	}
}
void tenor_rolled(void)
{
	static const motif Z;
	T.now = T.first = Z;
	T.part = T.k = T.split = T.gap = T.heard = 0;
	T.wait = 1;
	T.last = T.lag = 0;
	T.age = 0;
	T.set = 0;
	for (int i = 0; i < 3; i++)
		T.back[i].at = 0;
	for (int l = 0; l < 3; l++)
		for (int s = 0; s < 16; s++) {
			vw.lane[l].note[s] = 0;
			vw.lane[l].on[s] = 2;
		}
}
static float quarter_ms(void) { return 4.0f * step_ms(); }
void tenor_step(uint32_t k_)
{
	uint32_t ph;
	const uint32_t k = part_at(0, &ph);
	(void)k_;                               /* (a remix cuts up the bar: not here) */
	if (k & 3u)
		return;
	const int pos = (int)(k >> 2 & 7u);
	int late = 0;
	for (int i = 0; i < 3; i++)
		if (T.back[i].at && --T.back[i].at == 0) {
			vw.lane[1].pos = (uint8_t)i;
			vw.lane[1].starts += i == 0;
			if (vw.lane[1].level >= 0.02f && may(0)) {
				sets();                 /* (the chord may have changed since) */
				T.back[i].note = vw.lane[1].note[i] = (uint8_t)near(T.set, T.back[i].note, 36, 60);
				const int ms = (int)((float)T.back[i].len * 1.35f * quarter_ms());
				says(T.back[i].note, (0.5f + 0.1f * T.arc) * vw.lane[1].level, ms);
				shown(1, T.back[i].note, 70, ms);
			}
		}
	T.age++;
	T.arc = arc(T.age) * (0.55f + 0.45f * fs[0]);
	if (--T.wait > 0 || fs[0] < 0.04f)
		return;
	sets();
	if (T.k >= T.now.n) {                   /* the next part */
		const int part = T.part;
		int next = 0;
		T.k = 0;
		if (part == 0) {
			motif_new(&T.first);
			T.now = T.first;
			T.part = 1;
			T.heard = 0;
			inside();
			late = (pick(4) - pos + 16) % 8;
			late -= late > 5 ? 4 : 0;
			next = 1;
		} else if (part == 1 && unit() < (T.arc > 0.6f ? 1.0f : T.arc < 0.35f ? 0.35f : 0.75f)) {
			late = again();
			T.part = 2;
			inside();
			next = 1;
		} else if (part < 3 && unit() < (T.arc > 0.6f ? 1.0f : T.arc < 0.35f ? 0.3f : 0.7f)) {
			T.split = T.gap = 0;
			next = answer();
			T.part = 3;
		}
		if (!next) {                    /* whole bars of nothing */
			const int bars = T.arc > 0.7f ? pick(2) : T.arc < 0.35f ? 2 + pick(3) : 1 + pick(2);
			const int rest = bars ? 8 * bars + (8 - pos) % 8 : (int)((float)(3 + pick(5)) * (1.3f - 0.6f * T.arc) + 0.5f), back = gives_back(pos);
			T.part = 0;
			T.now.n = 0;
			T.wait = back > rest ? back : rest;
			return;
		}
		if (T.part >= 2) {              /* each comes in on a bar, or a little after it */
			const int w = (8 - pos) % 8;
			const float r = unit();
			if (w && w + (r < 0.5f ? 0 : r < 0.8f ? 1 : 2) > late)
				late = w + (r < 0.5f ? 0 : r < 0.8f ? 1 : 2);
		}
		tenor_view();
		if (late > 0) {
			T.wait = late;
			return;
		}
	}
	if (T.gap && T.k == T.split && T.k) {
		T.wait = T.gap;
		T.gap = 0;
		return;
	}
	const int i = T.k, last = i == T.now.n - 1, d = T.now.len[i], m = motif_note(&T.now, i, T.part == 3 ? (uint16_t)(T.home | T.beauty) : T.role[T.now.role]);
	T.note = vw.lane[0].note[i] = (uint8_t)m;
	T.vel = (int)(127.0f * (0.60f + 0.15f * T.arc + (last ? 0.08f : 0.0f)) * (i == 0 && T.part == 1 ? 0.88f : 1.0f));
	T.ms = (int)((float)d * quarter_ms() * (last ? 1.24f : 0.95f));
	T.lag = 1 + (int)(40.0f * (0.25f + 0.75f * unit()));
	vw.lane[0].pos = (uint8_t)i;
	T.hist[T.heard & 3] = m;
	T.held[T.heard & 3] = d;
	T.heard++;
	T.last = m;
	T.k++;
	T.wait = d;
	box_heard(T.ms);
}
void tenor_tick(uint32_t inc)
{
	(void)inc;
	if (T.lag && --T.lag == 0 && vw.lane[0].level >= 0.02f)
		on(0, T.note, (int)((float)T.vel * (0.55f + 0.45f * vw.lane[0].level)), T.ms);
}
void tenor_patch(float *c)
{
	c[CP_TONE] = 0.40f + 0.15f * fs[0];
	c[CP_LENGTH] = 0.60f;
	c[CP_PAN] = 0.5f;
}

/* ---- at the slow end: the tenor, at its own pace, and the music box may follow a note of its ---- */
static motif Q;
static uint8_t q_at, q_k;
void off_ask(void)
{
	sets();
	T.arc = 0.5f;
	do motif_new(&Q); while (Q.n < 2);
	q_at = q_k = 0;
}
void off_beat(int t)                            /* sixteenth t of it */
{
	if (t != q_at || q_k >= Q.n)
		return;
	sets();
	const int last = q_k == Q.n - 1, d = Q.len[q_k], ms = (int)((float)(4 * d) * beat_ms() * (last ? 1.0f : 0.95f));
	lent(0, motif_note(&Q, q_k, T.role[Q.role]), last ? 88 : 80, ms);
	box_heard(ms);
	q_at = (uint8_t)(q_at + 4 * d);
	q_k++;
}
