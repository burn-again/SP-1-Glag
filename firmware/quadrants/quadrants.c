/* SPDX-License-Identifier: MIT
 * Quadrants, the core: the clock, the chords, each line's slow wave, notes on and off, and
 * Glag's patch. What a preset plays is in its part's file (arps.c, percs.c, texs.c), and which
 * presets, keys and tempo in harbor.c. */
#include "qd_core.h"

void (*qd_note_hook)(int lane, int note, int vel, uint32_t ms) = 0;

#define FLAT "\xe2\x99\xad"
#define SHARP "\xe2\x99\xaf"
/* (the first four are what a roll draws from, outside the sea: their order is the seeds') */
const chord_def PROG[QD_PROGS][4] = {
	{{{0, 2, 3, 7, 10}, 0, "i9"}, {{0, 3, 7, 8, 10}, 8, FLAT "VImaj9"}, {{2, 3, 5, 7, 10}, 3, FLAT "IIImaj9"}, {{0, 3, 5, 8, 10}, 10, FLAT "VII11"}},          /* aeolian */
	{{{0, 2, 4, 7, 11}, 0, "Imaj9"}, {{2, 4, 7, 9, 11}, 4, "iii11"}, {{0, 4, 7, 9, 11}, 9, "vi9"}, {{0, 4, 5, 7, 9}, 5, "IVmaj9"}},                           /* ionian */
	{{{0, 3, 5, 7, 10}, 0, "i11"}, {{0, 3, 5, 7, 9}, 5, "IV9"}, {{0, 2, 3, 7, 10}, 0, "i9"}, {{0, 2, 5, 9, 10}, 10, FLAT "VIImaj9"}},                         /* vamp */
	{{{0, 2, 3, 7, 11}, 0, "i(maj9)"}, {{0, 3, 5, 7, 8}, 5, "iv9"}, {{0, 2, 3, 7, 8}, 8, FLAT "VImaj7" SHARP "11"}, {{0, 2, 5, 7, 8}, 7, "V7sus" FLAT "9"}},  /* harmonic */
	{{{0, 3, 5, 7, 10}, 0, "i11"}, {{0, 1, 3, 5, 8}, 1, FLAT "IImaj9"}, {{0, 3, 5, 7, 10}, 0, "i11"}, {{0, 1, 5, 8, 10}, 10, FLAT "vii9"}},                   /* phrygian */
	{{{0, 4, 6, 7, 11}, 0, "Imaj7" SHARP "11"}, {{2, 4, 6, 9, 11}, 2, "II6/9"}, {{2, 4, 7, 9, 11}, 4, "iii11"}, {{0, 4, 7, 9, 11}, 9, "vi9"}},                /* lydian */
	{{{0, 2, 3, 7, 10}, 0, "i9"}, {{3, 6, 8, 10, 11}, 8, FLAT "vi9"}, {{0, 3, 5, 7, 8}, 5, "iv9"}, {{0, 2, 5, 7, 10}, 7, "v11"}},                             /* doom */
	{{{0, 3, 5, 7, 10}, 0, "i11"}, {{0, 3, 5, 7, 10}, 0, "i11"}, {{0, 3, 5, 7, 10}, 5, "IV9sus"}, {{0, 3, 5, 7, 10}, 5, "IV9sus"}},                           /* dub */
	{{{0, 2, 3, 7, 10}, 0, "i9"}, {{0, 2, 3, 7, 10}, 0, "i9"}, {{0, 3, 7, 8, 10}, 8, FLAT "VImaj9"}, {{0, 2, 5, 7, 10}, 7, "v11"}},                           /* dark dub */
	{{{0, 2, 3, 7, 10}, 0, "i9"}, {{2, 3, 5, 7, 10}, 3, FLAT "IIImaj9"}, {{0, 3, 5, 8, 10}, 10, FLAT "VII11"}, {{0, 3, 5, 7, 8}, 5, "iv9"}},                  /* berlin */
	{{{0, 4, 5, 7, 9}, 5, "IVmaj9"}, {{2, 5, 7, 9, 11}, 7, "V9"}, {{2, 4, 7, 9, 11}, 4, "iii11"}, {{0, 4, 7, 9, 11}, 9, "vi9"}},                              /* royal road */
	{{{2, 4, 7, 9, 11}, 4, "iii11"}, {{0, 4, 7, 9, 11}, 9, "vi9"}, {{0, 2, 4, 5, 9}, 2, "ii9"}, {{0, 2, 5, 7, 9}, 7, "V9sus"}},                               /* the fall */
};

loop_t lp[QD_ALL];
qd_view vw;
float fader[QD_QUADS], fs[QD_QUADS], gain[QD_QUADS];
uint32_t clock_ph, tick;
static uint32_t whole;                  /* the clock's speed outside the sea */
static uint32_t rng[QD_QUADS], now_ms, last_hit;
static uint8_t qn;                      /* the quadrant at work: whose dice */
static uint8_t start_now, wait_ms;
static uint8_t hush[QD_QUADS];          /* ms until a part may start notes: its new voice is still coming in */
static uint8_t rest_[QD_QUADS];         /* it sits this sixteenth out: the next is its first */
static uint8_t tex_wait;                /* ms to the textures' step: 5 after the others', in a block of its own */
static uint8_t moved = 1;               /* new lines: how far in each is, worked out again */
gl_patch pt;
static const preset_def *const QUAD[QD_QUADS] = {ARP, PERC, TEX, PAD};
static const uint8_t COUNT[QD_QUADS] = {4, 4, 4, 1};
static const preset_def *ps[QD_QUADS] = {ARP, PERC, TEX, PAD};
int qd_presets(int q) { return COUNT[q & 3]; }
const lane_def *ld(int l) { return &ps[l / QD_LANES]->lane[l % QD_LANES]; }

static uint32_t r32(void)
{
	uint32_t x = rng[qn];
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	return rng[qn] = x;
}
float rf(void) { return (float)(r32() >> 8) * (1.0f / 16777216.0f); }
int ri(int n) { return (int)((r32() >> 8) % (uint32_t)n); }
float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
float ramp01(float x, float a, float b) { return b <= a ? (x >= a ? 1.0f : 0.0f) : clamp01((x - a) / (b - a)); }
/* a sine for 2^32 a turn, as 0..1 (two parabolas: within 6 % of the sine, the same everywhere) */
static float wave(uint32_t p)
{
	const float x = (float)(int32_t)p * (1.0f / 2147483648.0f), a = x < 0.0f ? -x : x;
	return 0.5f + 2.0f * x * (1.0f - a);
}
/* 2^x, to 1 part in 5 million */
float exp2_(float x)
{
	const int n = (int)(x < 0.0f ? x - 1.0f : x);
	const float f = x - (float)n;
	union { uint32_t u; float f; } e;
	e.u = (uint32_t)(n + 127) << 23;
	return e.f * (1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * (0.0013334f + f * 0.0001540f))))));
}

/* ---- notes on the chord ---- */
static int above(int base, int pc) { return base + (((pc - base) % 12) + 12) % 12; }
/* the chord's five tones from the base up, in order, and its root below them */
static void tones(int base, int n[5], int *root)
{
	const chord_def *c = &PROG[vw.prog][vw.chord];
	*root = above(base - 7, vw.key + c->root);
	for (int i = 0; i < 5; i++) {
		int x = above(base, vw.key + c->pc[i]), j = i;
		for (; j > 0 && n[j - 1] > x; j--)
			n[j] = n[j - 1];
		n[j] = x;
	}
}
int tone_note(int base, int t)
{
	int n[5], root;
	tones(base, n, &root);
	return t == ROOT ? root : n[t % 5] + 12 * (t / 5);
}
int in_chord(int note)
{
	const chord_def *c = &PROG[vw.prog][vw.chord];
	for (int i = 0; i < 5; i++)
		if ((note + 120 - vw.key - c->pc[i]) % 12 == 0)
			return 1;
	return 0;
}
/* every step of every line, on a new chord (the tones put in order once a line, not once a step) */
void notes_now(void)
{
	for (int l = 0; l < QD_ALL; l++) {
		int n[5], root;
		if (l >= 9 || !ld(l)->base)
			continue;
		tones(ld(l)->base, n, &root);
		for (int i = 0; i < ld(l)->len; i++) {
			const int t = lp[l].tone[i];
			vw.lane[l].note[i] = (uint8_t)(t == ROOT ? root : n[t % 5] + 12 * (t / 5));
		}
	}
}

/* ---- rolling the loops ---- */
int walk(int t, int span)
{
	static const int8_t MOVE[8] = {1, 1, 2, -1, -1, -2, 3, -3};
	t = (t < 0 ? 0 : t) + MOVE[ri(8)];
	return t < 0 ? -t : t >= span ? 2 * span - 2 - t : t;
}
/* a quadrant's three lines from its dice */
static void lines(int q)
{
	qn = (uint8_t)q;
	for (int l = q * QD_LANES; l < (q + 1) * QD_LANES; l++) {
		const int n = ld(l)->len;
		int t = ri(3);
		for (int i = 0; i < n; i++) {
			t = walk(t, ld(l)->span);
			lp[l].tone[i] = (int8_t)t;
			/* steps on the beat come in first, then the eighths, then the rest */
			lp[l].when[i] = clamp01((i % 4 == 0 ? 0.0f : i % 2 == 0 ? 0.2f : 0.4f) + 0.55f * rf());
			lp[l].odd[i] = rf();
		}
		lp[l].when[0] = 0.0f;           /* the first step always: it is what shows the length */
		lp[l].phase = 0x40000000u + (uint32_t)(l % QD_LANES) * 0x55555555u;   /* the first loop's wave starts at its top */
		lp[l].again_ms = 0;
		for (int i = 0; i < QD_MAXSTEPS; i++)
			vw.lane[l].on[i] = 2;
		vw.lane[l].len = ld(l)->len;
		vw.lane[l].div = ld(l)->div;
		vw.lane[l].pos = 0;
	}
	if (ps[q]->rolled)
		ps[q]->rolled();
}
static void dice(int q, uint32_t seed)
{
	qn = (uint8_t)q;
	rng[q] = seed ? seed : 1u;
	for (int i = 0; i < 8; i++)
		r32();
}
/* a part's lines, from the seed. The arps' dice first draw a key and a progression: the sea has its
 * own, but without the draws every seed's arps would be others. The other parts' dice start
 * elsewhere */
static void roll_one(int q, uint32_t seed)
{
	static const uint32_t FROM[QD_QUADS] = {0, 0x51ED270Bu, 0x2C1B3C6Du, 0x7A3D11E5u};
	dice(q, q ? seed * 2654435761u + FROM[q] : seed);
	if (q == 0) {
		const uint8_t key = (uint8_t)ri(12), prog = (uint8_t)ri(4);
		if (!vw.sea) {
			vw.key = key;
			vw.prog = prog;
		}
	}
	lines(q);
}
static void roll(uint32_t seed, int all)
{
	vw.seed = seed;
	vw.chord = 0;
	vw.step = 0;
	roll_one(0, seed);
	for (int q = 1; q < QD_QUADS && all; q++)
		roll_one(q, seed);
	notes_now();
	clock_ph = 0;
	start_now = 1;
	tex_wait = 0;
}
/* as a loop turns over, now and then one of its steps moves on: it is never the same for long */
void drift(int l)
{
	if (rf() > 0.22f)
		return;
	const int s = 1 + ri(ld(l)->len - 1);
	if (rf() < 0.7f)
		lp[l].tone[s] = (int8_t)walk(lp[l].tone[s], ld(l)->span);
	else
		lp[l].when[s] = clamp01(0.1f + 0.85f * rf());
	if (ld(l)->base)
		vw.lane[l].note[s] = (uint8_t)tone_note(ld(l)->base, lp[l].tone[s]);
}

/* ---- playing ---- */
static void off(int l)
{
	if (!lp[l].off_ms)
		return;
	lp[l].off_ms = 0;
	if (lp[l].sent)
		gl_midi_note(l / QD_LANES, lp[l].off_note, 0);
	if (qd_note_hook)
		qd_note_hook(l, lp[l].off_note, 0, now_ms);
}
int may(int q) { return !hush[q] && ((vw.open >> q) & 1); }
void on(int l, int note, int vel, int ms)
{
	if (!may(l / QD_LANES))
		return;
	if (l < QD_LANES && sea.leap > 0.0f && note <= 88 && sea_leap())
		note += 12;
	off(l);
	gl_midi_note(l / QD_LANES, note, vel);
	shown(l, note, vel, ms);
	lp[l].sent = 1;
}
void shown(int l, int note, int vel, int ms)
{
	off(l);
	if (l / QD_LANES == 1)
		last_hit = now_ms;
	lp[l].sent = 0;
	lp[l].off_ms = ms < 20 ? 20 : ms;
	lp[l].off_note = note;
	vw.lane[l].glow = 1.0f;
	if (qd_note_hook)
		qd_note_hook(l, note, vel, now_ms);
}
float dens(int l) { return clamp01(ld(l)->dens0 + (ld(l)->dens1 - ld(l)->dens0) * fs[l / QD_LANES] + 0.35f * (vw.lane[l].lfo - 0.5f)); }

float loud(int l, float accent)
{
	const qd_lane_view *v = &vw.lane[l];
	return clamp01(ld(l)->vel * v->level * accent * (0.45f + 0.55f * v->lfo));
}
int turn(int l, uint32_t k)
{
	const lane_def *d = ld(l);
	qd_lane_view *v = &vw.lane[l];
	if (k % d->div)
		return -1;
	const int s = (int)(k / d->div % d->len);
	v->pos = (uint8_t)s;
	v->starts += s == 0;
	if (s == 0 && k)
		drift(l);
	const float most = v->level >= 0.02f ? dens(l) : -1.0f;
	for (int i = 0; i < d->len; i++)
		v->on[i] = lp[l].when[i] <= most ? 1 : 2;
	return v->on[s] == 1 ? s : -1;
}
int chord_steps(void) { return vw.sea ? qd_harbor_at(vw.harbor)->bars * 16 : ps[0]->chord_steps; }
uint32_t chord_at(uint32_t k) { return vw.sea ? k - (sea.next - (uint32_t)chord_steps()) : k % ps[0]->chord_steps; }

float step_ms(void) { return 15000.0f / vw.bpm; }

static void sixteenth(void)
{
	const uint32_t k = vw.step;
	if (vw.sea)
		sea_step(k);
	else if (k % ps[0]->chord_steps == 0u) {
		vw.chord = (uint8_t)((k / ps[0]->chord_steps) % 4u);
		notes_now();
	}
	for (qn = 0; qn < 2; qn++)
		if (!rest_[qn])
			ps[qn]->step(k);
		else
			rest_[qn] = 0;
	tex_wait = 5;
	vw.step = k + 1u;
	tick++;
}

/* the patch, 50 times a second */
static void post(void)
{
	if (vw.sea)
		sea_tick();
	for (int q = 0; q < QD_QUADS; q++)
		ps[q]->patch(pt.ch[q]);
	/* the percussion's channel is let go when its fader is down and its last hit has rung out */
	pt.ch[1][CP_LEVEL] = fs[1] > 0.02f || now_ms - last_hit < 12000u ? ps[1]->level : 0.0f;
	if (vw.sea)
		sea_patch();
	pt.g[GP_TEMPO] = vw.bpm < 120.0f ? (vw.bpm - 20.0f) * 0.01f : 1.0f;
	gl_post_patch(&pt);
}

static void ms(void)
{
	if (vw.sea)
		panel_ms();
	for (int q = 0; q < QD_QUADS; q++) {
		const float was = fs[q];
		fs[q] += (fader[q] - was) * 0.01f;
		if (fs[q] != was || moved)
			for (int l = q * QD_LANES; l < (q + 1) * QD_LANES; l++)
				vw.lane[l].level = ramp01(fs[q], ld(l)->enter, ld(l)->full);
		if (hush[q])
			hush[q]--;
		/* the parts that hold their sound go under a dropout: out in 20 ms, in in 60 */
		if (q >= 2 && gain[q] != ((vw.open >> q) & 1 ? 1.0f : 0.0f))
			gain[q] = clamp01(gain[q] + ((vw.open >> q) & 1 ? 1.0f / 60.0f : -1.0f / 20.0f));
	}
	if (vw.sea)
		vw.lane[0].level *= ramp01(fs[0], 0.04f, 0.12f);   /* (here the arps too go silent at the bottom) */
	moved = 0;
	/* (the textures' lines move slowly: every fourth ms does for their waves and lights) */
	const int slow = now_ms % 4u == 0u;
	for (int l = 2 * QD_LANES; l < 3 * QD_LANES && slow; l++) {
		vw.lane[l].lfo = wave(lp[l].phase);
		vw.lane[l].glow *= 0.941f;
		if (lp[l].off_ms && (lp[l].off_ms -= 4) <= 0) {
			lp[l].off_ms = 1;
			off(l);
		}
	}
	for (int l = 0; l < QD_ALL; l += l == 2 * QD_LANES - 1 ? 1 + QD_LANES : 1) {
		loop_t *p = &lp[l];
		qd_lane_view *v = &vw.lane[l];
		v->lfo = wave(p->phase);
		v->glow *= 0.985f;
		if (p->off_ms && --p->off_ms == 0) {
			p->off_ms = 1;
			off(l);
		}
		if (p->again_ms && --p->again_ms == 0 && vw.playing)
			on(l, p->again_note, p->again_vel, 40);
	}
	if (vw.sea && sea_begin()) {
		wait_ms = 45;
		start_now = 1;
		post();
	}
	if (wait_ms)
		wait_ms--;
	else if (vw.playing) {
		const uint32_t inc = vw.sea ? (uint32_t)(vw.bpm * 286331.0f * gl_speed) : whole;   /* 2^32 / 15000: a sixteenth a turn */
		const uint32_t was = clock_ph;
		clock_ph += inc;
		if (start_now || clock_ph < was) {
			start_now = 0;
			sixteenth();
		} else if (tex_wait && --tex_wait == 0) {
			qn = 2;
			if (!rest_[2])
				ps[2]->step(vw.step - 1u);
			rest_[2] = 0;
		}
		for (int l = 0; l < (slow ? 3 * QD_LANES : 2 * QD_LANES); l++)
			lp[l].phase += (l < 2 * QD_LANES ? inc : 4u * inc) / (uint32_t)(ld(l)->len * ld(l)->div * ld(l)->cycles);
		for (qn = 0; qn < QD_QUADS; qn++)
			if (ps[qn]->tick)
				ps[qn]->tick(inc);
	}
	if (now_ms % 20u == 0u)
		post();
	now_ms++;
}

/* ---- the calls ---- */
static void wear(int q, int p)
{
	const preset_def *d = ps[q] = &QUAD[q][p];
	vw.preset[q] = (uint8_t)p;
	pt.voice[q] = d->voice;
	pt.ch[q][CP_LEVEL] = d->level;
	pt.ch[q][CP_CHAR] = d->chr;
	pt.ch[q][CP_ECHO] = d->echo;
	pt.ch[q][CP_VERB] = d->verb;
	moved = 1;
}
void qd_init(uint32_t seed)
{
	static const gl_patch Z;
	gl_init(seed ? seed : 1u);
	pt = Z;
	/* (the textures' channel holds a light voice, silent; so does the pads' while they rest) */
	for (int c = 0; c < GL_NCH; c++) {
		pt.ch[c][CP_ACTIVITY] = pt.ch[c][CP_TONE] = pt.ch[c][CP_REGISTER] = 0.5f;
		pt.ch[c][CP_LENGTH] = pt.ch[c][CP_PAN] = pt.ch[c][CP_CHAR] = 0.5f;
		pt.ch[c][CP_LEVEL] = 0.0f;
	}
	pt.g[GP_DELAY] = 0.45f;
	pt.g[GP_REVERB] = 0.45f;
	pt.g[GP_FILTER] = 0.5f;
	pt.g[GP_ROOT] = pt.g[GP_MODE] = pt.g[GP_DRIFT] = pt.g[GP_MOTION] = 0.0f;
	pt.space[GL_SP_REVERB] = GR_CHAMBER;
	pt.space[GL_SP_ECHO] = 6;               /* a dotted eighth */
	pt.space[GL_SP_FLAGS] = GL_FLAG_PINGPONG;
	gl_midi_keep(0xF);                      /* every channel plays only what it is sent */
	now_ms = 0;
	vw.bpm = 96.0f;
	whole = 96u * 286331u;
	vw.playing = 1;
	vw.sea = 1;
	vw.open = 15;
	fader[0] = fs[0] = 0.45f;
	for (int q = 0; q < QD_QUADS; q++) {
		gain[q] = 1.0f;
		hush[q] = rest_[q] = 0;
		if (q)
			fader[q] = fs[q] = 0.0f;
	}
	qd_light(1);
	tex_init();
	for (int l = 0; l < QD_ALL; l++)
		lp[l].off_ms = 0;
	last_hit = 0u - 60000u;
	for (int q = 0; q < QD_QUADS; q++)
		wear(q, 0);
	tick = 0;
	sea_init(seed);
	panel_init();
	roll(seed, 1);
	post();
	gl_play(1);
	gl_fresh(seed ? seed : 1u);
}
void qd_seed(uint32_t seed)
{
	for (int l = 0; l < QD_ALL; l++)
		off(l);
	if (!vw.sea) {
		roll(seed, 1);
		return;
	}
	vw.seed = seed;                         /* (the key, the chord and the clock go on) */
	for (int q = 0; q < QD_QUADS; q++)
		roll_one(q, seed);
	notes_now();
	sea_seed(seed);
}
void qd_wake(uint32_t seed)
{
	qd_seed(seed);
	gl_slow(0);
	sea_init(seed);
	qd_play(1);
}
int swap_to(int q, int p)
{
	if (p >= COUNT[q] || p == vw.preset[q])
		return 0;
	for (int l = q * QD_LANES; l < (q + 1) * QD_LANES; l++)
		off(l);
	wear(q, p);
	roll_one(q, vw.seed);
	notes_now();
	hush[q] = 45;                           /* Glag fades the old voice out over 30 ms */
	rest_[q] = 1;
	return 1;
}
void qd_preset(int q, int p)
{
	if ((unsigned)q >= QD_QUADS)
		return;
	if (vw.sea) {
		sea_hold(q, p);
		return;
	}
	p = p < 0 ? 0 : p % COUNT[q];
	if (p == vw.preset[q])
		return;
	for (int l = q * QD_LANES; l < (q + 1) * QD_LANES; l++)
		off(l);
	wear(q, p);
	if (q == 0) {
		roll(vw.seed, 0);               /* the same key and chords, the new preset's lines */
		wait_ms = 45;                   /* Glag fades the old voice out over 30 ms */
	} else {
		roll_one(q, vw.seed);           /* (the clock goes on) */
		notes_now();
	}
	post();
}
void qd_sea(int on_)
{
	if (vw.sea == (on_ != 0))
		return;
	vw.sea = (uint8_t)(on_ != 0);
	vw.open = 15;
	sea_init(vw.seed);
	if (!on_) {
		vw.bpm = 96.0f;
		whole = 96u * 286331u;
		pt.g[GP_DELAY] = pt.g[GP_REVERB] = 0.45f;
		for (int q = 0; q < QD_QUADS; q++)
			wear(q, vw.preset[q]);
		roll(vw.seed, 1);
	}
}
void gl_rv_fixed(int on);               /* (glag_space.h, with GL_RV_FIXED) */
void gl_out_fixed(int on);              /* (glag_engine.c, with GL_OUT_FIXED) */
void qd_light(int on_)
{
	vw.light = (uint8_t)(on_ != 0);
	gl_rv_fixed(on_);
	gl_out_fixed(on_);
}
void qd_fader(int f, float v)
{
	if ((unsigned)f >= 4u)
		return;
	vw.real[f] = clamp01(v);
	if (!vw.sea && f < 3)
		fader[f] = clamp01(v);
}
void qd_bpm(int bpm)
{
	if (vw.sea)
		return;
	vw.bpm = (float)(bpm < QD_BPM_LO ? QD_BPM_LO : bpm > QD_BPM_HI ? QD_BPM_HI : bpm);
	whole = (uint32_t)vw.bpm * 286331u;
}
void qd_play(int on_)
{
	vw.playing = (uint8_t)(on_ != 0);
	for (int l = 0; l < QD_ALL && !on_; l++)
		lp[l].again_ms = 0;
}
void qd_render(int16_t *lr, uint32_t n, float gain)
{
	for (; n >= GL_SUB; n -= GL_SUB, lr += 2u * GL_SUB) {
		ms();
		gl_render(lr, GL_SUB, gain);
	}
}
void qd_skip(uint32_t n)
{
	while (n--)
		ms();
}
const qd_view *qd_look(void) { return &vw; }
const char *qd_chord_name(int prog, int chord) { return PROG[(unsigned)prog % QD_PROGS][chord & 3].name; }
