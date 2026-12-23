/* SPDX-License-Identifier: MIT
 * Quadrants, the core: the clock, the chords, each line's slow wave, notes on and off, and
 * Glag's patch. What a preset plays is in its quadrant's file (arps.c). */
#include "qd_core.h"

void (*qd_note_hook)(int lane, int note, int vel, uint32_t ms) = 0;

/* chords as five pitch classes above the key, their names, and each one's root */
typedef struct { uint8_t pc[5], root; const char *name; } chord_def;
static const chord_def PROG[4][4] = {
	{{{0, 2, 3, 7, 10}, 0, "i9"}, {{0, 3, 7, 8, 10}, 8, "\xe2\x99\xadVImaj9"},
	 {{2, 3, 5, 7, 10}, 3, "\xe2\x99\xadIIImaj9"}, {{0, 3, 5, 8, 10}, 10, "\xe2\x99\xadVII11"}},
	{{{0, 2, 4, 7, 11}, 0, "Imaj9"}, {{2, 4, 7, 9, 11}, 4, "iii11"},
	 {{0, 4, 7, 9, 11}, 9, "vi9"}, {{0, 4, 5, 7, 9}, 5, "IVmaj9"}},
	{{{0, 3, 5, 7, 10}, 0, "i11"}, {{0, 3, 5, 7, 9}, 5, "IV9"},
	 {{0, 2, 3, 7, 10}, 0, "i9"}, {{0, 2, 5, 9, 10}, 10, "\xe2\x99\xadVIImaj9"}},
	{{{0, 2, 3, 7, 11}, 0, "i(maj9)"}, {{0, 3, 5, 7, 8}, 5, "iv9"},
	 {{0, 2, 3, 7, 8}, 8, "\xe2\x99\xadVImaj7\xe2\x99\xaf" "11"}, {{0, 2, 5, 7, 8}, 7, "V7sus\xe2\x99\xad" "9"}},
};

loop_t lp[QD_LANES];
qd_view vw;
float f1s = 0.45f;
uint32_t clock_ph;
static float f1 = 0.45f;
static uint32_t rng, now_ms;
static uint8_t start_now, wait_ms;
static gl_patch pt;
static const preset_def *ps = &ARP[0];

static uint32_t r32(void)
{
	rng ^= rng << 13;
	rng ^= rng >> 17;
	rng ^= rng << 5;
	return rng;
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

/* ---- notes on the chord ---- */
static int above(int base, int pc) { return base + (((pc - base) % 12) + 12) % 12; }
int tone_note(int base, int t)
{
	const chord_def *c = &PROG[vw.prog][vw.chord];
	if (t == ROOT)
		return above(base - 7, vw.key + c->root);
	int n[5];
	for (int i = 0; i < 5; i++) {           /* the chord's tones from the base up, in order */
		int x = above(base, vw.key + c->pc[i]), j = i;
		for (; j > 0 && n[j - 1] > x; j--)
			n[j] = n[j - 1];
		n[j] = x;
	}
	return n[t % 5] + 12 * (t / 5);
}
void notes_now(void)
{
	for (int l = 0; l < QD_LANES; l++)
		for (int s = 0; s < ps->lane[l].len; s++)
			vw.lane[l].note[s] = (uint8_t)tone_note(ps->lane[l].base, lp[l].tone[s]);
}

/* ---- rolling the loops ---- */
int walk(int t, int span)
{
	static const int8_t MOVE[8] = {1, 1, 2, -1, -1, -2, 3, -3};
	t = (t < 0 ? 0 : t) + MOVE[ri(8)];
	return t < 0 ? -t : t >= span ? 2 * span - 2 - t : t;
}
static void roll(uint32_t seed)
{
	rng = seed ? seed : 1u;
	for (int i = 0; i < 8; i++)
		r32();
	vw.seed = seed;
	vw.key = (uint8_t)ri(12);
	vw.prog = (uint8_t)ri(4);
	vw.chord = 0;
	vw.step = 0;
	for (int l = 0; l < QD_LANES; l++) {
		const int n = ps->lane[l].len;
		int t = ri(3);
		for (int s = 0; s < n; s++) {
			t = walk(t, ps->lane[l].span);
			lp[l].tone[s] = (int8_t)t;
			/* steps on the beat come in first, then the eighths, then the rest */
			lp[l].when[s] = clamp01((s % 4 == 0 ? 0.0f : s % 2 == 0 ? 0.2f : 0.4f) + 0.55f * rf());
			lp[l].odd[s] = rf();
		}
		lp[l].when[0] = 0.0f;           /* the first step always: it is what shows the length */
		lp[l].phase = 0x40000000u + (uint32_t)l * 0x55555555u;   /* the first loop's wave starts at its top */
		lp[l].again_ms = 0;
		for (int s = 0; s < QD_MAXSTEPS; s++)
			vw.lane[l].on[s] = 2;
		vw.lane[l].len = ps->lane[l].len;
		vw.lane[l].div = ps->lane[l].div;
		vw.lane[l].pos = 0;
	}
	if (ps->rolled)
		ps->rolled();
	notes_now();
	clock_ph = 0;
	start_now = 1;
}
/* as a loop turns over, now and then one of its steps moves on: it is never the same for long */
void drift(int l)
{
	if (rf() > 0.22f)
		return;
	const int s = 1 + ri(ps->lane[l].len - 1);
	if (rf() < 0.7f)
		lp[l].tone[s] = (int8_t)walk(lp[l].tone[s], ps->lane[l].span);
	else
		lp[l].when[s] = clamp01(0.1f + 0.85f * rf());
	vw.lane[l].note[s] = (uint8_t)tone_note(ps->lane[l].base, lp[l].tone[s]);
}

/* ---- playing ---- */
static void off(int l)
{
	if (!lp[l].off_ms)
		return;
	lp[l].off_ms = 0;
	gl_midi_note(0, lp[l].off_note, 0);
	if (qd_note_hook)
		qd_note_hook(l, lp[l].off_note, 0, now_ms);
}
void on(int l, int note, int vel, int ms)
{
	off(l);
	gl_midi_note(0, note, vel);
	lp[l].off_ms = ms < 20 ? 20 : ms;
	lp[l].off_note = note;
	vw.lane[l].glow = 1.0f;
	if (qd_note_hook)
		qd_note_hook(l, note, vel, now_ms);
}
float dens(int l) { return clamp01(ps->lane[l].dens0 + (ps->lane[l].dens1 - ps->lane[l].dens0) * f1s + 0.35f * (vw.lane[l].lfo - 0.5f)); }

float step_ms(void) { return 15000.0f / (float)vw.bpm; }

static void sixteenth(void)
{
	const uint32_t k = vw.step;
	if (k % ps->chord_steps == 0u) {
		vw.chord = (uint8_t)((k / ps->chord_steps) % 4u);
		notes_now();
	}
	ps->step(k);
	vw.step = k + 1u;
}

/* the patch, 50 times a second */
static void post(void)
{
	ps->patch(pt.ch[0]);
	pt.g[GP_TEMPO] = (float)(vw.bpm - 20) * 0.01f;
	gl_post_patch(&pt);
}

static void ms(void)
{
	f1s += (f1 - f1s) * 0.01f;
	for (int l = 0; l < QD_LANES; l++) {
		loop_t *p = &lp[l];
		qd_lane_view *v = &vw.lane[l];
		v->lfo = wave(p->phase);
		v->level = ramp01(f1s, ps->lane[l].enter, ps->lane[l].full);
		v->glow *= 0.985f;
		if (p->off_ms && --p->off_ms == 0) {
			p->off_ms = 1;
			off(l);
		}
		if (p->again_ms && --p->again_ms == 0 && vw.playing)
			on(l, p->again_note, p->again_vel, 40);
	}
	if (wait_ms)
		wait_ms--;
	else if (vw.playing) {
		const uint32_t inc = (uint32_t)vw.bpm * 286331u;   /* 2^32 / 15000: a sixteenth a turn */
		const uint32_t was = clock_ph;
		clock_ph += inc;
		if (start_now || clock_ph < was) {
			start_now = 0;
			sixteenth();
		}
		for (int l = 0; l < QD_LANES; l++)
			lp[l].phase += inc / (uint32_t)(ps->lane[l].len * ps->lane[l].div * ps->lane[l].cycles);
		if (ps->tick)
			ps->tick(inc);
	}
	if (now_ms % 20u == 0u)
		post();
	now_ms++;
}

/* ---- the calls ---- */
static void wear(int p)
{
	ps = &ARP[p];
	vw.preset = (uint8_t)p;
	pt.voice[0] = ps->voice;
	pt.ch[0][CP_LEVEL] = ps->level;
	pt.ch[0][CP_CHAR] = ps->chr;
	pt.ch[0][CP_ECHO] = ps->echo;
	pt.ch[0][CP_VERB] = ps->verb;
}
void qd_init(uint32_t seed)
{
	static const gl_patch Z;
	gl_init(seed ? seed : 1u);
	pt = Z;
	/* channel 0 is the arp's. The other three hold a light voice, silent, until their quadrants
	 * are written */
	pt.voice[1] = pt.voice[2] = pt.voice[3] = GV_MARIMBA;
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
	vw.bpm = 96;
	vw.playing = 1;
	qd_light(1);
	for (int l = 0; l < QD_LANES; l++)
		lp[l].off_ms = 0;
	wear(0);
	roll(seed);
	post();
	gl_play(1);
	gl_fresh(seed ? seed : 1u);
}
void qd_seed(uint32_t seed)
{
	for (int l = 0; l < QD_LANES; l++)
		off(l);
	roll(seed);
}
void qd_preset(int p)
{
	p &= QD_PRESETS - 1;
	if (p == vw.preset)
		return;
	for (int l = 0; l < QD_LANES; l++)
		off(l);
	wear(p);
	roll(vw.seed);                          /* the same key and chords, the new preset's lines */
	post();
	wait_ms = 45;                           /* Glag fades the old voice out over 30 ms */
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
	if (f == 0)
		f1 = clamp01(v);
}
void qd_bpm(int bpm) { vw.bpm = (uint8_t)(bpm < QD_BPM_LO ? QD_BPM_LO : bpm > QD_BPM_HI ? QD_BPM_HI : bpm); }
void qd_play(int on_)
{
	vw.playing = (uint8_t)(on_ != 0);
	for (int l = 0; l < QD_LANES && !on_; l++)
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
const char *qd_chord_name(int prog, int chord) { return PROG[prog & 3][chord & 3].name; }
