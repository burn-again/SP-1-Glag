/* SPDX-License-Identifier: MIT
 * Glues: what holds the sound together while one piece turns into another (app/src/hb.c says which, when and how much). They play with the last second and a
 * bit of everything that is dry, kept at 12 kHz in the memory of the Crumbs kit, which has no use for it unless it is in the piece itself: gu_room() says so.
 * Octaves are the only other pitches, so whatever they do stays in key. */
enum { GU_FREEZE, GU_HAZE, GU_GRAINS, GU_SLICE, GU_REMIX, GU_BACK, GU_BITS, GU_N };
#define GU_SC 14000.0f
#define GU_ROLL _Pragma("GCC unroll 1")
typedef struct { u32 pos; int32_t st; int n, len; float amp, up; uint8_t flat; } gu_grain;
static gu_grain gg_[4];
static struct {
	int8_t kind, ask;               /* what it does, and what it should do next: it changes only while nothing is heard of it */
	uint8_t ready, half, hold, cyc, sl, gate, skip;
	float to, g, gto, gg, wet, dry, lp, hp, y, hy, e0, e1, eh;
	u32 wp, rs, mark;
	int fill, next, held, ew, step, due, n16, busy;
} gu = {.kind = -1, .ask = -1, .dry = 1, .due = -1};
static float gu_r(void) { gu.rs = gu.rs * 1664525u + 1013904223u; return (float)(gu.rs >> 8) * (1.0f / 16777216.0f); }
/* 0: the Crumbs kit has the memory */
int cx_glue_room(void) { return G.mod[HIT] != 3; }
int cx_glue_idle(void) { return gu.g <= 0 && gu.wet <= 0.001f; }
/* every 50 ms: the kind (-1 none), how much of it, and how much of the gaps, 0 to 1 */
void cx_glue(int kind, float g, float gaps) { gu.ask = (int8_t)kind; gu.to = kind == gu.kind ? g : 0; gu.gto = gaps; }
__attribute__((noinline)) static void gu_put(u32 from, float speed, int len, float amp, int flat, float up)      /* from: where in the memory; len: samples at 12 kHz */
{
	int k = -1;
	for (int i = 0; i < 4; i++)
		if (gg_[i].n >= gg_[i].len)
			k = i;
	if (k < 0 || len < 64)
		return;
	gg_[k] = (gu_grain){(from & (CB - 1)) << 18, (int32_t)(speed * 262144.0f), 0, len, amp * (1.0f / GU_SC), up, (uint8_t)flat};
}
/* each sixteenth, as the sequencer comes to it: in wait ms */
static void gu_step(int n, int wait) { gu.step = n; gu.due = wait; }
__attribute__((noinline)) static void gu_beat(void)
{
	const int s = (int)(12 * tick_s() * 12000.0f), n = gu.step;
	if (!(n & 7))
		gu.gate = (uint8_t)(0xFFu & ~((1u << (1 + (int)(gu_r() * 6.99f))) | (gu_r() < 0.7f ? 1u << (3 + (int)(gu_r() * 4.99f)) : 0) | (gu_r() < 0.5f ? 3u << (2 * (1 + (int)(gu_r() * 2.99f))) : 0)));
	if (gu.kind < GU_SLICE || gu.kind > GU_BACK || gu.g <= 0.02f)
		return;
	if (gu.kind == GU_SLICE) {              /* the first bit of every two beats, round and round */
		static const uint8_t L[6] = {4, 2, 3, 1, 2, 3};
		int c = 8;
		while (c * s > CB - 1500 && c > 1)
			c >>= 1;
		const int k = n & (c - 1);
		if (!k) {
			gu.mark = gu.wp;
			gu.sl = L[(int)(gu_r() * 5.99f)];
			while (gu.sl > c / 2 && gu.sl > 1)
				gu.sl >>= 1;
			gu.skip = gu_r() < 0.25f || c < 2;
		}
		if (!gu.skip && gu.sl && k >= gu.sl && (k - gu.sl) % gu.sl == 0) {
			const int w = gu.sl < c - k ? gu.sl : c - k;
			gu_put(gu.mark, 1, w * s, 1, 1, 0);
			gu.busy = w * s;
		}
	} else if (gu.kind == GU_REMIX) {       /* eighths from a little while ago */
		if (!(n & 1) && gu_r() < 0.62f) {
			int j = 1 + (int)(gu_r() * 3.99f);
			while (j > 1 && (j + 1) * 2 * s > CB - 1500)
				j--;
			if ((j + 1) * 2 * s < CB - 200 && gu.fill > j * 2 * s) {
				gu_put(gu.wp - (u32)(j * 2 * s), 1, 2 * s, 1, 1, 0);
				gu.busy = 2 * s;
			}
		}
	} else if (!(n & 3) && gu_r() < 0.65f) { /* a beat, backwards */
		int w = 4 * s;
		while (w > CB / 2 - 400)
			w >>= 1;
		if (gu.fill > w) {
			gu_put(gu.wp - 2, -1, w, 1.25f, 1, 0.75f);
			gu.busy = w;
		}
	}
}
__attribute__((noinline)) static void gu_new(void)
{
	gu.kind = gu.ask;
	gu.fill = gu.ready = gu.held = gu.busy = gu.next = gu.ew = 0;
	gu.wp = gu.half = gu.hold = 0;
	gu.eh = 0;
	GU_ROLL for (int i = 0; i < 4; i++)
		gg_[i].n = gg_[i].len = 0;
	if (!gu.rs)
		gu.rs = 77;
}
__attribute__((noinline)) static void gu_more(int k)           /* the ones that go on by themselves: one more grain */
{
	const float r = gu_r(), q = gu_r();
	if (k == GU_FREEZE && gu.ready) {
		const int low = r < 0.22f, len = 4000 + (int)(900 * q), cover = low ? len / 2 : len;
		gu_put((u32)gu.half * (CB / 2) + 20 + (u32)(gu_r() * (float)(CB / 2 - 60 - cover)), low ? 0.5f : 1, len, 1, 0, 0);
		gu.next = 165;
	} else if (k == GU_HAZE && gu.fill > 4000) {
		gu_put(gu.wp - 200u - (u32)(r * (float)(gu.fill < 7000 ? 2000 : 5000)), 0.5f, 7200, 1, 0, 0);
		gu.next = 225;
	} else if (k == GU_GRAINS && gu.fill > 5000) {
		const int len = 500 + (int)(1900 * q * q);
		const float sp_ = r < 0.5f ? 1 : r < 0.8f ? 0.5f : 2;
		if (gu_r() < 0.7f)
			gu_put(gu.wp - (u32)(len + 100) - (u32)(gu_r() * (float)((gu.fill < 11000 ? gu.fill : 11000) - 3000)), sp_, len, sp_ > 1 ? 0.5f : 1.1f, 0, 0);
		gu.next = (int)(6 * tick_s() * 1000);
	}
}
HOT static void gu_play(float *y)        /* (the busiest of it, and the only part in the fast memory: the rest of that is taken) */
{
	GU_ROLL for (int j = 0; j < 4; j++) {
		gu_grain *q = &gg_[j];
		if (q->n >= q->len)
			continue;
		u32 pos = q->pos;
		int n = q->n;
		const int len = q->len;
		const float inv = 1.0f / (float)len, amp = q->amp;
		GU_ROLL for (int i = 0; i < 12 && n < len; i++, n++) {
			const u32 a = pos >> 18;
			const float f = (float)(pos & 0x3ffffu) * (1.0f / 262144.0f), s0 = cap[a], x = s0 + ((float)cap[(a + 1) & (CB - 1)] - s0) * f, t = (float)n * inv;
			float w;
			if (q->flat) {
				const int d = n < len - n ? n : len - n;
				w = d < 60 ? (float)d * (1.0f / 60) : 1;
				w *= 1 - q->up + q->up * t;
			} else
				w = 4 * t * (1 - t);
			y[i] += x * w * amp;
			pos += (u32)q->st;
		}
		q->pos = pos;
		q->n = n;
	}
}
static void gu_ms(float *hl, float *hr, float *e, float *v, int mono)
{
	static const float WET[GU_N] = {0.72f, 0.80f, 0.95f, 0.95f, 0.95f, 0.95f, 0.85f}, DRY[GU_N] = {0.30f, 0.42f, 0.50f, 0.10f, 0.10f, 0.25f, 0.30f};
	const int room = G.mod[HIT] != 3;
	if (gu.kind != gu.ask && gu.g <= 0 && gu.wet <= 0.001f)         /* (nobody hears it) */
		gu_new();
	if (gu.due >= 0 && gu.due-- == 0)
		gu_beat();
	gu.gg += cl(gu.gto - gu.gg, -0.002f, 0.002f);
	if ((gu.kind < 0 || !room) && gu.gg <= 0 && gu.dry > 0.999f && gu.wet <= 0.001f) {
		gu.dry = 1;
		gu.g = gu.wet = 0;
		return;
	}
	const int k = gu.kind;
	gu.g = k < 0 || !room ? 0 : gu.g + cl(gu.to - gu.g, -0.002f, 0.002f);
	float in[12], y[12] = {0};
	if (k >= 0 && room) {
		/* in: darker, and without the bass, which would only pile up */
		float lp = gu.lp, hp = gu.hp, en = 0;
		for (int i = 0; i < 12; i++) {
			const float x = mono ? (hl[2 * i] + hl[2 * i + 1]) * 0.5f : (hl[2 * i] + hl[2 * i + 1] + hr[2 * i] + hr[2 * i + 1]) * 0.5f;
			lp += (x - lp) * 0.72f;
			hp += (lp - hp) * 0.055f;
			in[i] = lp - hp;
			en += in[i] * in[i];
		}
		gu.lp = lp;
		gu.hp = hp;
		if (k == GU_BITS) {             /* held for a few samples, and the low bits gone. The louder, the coarser */
			gu.eh += (en * (1.0f / 12) - gu.eh) * 0.02f;
			const float up = 0.16f / (0.02f + gu.eh), a = up > 60 ? 60 : up < 8 ? 8 : up, b = 1 / a;
			const int h = 1 + (gu.step >> 2 & 3);
			float z = gu.hy;
			for (int i = 0; i < 12; i++) {
				if (++gu.ew >= h) {
					gu.ew = 0;
					z = (float)(int)(in[i] * a + (in[i] < 0 ? -0.5f : 0.5f)) * b;
				}
				gu.y += (z - gu.y) * 0.45f;
				y[i] = gu.y;
			}
			gu.hy = z;
		} else {
			if (gu.hold)
				gu.hold = (uint8_t)(--gu.held > 0);
			else {
				u32 w = gu.wp;
				for (int i = 0; i < 12; i++)
					cap[w++ & (CB - 1)] = (int16_t)(cl(in[i] * GU_SC, -32000, 32000));
				if (gu.fill < CB)
					gu.fill += 12;
				if (k == GU_FREEZE) {   /* half the memory is heard while the other listens */
					gu.e1 += en;
					if ((w & (CB / 2 - 1)) < 12) {
						gu.e0 += (gu.e1 - gu.e0) * 0.3f;
						if (gu.e1 > 0.35f * gu.e0 || !gu.ready) {
							gu.ready = 1;
							gu.half = (uint8_t)((w - 12) >> 13 & 1);
							if (gu.to > 0)
								gu.hold = 1, gu.held = 1300;
						} else
							w = (w - CB / 2) & (CB - 1);    /* (too quiet: once more) */
						gu.e1 = 0;
					}
				}
				gu.wp = w & (CB - 1);
			}
			if (k <= GU_GRAINS && gu.g > 0 && --gu.next <= 0)
				gu_more(k);
			gu_play(y);
			if (gu.busy > 0)
				gu.busy -= 12;
		}
	}
	/* how much of each: the dry part goes back only where something takes its place */
	const int on = k < 0 || !room ? 0 : k == GU_FREEZE ? gu.ready : k == GU_HAZE ? gu.fill > 6000 : k == GU_GRAINS ? gu.fill > 6000 : k == GU_BITS ? 1 : gu.busy > 0;
	const float w1 = k < 0 ? 0 : gu.g * WET[k], shut = gu.gg > 0.01f && !(gu.gate >> (gu.step & 7) & 1) ? 1 - gu.gg : 1;
	const float d1 = (on ? 1 - gu.g * (1 - DRY[k]) : 1) * shut, d0 = gu.dry, w0 = gu.wet, fast = k >= GU_SLICE || gu.gg > 0 ? 0.25f : 0.02f;
	gu.dry = d0 + (d1 - d0) * fast;
	gu.wet = w0 + (w1 - w0) * 0.25f;
	if (w1 <= 0 && gu.wet < 0.001f)
		gu.wet = 0;
	if (d1 >= 1 && gu.dry > 0.9995f)
		gu.dry = 1;
	static float last;
	float d = d0, w = w0, p = last;
	const float dd = (gu.dry - d0) * (1.0f / 24), dw = (gu.wet - w0) * (1.0f / 12);
	for (int i = 0; i < 12; i++) {
		w += dw;
		const float q = y[i] * w, m = (p + q) * 0.5f;
		p = q;
		d += dd;
		hl[2 * i] *= d;
		if (!mono)
			hr[2 * i] *= d;
		d += dd;
		hl[2 * i + 1] *= d;
		if (!mono) {
			hr[2 * i + 1] *= d;
			hl[2 * i] += m * 0.5f, hr[2 * i] += m * 0.5f, hl[2 * i + 1] += q * 0.5f, hr[2 * i + 1] += q * 0.5f;
		} else
			hl[2 * i] += m, hl[2 * i + 1] += q;
		const float s = q * 0.22f;
		e[2 * i] += s, e[2 * i + 1] += s, v[2 * i] += s, v[2 * i + 1] += s;
	}
	last = p;
}
