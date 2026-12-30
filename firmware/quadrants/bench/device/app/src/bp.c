/* SPDX-License-Identifier: MIT */
#include "bp.h"
#include "../../../lab.h"
bp_view bp_look;
int bp_mono_, bp_ease_;
static int at_, next_, step_, rock_, playing_ = 1, tr_, nask = 127;
static uint32_t was_, seed_, held_;
static float f_[4], ref_[4], base_[4], val_[4], sent_[4], hold_[4], g_;
static uint8_t own_f[4], got_f[4], mute_, asked_;
static float hz_[2][2 * 6];                                     /* the last samples, for the way up to 48 kHz */
static float bl[N], br_[N];
/* halfway between two samples: six on each side, a sinc under a Kaiser window (flat to 0.1 dB up to 9 kHz; what mirrors from below 8 kHz is 57 dB down) */
static const float HB[6] = {0.6261439f, -0.1813989f, 0.0812786f, -0.0362058f, 0.0137436f, -0.0035614f};
enum { S_PLAY, S_OUT, S_LOAD, S_SETS };
static float cl(float x, float a, float b) { return x < a ? a : x > b ? b : x; }

void bp_init(uint32_t seed)
{
	seed_ = seed | 1u;
	lab_seed(seed_);
	lab_init();
	at_ = next_ = 0;
	step_ = S_LOAD;
	g_ = 0;
	for (int i = 0; i < 4; i++)
		hold_[i] = -1;
}
void bp_mono(int on) { bp_mono_ = on != 0; }
int bp_is_mono(void) { return bp_mono_; }
/* Over 94% for a tenth of a second there is no time left for the buttons. So the filter and distortion of the whole sound, the dearest thing in the heaviest of
 * these, go to one channel, then away, until the setting or the stop changes; and if that isn't enough, 8 ms are left out now and then */
static float busy, behind_;
static int since_, skip_;
static void ease(int to) { bp_ease_ = to; bp_look.ease = (uint8_t)to; since_ = 0; busy = 0.5f; behind_ = 0; }
void bp_load(float load)
{
	busy += (load - busy) * 0.02f;
	behind_ = behind_ + load > 1.0f ? behind_ + load - 1.0f : 0.0f;
	since_++;
	if (bp_ease_ < 2 && (behind_ > 1.0f || (since_ > 100 && busy > 0.94f)))
		ease(bp_ease_ + 1);
	else if (behind_ > 2.0f || (since_ > 100 && busy > 0.98f)) {
		ease(3);
		skip_ = 4;
	}
}
void bp_fader(int f, float v) { f_[f] = v; got_f[f] |= 1; }
void bp_hold(int f, float v) { hold_[f] = v; }
static void go(int at) { next_ = at; step_ = S_OUT; bp_look.ready = 0; }
static void rock_to(int r) { r = r < -3 ? -3 : r > 3 ? 3 : r; if (r != rock_) { rock_ = r; lab_set(I_ROCK, (float)r); ease(0); } bp_look.taps++; }
void bp_ask(int at, int rock)
{
	if (at >= 0) {
		nask = rock;
		asked_ = 1;
		go(at);
	} else if (step_ == S_PLAY)
		rock_to(rock > 3 ? TEN[at_].rock : rock);
}
/* T1 to T4 are four columns: 1 5 9, 2 6 10, 3 7, 4 8. The column you are in goes one down, another starts at its top */
static int column(int k) { const int a = step_ == S_PLAY ? at_ : next_, n = (a & 3) == k ? a + 4 : k; return n < TEN_N ? n : k; }
void bp_buttons(uint32_t down)
{
	const uint32_t up = was_ & ~down, hit = down & ~was_;
	was_ = down;
	if (hit & BB_PLAY)
		held_ = 1;
	if (held_ && (down & BB_PLAY) && ++held_ > 300u) {      /* 0.6 s: over again, as saved, and it makes up new notes */
		held_ = 0;
		playing_ = 1;
		go(step_ == S_PLAY ? at_ : next_);
	}
	if ((up & BB_PLAY) && held_) {
		held_ = 0;
		playing_ ^= 1;
	}
	for (int k = 0; k < 4; k++)
		if (hit >> k & 1u) {
			if (!(down & BB_FN)) {
				playing_ = 1;
				go(column(k));
			} else if (step_ == S_PLAY) {
				mute_ ^= 1u << k;
				lab_set(I_MUTE + k, (float)(mute_ >> k & 1));
			}
		}
	if (step_ == S_PLAY && (hit & (BB_FFWD | BB_RWD)) && !(down & BB_FN))
		rock_to(rock_ + (hit & BB_FFWD ? 1 : -1));
}
/* a slider has nothing to say until it is moved; then the setting's value runs to it in a quarter of a second and follows */
static void sliders(void)
{
	for (int i = 0; i < 4; i++) {
		const float d = f_[i] - ref_[i];
		if (got_f[i] && (d > 0.04f || d < -0.04f))
			own_f[i] = 1;
		const float to = hold_[i] >= 0 ? hold_[i] : own_f[i] ? f_[i] : base_[i];
		const float most = 0.008f;
		val_[i] += cl(to - val_[i], -most, most);
		const float e = val_[i] - sent_[i];
		if (e > 0.003f || e < -0.003f || (e != 0 && val_[i] == to)) {
			sent_[i] = val_[i];
			lab_set(I_FAD + i, val_[i]);
		}
	}
}
static void loaded(void)
{
	rock_ = TEN[at_].rock;
	if (asked_ && nask <= 3 && nask != rock_)
		rock_to(nask);
	asked_ = 0;
	uint8_t has = 0, mute = 0;
	static const uint8_t PART[4] = {VOX, ANS, HIT, AIR};
	for (int i = 0; i < 4; i++) {
		base_[i] = val_[i] = sent_[i] = lab_get(I_FAD + i);
		ref_[i] = f_[i];
		own_f[i] = 0;
		has |= (uint8_t)((lab_get(PART[i]) > 0.5f) << i);
		mute |= (uint8_t)((lab_get(I_MUTE + i) > 0.5f) << i);
	}
	mute_ = mute;
	bp_look.has = has;
	bp_look.at = (uint8_t)at_;
}
/* one block of the engine, or a piece of the way to another setting: it fades in 40 ms, then loads over some silent blocks, a few numbers in each */
static void block(void)
{
	float to = playing_ && step_ == S_PLAY ? 1.0f : 0.0f;
	const float g0 = g_, trim = TEN[at_].trim;
	g_ = to > g_ ? cl(g_ + 0.1f, 0, 1) : cl(g_ - 0.05f, 0, 1);
	float e = 0, p = 0;
	if (skip_) {
		skip_--;
		for (int i = 0; i < N; i++)
			bl[i] = br_[i] = 0;
	} else if (g0 > 0 || g_ > 0) {
		if (step_ == S_PLAY)
			sliders();
		lab_block(bl, br_);
		float g = g0 * trim;
		const float d = (g_ * trim - g) * (1.0f / N);
		for (int i = 0; i < N; i++) {
			g += d;
			const float a = bl[i] *= g, b = br_[i] *= g, x = a < 0 ? -a : a, y = b < 0 ? -b : b;
			e += a * a + b * b;
			p = x > p ? x : p;
			p = y > p ? y : p;
		}
	} else {
		for (int i = 0; i < N; i++)
			bl[i] = br_[i] = 0;
		if (step_ == S_OUT)
			step_ = S_LOAD;
		else if (step_ == S_LOAD) {
			at_ = next_;
			seed_ = seed_ * 1664525u + 1013904223u;
			lab_seed(seed_);
			lab_load(TEN[at_].rig);
			tr_ = 0;
			step_ = S_SETS;
			ease(0);
		} else if (step_ == S_SETS) {
			const ten_t *t = &TEN[at_];
			for (int k = 0; k < 6 && tr_ < t->n; k++, tr_++) {
				lab_set(t->set[tr_].i, t->set[tr_].v);
				lab_apply();
			}
			if (tr_ >= t->n && next_ == at_) {
				loaded();
				step_ = S_PLAY;
				g_ = playing_ ? 1.0f : 0.0f;    /* (it starts from silence by itself) */
			} else if (tr_ >= t->n)
				step_ = S_LOAD;
		}
	}
	bp_look.level = e * (0.5f / N);
	bp_look.peak = p;
	bp_look.rock = (int8_t)rock_;
	bp_look.playing = (uint8_t)playing_;
	bp_look.ready = step_ == S_PLAY;
	bp_look.mute = mute_;
}
static inline int16_t s16(float x) { const int32_t v = (int32_t)x; return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
/* 24 kHz to 48: every sample, and one worked out between each two */
HOT static void up(const float *x, float *h, int16_t *o, float g)
{
	float w[N + 12];
	for (int i = 0; i < 12; i++)
		w[i] = h[i];
	for (int i = 0; i < N; i++)
		w[12 + i] = x[i];
	for (int i = 0; i < 12; i++)
		h[i] = w[N + i];
	const float c0 = HB[0] * g, c1 = HB[1] * g, c2 = HB[2] * g, c3 = HB[3] * g, c4 = HB[4] * g, c5 = HB[5] * g;
	for (int i = 0; i < N; i++) {
		const float *q = w + i;
		o[4 * i] = s16(q[5] * g);
		o[4 * i + 2] = s16((q[5] + q[6]) * c0 + (q[4] + q[7]) * c1 + (q[3] + q[8]) * c2 + (q[2] + q[9]) * c3 + (q[1] + q[10]) * c4 + (q[0] + q[11]) * c5);
	}
}
void bp_render(int16_t *b, int n, float fade)
{
	(void)n;
	block();
	const float g = 32000.0f * fade;
	if (bp_mono_) {
		for (int i = 0; i < N; i++)
			bl[i] = (bl[i] + br_[i]) * 0.5f;
		up(bl, hz_[0], b, g);
		return;
	}
	up(bl, hz_[0], b, g);
	up(br_, hz_[1], b + 1, g);
}
