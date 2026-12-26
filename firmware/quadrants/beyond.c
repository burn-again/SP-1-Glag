/* SPDX-License-Identifier: MIT
 * What only the page has (beyond.h).
 *
 * x8, the stop past x4. Nothing goes eight times as fast: the parts keep x1's pace, the drums go, and the rest is heard
 * through one of four things, a harbor its own:
 *   1 only the room: what the echo and the reverb give back, and the textures
 *   2 the last echo, frozen: half a chord or less of the parts and their echo, round and round until the chord changes
 *   3 a grain delay: pieces of the last two seconds, on the beat, some an octave up or down, some backwards
 *   4 the notes as clicks: one short, dark pulse for each, wider the lower the note, most of it into the echo
 *
 * The ducking to try: the arp and every pad give way to Quadrants' own kick; where there is none, to the beat.
 *
 * And a part alone, or any of them: the page renders a clip again, once for each stem. All of this but the last stage is
 * linear, so the stems add up to the clip. */
#include "qd_core.h"
#ifdef QD_DESCENTS
enum { ROOM_ = 1, FROZEN_, GRAINS_, CLICKS_, KINDS };
#define NO QD_NONE
struct beyond_ bey;
static uint8_t kind[QD_HARBORS] = {ROOM_, ROOM_, FROZEN_, ROOM_, CLICKS_, GRAINS_, GRAINS_, ROOM_, CLICKS_, CLICKS_, GRAINS_, CLICKS_, FROZEN_, FROZEN_, FROZEN_, GRAINS_};
static uint8_t duck_on, solo;
#define HALF 32768u                     /* at 12 kHz: 2.7 seconds */
#define SEAM 480u                       /* 40 ms */
#define FULL 12000.0f                   /* 1 in the memories */
#define GRAINS 14
#define PULSES 16
#define LEAST_IN 24                     /* a ms at 24 kHz */
static struct {
	float w[KINDS], x;              /* how much there is of each, and of any */
	float up[KINDS];                /* and how much louder this harbor has it */
	uint32_t step, id, since, dur, rng;
	/* the loop: 0 nothing yet, 1 being filled, 2 going round */
	uint8_t state, half, bad;
	uint32_t k0, len;               /* the sixteenth it began on, and how many it is */
	uint32_t noted, waited;         /* the last note's sixteenth; how many have been let go with none in them */
	uint32_t n, at, size;           /* samples in; where this ms goes; the loop's length, once it is known */
	struct { uint32_t size, pos; uint8_t half; } go;        /* and the one that goes round, or fades */
	float gate, gated, hold, wave;
	/* the grains' own */
	struct { uint8_t left; float wait, gap, back, rate, ms, g; } again;
	uint32_t wr, had;
	float low[2];
	float crowd, same;              /* the notes of the last second or so, and of this ms */
	/* the ducking */
	float env, to;
	uint32_t kicked;
} X;
static int16_t rec[2][2][2][HALF], mem[2][HALF];        /* (a Glag, a half, a side); (a Glag) */
static float work[2][HALF];
typedef struct { uint8_t on; int n, len; float at, inc, l, r; } grain;
static grain gr[2][GRAINS];
static struct { int n, len; float a, l, r; } pulse[PULSES];
static struct { float l, r, l0, r0, gl, gr, fb, in; } T[2];

static float dice(void)
{
	X.rng = X.rng * 1664525u + 1013904223u;
	return (float)(X.rng >> 8) * (1.0f / 16777216.0f);
}
static float to_(float x, float to, float most) { return x < to - most ? x + most : x > to + most ? x - most : to; }
static float sine(float t)              /* t in turns, 0..1 */
{
	const float x = 2.0f * t - 1.0f, a = x < 0.0f ? -x : x;
	return -4.0f * x * (1.0f - a);
}

/* ---- the calls ---- */
void qd_beyond(int h, int k)
{
	if ((unsigned)h < QD_HARBORS && k >= 1 && k < KINDS)
		kind[h] = (uint8_t)k;
}
int qd_beyond_at(int h) { return kind[h & 15]; }
void qd_duck(int on_) { duck_on = (uint8_t)(on_ != 0); }
void qd_solo(int parts) { solo = (uint8_t)(parts & 15); }
int beyond_ducks(void) { return duck_on; }
void beyond_init(void)
{
	X.x = X.gate = X.gated = X.hold = X.env = X.to = X.crowd = X.low[0] = X.low[1] = 0.0f;
	for (int i = 0; i < KINDS; i++)
		X.w[i] = 0.0f;
	X.state = 0;
	X.go.size = 0;
	X.step = X.id = X.since = X.dur = X.kicked = X.noted = X.waited = X.wr = X.had = 0;
	X.rng = 0x2545F491u;
	X.again.left = 0;
	for (int i = 0; i < GRAINS; i++)
		gr[0][i].on = gr[1][i].on = 0;
	for (int i = 0; i < PULSES; i++)
		pulse[i].n = pulse[i].len = 0;
	bey.busy = bey.moved = 0;
	bey.dip = bey.dipped = 1.0f;
	for (int q = 0; q < QD_QUADS; q++)
		bey.part[q] = bey.was[q] = 1.0f;
}

/* ---- how loud ---- */
/* how loud each of them is, and what a harbor adds, in dB: so that it is a little softer there than at x1 (host: x8's table) */
#define WET 1.0f
#define MORE 1.2f
#define LOOP 1.0f
#define PIECE 1.5f
#define CLICK 1.2f
static const int8_t TRIM[2][QD_HARBORS][KINDS - 1] = {           /* room, frozen, grains, clicks; side A, side B */
	{{1, -3, -2, -2}, {7, 2, 1, 3}, {4, -1, -2, 6}, {-2, -3, -1, 3}, {2, 0, 1, 6}, {3, 2, 2, 3}, {-2, -1, -1, -6}, {-2, 1, 1, -6},
	 {-3, 1, 1, 4}, {1, 1, 5, 3}, {-4, -1, 0, 6}, {1, 1, 5, 3}, {1, 4, 4, 0}, {-1, 1, 3, 2}, {3, 3, 1, 4}, {-2, 0, 2, 1}},
	{{0, -3, 0, 3}, {-6, -6, 0, -4}, {-3, -2, 0, 6}, {-6, -5, -1, 1}, {9, 5, 8, 0}, {12, 11, 12, -4}, {-2, 0, -1, -1}, {1, -5, 0, 5},
	 {2, -2, 0, -1}, {-3, -1, 0, 0}, {-2, -1, 0, -6}, {-2, 2, 4, -6}, {-1, 2, 3, -6}, {-1, 0, 0, -2}, {-3, -3, 0, -5}, {-1, 1, 1, -6}}};

/* ---- the ducking: the curve is Glag's pump's, and so is how deep (0.6 of it, and a little more the further) ---- */
void beyond_kick(int vel)
{
	if (!duck_on || fs[1] < 0.05f)
		return;
	X.kicked = vw.step;
	X.to = 0.5f + 0.5f * clamp01((float)vel * (1.0f / 100.0f));
}
static void duck(int step)
{
	const int here = duck_on && !side.on && !noir.on;
	if (!here && X.env < 0.001f) {
		X.env = X.to = 0.0f;
		bey.dip = 1.0f;
		return;
	}
	/* (no kick for two bars, or none that is heard: the beat) */
	if (here && step && (vw.step - 1u) % 4u == 0u && (fs[1] < 0.05f || X.x > 0.5f || vw.step - X.kicked > 32u))
		X.to = 1.0f;
	if (!here)
		X.to = 0.0f;
	const float p = 0.45f + 0.15f * vw.x[1] * vw.x[3];
	X.env = X.to > X.env ? X.env + (X.to - X.env) * 0.25f : X.to;
	X.to *= 1.0f - 6.9f / (3.0f * 0.375f * 4.0f * beat_ms() * (1.0f + p) * 1.25f);
	bey.dip = 1.0f - (0.6f * p + 0.37f * p * p * p) * X.env;
}

/* ---- the loop ---- */
/* as many sixteenths as fit twice into the chord, and once into the memory */
static uint32_t length(uint32_t k)
{
	const uint32_t dur = !side.on ? sea.next - k : X.dur ? X.dur : 16u;
	uint32_t n = 16u;
	while (n > 4u && (2u * n > dur || (float)n * beat_ms() > 2650.0f))
		n /= 2u;
	return 2u * n > dur ? 0u : n;
}
static void fill(uint32_t k)
{
	X.len = length(k);
	X.state = X.len != 0u;
	X.half ^= 1;
	X.k0 = k;
	X.n = X.size = X.bad = 0;
}
/* a harbor with few notes waits until there is one to catch (four bars, and it takes what there is). It asks for the notes and
 * not for the sound: a stem's loop is then the same piece of time as the others' */
static int caught(uint32_t k) { return k - X.noted <= X.len + 8u || ++X.waited > 64u / X.len; }
/* what was caught, made into a loop with no seam: its end runs on into its start, and so do its echoes. They are three
 * sixteenths apart and cross from side to side, each time darker, as Glag's tape has them */
static void freeze(int i)
{
	const int n = (int)X.size, d = (int)(X.size * 3u / X.len);
	int16_t *m[2] = {rec[i][X.half][0], rec[i][X.half][1]};
	for (int c = 0; c < 2; c++)
		for (int j = 0; j < (int)SEAM; j++) {
			const float f = (float)j * (1.0f / (float)SEAM);
			m[c][j] = (int16_t)((float)m[c][j] * f + (float)m[c][n + j] * (1.0f - f));
		}
	for (int j = 0; j < n; j++)
		work[0][j] = work[1][j] = 0.0f;
	float lp[2] = {0.0f, 0.0f};
	for (int pass = 0; pass < 3; pass++)
		for (int j = 0; j < n; j++) {
			const int b = j < d ? j - d + n : j - d;
			for (int c = 0; c < 2; c++) {
				lp[c] += 0.72f * ((float)m[c ^ 1][b] + 0.62f * work[c ^ 1][b] - lp[c]);
				work[c][j] = lp[c];
			}
		}
	for (int c = 0; c < 2; c++)
		for (int j = 0; j < n; j++) {
			const float y = 0.75f * work[c][j] + 0.45f * (float)m[c][j];
			m[c][j] = (int16_t)(y > 32767.0f ? 32767.0f : y < -32768.0f ? -32768.0f : y);
		}
}
static void loop(int step, int fresh)
{
	const uint32_t k = vw.step - 1u;
	const int here = X.w[FROZEN_] > 0.0f && vw.x8 && kind[chr.now & 15] == FROZEN_;
	if (X.bad || !here || !vw.playing)
		X.state = 0;
	else if (step) {
		if (X.w[FROZEN_] < 0.9f)
			;                       /* (the drums are still on their way out) */
		else if (fresh || (X.state == 0 && k % 4u == 0u) || (X.state == 2 && k - X.k0 >= 6u * X.len && k % 16u == 0u))
			fill(k);
		else if (X.state == 1 && !X.size && k - X.k0 >= X.len)
			X.size = X.n;
	}
	X.bad = 0;
	if (X.state == 1) {
		if (X.size && X.n >= X.size + SEAM && !caught(k))
			X.state = 0;
		else if (X.size && X.n >= X.size + SEAM) {
			freeze(0);
			if (ds.on)
				freeze(1);
			X.state = 2;
			X.waited = 0;
			X.go.half = X.half;
			X.go.size = X.size;
			X.go.pos = X.n - X.size;
			X.gate = 0.0f;
		} else if (X.n + 12u > HALF)
			X.state = 0;
		X.at = X.n;
		X.n += 12u;
	}
	if (X.go.size)
		X.go.pos = (X.go.pos + 12u) % X.go.size;
	X.gated = X.gate;
	/* in in 60 ms; out as the chord goes, in 30, before its memory is written again */
	X.gate = X.state == 2 ? to_(X.gate, 1.0f, 1.0f / 60.0f) : to_(X.gate, 0.0f, vw.playing ? 1.0f / 30.0f : 1.0f / 1200.0f);
	X.hold = to_(X.hold, X.state == 2 ? 1.0f : 0.0f, 1.0f / 60.0f);
	X.wave += 1.0f / (24000.0f);
	X.wave -= X.wave >= 1.0f ? 1.0f : 0.0f;
}

/* ---- the grains ---- */
static void spawn(float back, float rate, float ms, float g)
{
	const float side_ = 0.15f + 0.7f * dice(), spray = 24.0f * dice() * 12.0f;
	for (int i = 0; i < 2; i++)
		for (int j = 0; j < GRAINS; j++)
			if (!gr[i][j].on) {
				const float start = (float)((X.wr & (HALF - 1u)) + 2u * HALF - (uint32_t)(back * 12.0f + spray));       /* (whole: so every step is exact) */
				gr[i][j] = (grain){1, 0, (int)(ms * 12.0f), start, rate, g * (1.0f - side_), g * side_};
				break;
			}
}
static void pieces(int step)
{
	if (X.w[GRAINS_] <= 0.0f || !vw.playing) {
		X.again.left = 0;
		return;
	}
	const float b = beat_ms();
	if (X.again.left && (X.again.wait -= 1.0f) <= 0.0f) {
		X.again.left--;
		X.again.wait += X.again.gap;
		X.again.back += X.again.gap;    /* (the same piece) */
		X.again.g *= 0.85f;
		spawn(X.again.back, X.again.rate, X.again.ms, X.again.g);
	}
	if (!step || dice() > ((vw.step - 1u) % 2u ? 0.45f : 0.9f))
		return;
	static const uint8_t BACK[8] = {3, 4, 4, 6, 6, 8, 8, 3};
	const float u = dice(), rate = u < 0.52f ? 1.0f : u < 0.74f ? 0.5f : u < 0.86f ? 2.0f : -1.0f;
	float back = (float)BACK[(int)(8.0f * dice())] * b, ms = (1.2f + 1.8f * dice()) * b;
	while (back > 2300.0f)
		back *= 0.5f;
	ms = ms > 0.9f * back ? 0.9f * back : ms;
	if (rate < 0.0f && back + ms > 2600.0f)
		ms = 2600.0f - back;
	if (12.0f * (rate < 0.0f ? back + ms : back) > (float)X.had)
		return;
	spawn(back, rate, ms, rate == 2.0f ? 0.7f : 1.0f);
	if (rate == 1.0f && dice() < 0.22f) {   /* and it comes back at once, two or three times */
		X.again.left = (uint8_t)(2 + (dice() < 0.5f));
		X.again.gap = X.again.wait = 0.5f * b;
		X.again.back = back;
		X.again.rate = rate;
		X.again.ms = 0.8f * b;
		X.again.g = 0.8f;
	}
}

/* ---- the clicks ---- */
void beyond_note(int part, int note, int vel)
{
	if (part == 1)
		return;
	X.noted = vw.step - 1u;
	if (X.w[CLICKS_] <= 0.0f)
		return;
	const float hz = 440.0f * exp2_((float)(note - 69) * (1.0f / 12.0f)), side_ = 0.3f + 0.4f * dice();
	int len = (int)(12000.0f / hz), j = 0;
	len = len < 28 ? 28 : len > 132 ? 132 : len;    /* 1.2 to 5.5 ms */
	for (int i = 1; i < PULSES; i++)
		if (pulse[i].len - pulse[i].n < pulse[j].len - pulse[j].n)
			j = i;
	pulse[j].n = 0;
	pulse[j].len = len;
	X.crowd += 1.0f;                        /* (the more of them, the softer each: and so in a chord) */
	X.same += 1.0f;
	pulse[j].a = clamp01((float)vel * (1.0f / 100.0f)) * bey.part[part] / (X.same * (1.0f + 0.20f * X.crowd));
	pulse[j].l = 1.0f - side_;
	pulse[j].r = side_;
}

/* ---- each ms ---- */
void beyond_ms(int sound)
{
	const int step = vw.playing && vw.step != X.step, want = vw.x8 && !noir.on ? kind[chr.now & 15] : 0;
	int fresh = 0;
	X.step = vw.step;
	if (step) {
		const uint32_t id = vw.key + 16u * vw.prog + 4096u * vw.chord + (ds.on ? 1048576u * (1u + ds.chord) + 131u * ds.key : 0u);
		if (id != X.id) {
			X.id = id;
			X.dur = vw.step - X.since;
			X.since = vw.step;
			fresh = 1;
		}
	}
	const float most = 1.0f / (4.0f * beat_ms());   /* over a beat */
	float x = 0.0f;
	for (int i = 1; i < KINDS; i++)
		x += X.w[i] = to_(X.w[i], i == want ? 1.0f : 0.0f, most);
	X.x = x > 1.0f ? 1.0f : x;
	for (int i = 1; i < KINDS && x > 0.0f; i++)     /* (over half a second from harbor to harbor) */
		X.up[i] += (exp2_((1.0f / 6.0206f) * (float)TRIM[vw.side != 0][chr.now & 15][i - 1]) - X.up[i]) * (bey.busy ? 0.004f : 1.0f);
	bey.busy = X.x > 0.0f;
	bey.dipped = bey.dip;
	duck(step);
	bey.moved = bey.dip != bey.dipped;
	for (int q = 0; q < QD_QUADS; q++) {
		bey.was[q] = bey.part[q];
		bey.part[q] = (solo && !(solo >> q & 1) ? 0.0f : 1.0f) * (q == 1 ? 1.0f - X.x : 1.0f);
		bey.moved |= bey.part[q] != bey.was[q];
	}
	if (!bey.busy) {
		X.state = 0;
		X.gate = X.gated = X.hold = 0.0f;
		X.go.size = 0;
		X.had = X.again.left = 0;
		X.crowd = X.low[0] = X.low[1] = 0.0f;
		return;
	}
	X.bad |= !sound;
	X.crowd *= 0.999f;
	X.same = 0.0f;
	loop(step, fresh);
	if (sound) {
		pieces(step);
		X.had += X.had < HALF ? 12u : 0u;
		X.wr += 12u;
		for (uint32_t j = 0; j < 12u && !ds.on; j++) {  /* (nobody plays there: silence) */
			mem[1][(X.wr - 12u + j) & (HALF - 1u)] = 0;
			if (X.state == 1 && X.at + 12u <= HALF)
				rec[1][X.half][0][X.at + j] = rec[1][X.half][1][X.at + j] = 0;
		}
	}
}

/* ---- into the mix ---- */
void beyond_via(void (*f)(float *, float *, float *, float *), int part, float *hl, float *hr, float *e, float *v)
{
	const float a = bey.was[part] * (part == 3 ? bey.dipped : 1.0f), b = bey.part[part] * (part == 3 ? bey.dip : 1.0f);
	if (a == 1.0f && b == 1.0f) {
		f(hl, hr, e, v);
		return;
	}
	float t[4][LEAST_IN] = {{0}}, *to[4] = {hl, hr, e, v};
	f(t[0], t[1], t[2], t[3]);
	for (int i = 0; i < LEAST_IN; i++) {
		const float g = a + (b - a) * (float)(i + 1) * (1.0f / (float)LEAST_IN);
		for (int c = 0; c < 4; c++)
			to[c][i] += g * t[c][i];
	}
}
static int16_t keep(float x)
{
	x *= FULL;
	return (int16_t)(x > 32767.0f ? 32767.0f : x < -32768.0f ? -32768.0f : x);
}
static float at_(const int16_t *m, float x, uint32_t size)              /* a loop of so many samples */
{
	const uint32_t i = (uint32_t)x;
	const uint32_t a = i % size, b = a + 1u == size ? 0u : a + 1u;
	return ((float)m[a] + ((float)m[b] - (float)m[a]) * (x - (float)i)) * (1.0f / FULL);
}
void beyond_mix(int i, const float d[4][24], float *hl, float *hr, float *e, float *v)
{
	const float room = X.w[ROOM_], fro = X.w[FROZEN_], gra = X.w[GRAINS_], cli = X.w[CLICKS_], *up = X.up;
	const float dry = 1.0f - X.x, tex = 1.0f - (X.x - room), open = 1.0f - X.hold;
	const float send = dry + WET * up[ROOM_] * room + 0.9f * fro * open + 0.15f * gra, more = MORE * up[ROOM_] * room + 0.5f * fro * open;
	float l12[12], r12[12], gl[12], gr_[12];
	for (int j = 0; j < 12; j++) {          /* all but the drums, at 12 kHz */
		l12[j] = 0.5f * (hl[2 * j] + hl[2 * j + 1]);
		r12[j] = 0.5f * (hr[2 * j] + hr[2 * j + 1]);
		gl[j] = gr_[j] = 0.0f;
	}
	if (X.state == 1 && X.at + 12u <= HALF)
		for (int j = 0; j < 12; j++) {
			rec[i][X.half][0][X.at + (uint32_t)j] = keep(l12[j]);
			rec[i][X.half][1][X.at + (uint32_t)j] = keep(r12[j]);
		}
	/* the textures stay as they are where only the room is left; elsewhere they are part of what is caught */
	for (int j = 0; j < 24; j++) {
		const float m = 0.5f * (d[0][j] + d[1][j]);
		hl[j] = dry * d[0][j] + tex * (hl[j] - d[0][j]);
		hr[j] = dry * d[1][j] + tex * (hr[j] - d[1][j]);
		e[j] = send * e[j] + 0.5f * fro * open * m;
		v[j] = send * v[j] + more * m;
	}
	const float dg = (X.gate - X.gated) * (1.0f / 12.0f), level = drama.dry;
	float g = X.gated;
	const int looped = fro > 0.0f && X.go.size && (X.gate > 0.0f || X.gated > 0.0f);
	const int16_t *ml = rec[i][X.go.half][0], *mr = rec[i][X.go.half][1];
	const float drift = 9.0f * sine(X.wave), k = 0.42f + 0.20f * sine(X.wave * 3.0f - (float)(int)(X.wave * 3.0f));
	if (gra > 0.0f) {
		for (int j = 0; j < 12; j++) {
			T[i].in += 0.75f * (0.5f * (l12[j] + r12[j]) + 0.42f * T[i].fb - T[i].in);
			mem[i][(X.wr - 12u + (uint32_t)j) & (HALF - 1u)] = keep(T[i].in);
		}
		for (int n = 0; n < GRAINS; n++) {
			grain *p = &gr[i][n];
			for (int j = 0; j < 12 && p->on; j++) {
				const float u = (float)p->n / (float)p->len, a = u < 0.2f ? 5.0f * u : u > 0.6f ? 2.5f * (1.0f - u) : 1.0f;
				const float y = a * a * (3.0f - 2.0f * a) * at_(mem[i], p->at, HALF);
				gl[j] += p->l * y;
				gr_[j] += p->r * y;
				p->at += p->inc;
				p->on = ++p->n < p->len;
			}
		}
	}
	for (int j = 0; j < 12; j++) {
		float a = 0.0f, b = 0.0f;
		if (looped) {
			const float at = (float)(X.go.pos + X.go.size) + (float)j;
			a = g * at_(ml, at + drift, X.go.size);
			b = g * at_(mr, at - drift, X.go.size);
			g += dg;
		}
		T[i].l += k * (a - T[i].l);
		T[i].r += k * (b - T[i].r);
		T[i].gl += 0.62f * (gl[j] - T[i].gl);
		T[i].gr += 0.62f * (gr_[j] - T[i].gr);
		T[i].fb = T[i].gl + T[i].gr;
		const float yl = level * (LOOP * up[FROZEN_] * fro * T[i].l + PIECE * up[GRAINS_] * gra * T[i].gl), yr = level * (LOOP * up[FROZEN_] * fro * T[i].r + PIECE * up[GRAINS_] * gra * T[i].gr);
		const float grains = level * PIECE * up[GRAINS_] * gra * T[i].fb;
		hl[2 * j] += 0.5f * (T[i].l0 + yl);
		hl[2 * j + 1] += yl;
		hr[2 * j] += 0.5f * (T[i].r0 + yr);
		hr[2 * j + 1] += yr;
		T[i].l0 = yl;
		T[i].r0 = yr;
		v[2 * j] += 0.8f * (yl + yr);
		e[2 * j] += 0.5f * grains;
	}
	if (cli > 0.0f && i == (ds.on != 0)) {
		float p[2][24] = {{0}};
		for (int n = 0; n < PULSES; n++)
			for (int j = 0; j < 24 && pulse[n].n < pulse[n].len; j++) {
				const float u = (float)pulse[n].n++ / (float)pulse[n].len, y = 4.0f * u * (1.0f - u), a = pulse[n].a * y * y;
				p[0][j] += pulse[n].l * a;
				p[1][j] += pulse[n].r * a;
			}
		for (int j = 0; j < 24; j++) {
			float c[2];
			for (int k_ = 0; k_ < 2; k_++) {        /* (all of them push one way: nothing under 50 Hz stays) */
				X.low[k_] += 0.013f * (p[k_][j] - X.low[k_]);
				c[k_] = CLICK * up[CLICKS_] * cli * level * (p[k_][j] - X.low[k_]);
			}
			hl[j] += 0.55f * c[0];
			hr[j] += 0.55f * c[1];
			e[j] += 3.2f * (c[0] + c[1]);
			v[j] += 2.2f * (c[0] + c[1]);
		}
	}
}
#endif
