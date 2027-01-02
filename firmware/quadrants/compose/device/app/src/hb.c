/* SPDX-License-Identifier: MIT
 * What the sliders and buttons do. A harbor is a corner of the four sliders and a piece; the rocker has seven pieces in each (hb_places.h).
 *
 * Out on the water a piece turns into another a player at a time. Each slider has its own order in which it hands the ten lines over to the harbor it
 * points to (TH): F1 the notes first, F2 the drums, F3 the pad and the air, F4 the noise, the second kit and the bass. What both harbors have leans over as
 * the sliders go, and key, scale, chords and tempo stay the harbor's that was left, until another is reached with all four. Four slow waves push at all of
 * it, so that the middle doesn't stand still.
 *
 * And each time there is a glue, or two, dealt anew: every one of them has its turn before one comes back. Seven play with the sound of the last second
 * (engine/quadrants/compose/glue.h): a frozen chord, a tape haze, grains, an echo slice, a remix, a beat backwards, coarse bits. Five are in how it is
 * played: the echo swells, the room holds, octaves, a drone, gaps. They come on from an eighth of the way, are strongest halfway, and in the middle others
 * take over every 24 seconds. The rocker has one too, while its pieces change, and so has the key. */
#include <string.h>
#include "hb.h"
#include "cx.h"
#include "hb_places.h"
void cx_init(void); void cx_set(int i, float v); void cx_start(void); void cx_apply(void); void cx_plan(void); void cx_ms(int ms, int16_t *pcm); int cx_got(int l);
float *cx_all(void); float *cx_of(int l); void cx_dials(int l); void cx_space(void); long cx_ticks(int *bar); float cx_in(int l); void gl_wet(float x);
extern float cx_fade[NL], cx_dry;
void cx_glue(int kind, float g, float gaps); int cx_glue_room(void); int cx_glue_idle(void);
hb_view hb_look;

enum { LIM = 74, CORNER = 6 };          /* the most points out on the water; and how near a corner is in it, hundredths */
/* how far along a slider hands each line over, hundredths; and the order players enter and rest in */
static const uint8_t TH[4][NL] = {
	{90, 86, 68, 28, 50, 36, 46, 58, 76, 84},
	{30, 38, 56, 68, 72, 62, 84, 78, 88, 50},
	{88, 84, 80, 74, 68, 54, 62, 46, 28, 36},
	{58, 36, 50, 84, 66, 72, 90, 42, 78, 30}};
static const uint8_t ENTERS[NL] = {L_AIR, L_PAD, L_BASS, L_ARP, L_KIT2, L_LOOP, L_KIT, L_TUNE, L_ANS, L_ARP2}, RESTS[6] = {L_AIR, L_LOOP, L_ARP2, L_ANS, L_KIT2, L_ARP};
static const uint8_t WAVE[4] = {47, 13, 89, 31};        /* seconds */

static float cl(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float ab(float x) { return x < 0 ? -x : x; }
/* a half float */
static float hf(uint16_t h)
{
	const uint32_t e = h >> 10 & 31u;
	if (!e)
		return (h & 0x8000u ? -1.0f : 1.0f) * (float)(h & 1023u) * (1.0f / 16777216.0f);
	union { uint32_t u; float f; } v = {(uint32_t)(h & 0x8000u) << 16 | (e + 112u) << 23 | (uint32_t)(h & 1023u) << 13};
	return v.f;
}
static float l2(float x)                /* log2, to a hundredth */
{
	union { float f; uint32_t u; } v = {.f = x};
	const int e = (int)(v.u >> 23) - 127;
	v.u = (v.u & 0x7FFFFFu) | 0x3F800000u;
	return (float)e + (v.f - 1.0f) * (1.3465f - 0.3465f * v.f);
}
static float e2(float x)                /* and back */
{
	const int i = (int)(x + 64.0f) - 64;
	const float f = x - (float)i;
	union { uint32_t u; float f; } v = {(uint32_t)(i + 127) << 23};
	return v.f * (1.0f + f * (0.6565f + f * 0.3435f));
}
static float wave(float turns)          /* -1 to 1, near enough a sine */
{
	turns -= (float)(int)turns;
	const float x = turns < 0.5f ? 4 * turns - 1 : 3 - 4 * turns;
	return x * (1.5f - 0.5f * x * x);
}

/* ---- the pieces ---- */
static int has(int p, int l) { return HBP[p].has >> l & 1; }
static float gv(int p, int k) { return hf(HBD[HBP[p].at + k]); }
static const uint16_t *ln(int p, int l) { return HBD + HBP[p].at + 36 + 24 * __builtin_popcount(HBP[p].has & ((1u << l) - 1u)); }
static int place(int h, int stop) { return h * 7 + stop + 3; }

/* ---- where it is ---- */
static float s_[4], x_[4], m_[4], hand_[4], ref_[4], saved_[4][4], to_[4], vel_[4], lfo_[4];
static uint8_t virt_[4], flip_[4][NL];  /* a slider moved by itself; the lines it has handed over */
static int8_t savedstop_[4];
static int home_, stop_, playing_ = 1, still_;
static uint32_t ms10, arrived;          /* the time in 10 ms */
static float out_;                      /* the gain of the whole, for stop and start */

/* ---- the players ---- */
enum { P_IN, P_OUT, P_GONE };
static struct { int16_t src, want; uint8_t st, off, no; uint32_t t, since; } pl[NL];       /* src, want: a place or -1; off: silent for now; no: refused for want */
static uint32_t lastswap;
static uint8_t rest_n;                  /* how many of RESTS the chip has no time for */

/* ---- the glue ---- */
enum { G_FREEZES = 0, G_HAZE, G_GRAINS, G_SLICE, G_REMIX, G_BACK, G_BITS, G_SWELL = 7, G_HOLDS, G_OCTAVES, G_DRONE, G_GAPS, GLUES };
static int8_t ga_ = -1, gb_ = -1;       /* of the first seven, and of the other five; -1 none */
static float gs_;                       /* how much of it, 0 to 1 */
static uint16_t bag_;                   /* who has had a turn */
static uint32_t dealt_, pulse_, grs_;   /* when they were dealt; until when the rocker's goes on; chance */
static uint8_t fresh_;                  /* others are wanted, once these are gone */
static float chance(void) { grs_ = grs_ * 1664525u + 1013904223u; return (float)(grs_ >> 8) * (1.0f / 16777216.0f); }
static int draw(int from, int to)       /* one that hasn't been, of from to to - 1 */
{
	uint16_t left = 0;
	for (int i = from; i < to; i++)
		left |= (uint16_t)(1u << i);
	if (!(left & ~bag_))
		bag_ &= (uint16_t)~left;
	left &= (uint16_t)~bag_;
	int n = (int)(chance() * 0.9999f * (float)__builtin_popcount(left)), i = from;
	for (;; i++)
		if (left >> i & 1 && !n--)
			break;
	bag_ |= (uint16_t)(1u << i);
	return i;
}

/* ---- the whole: key, tempo, echo, room ---- */
static int world = 0, turn_;            /* the place whose settings of the whole are on; 1 waiting for the end of the bar, 2 getting dry, 3 on the way to its tempo */
static uint32_t turn_t;
static float bpm0, bpm1, glide_len;
static uint8_t drumless;
static float dry_ = 1;

/* ---- notes that keep their length when the tempo is another's ---- */
static int step_for(int step, int src, int drums)
{
	static const int8_t UP[13] = {2, 3, 5, 6, 7, 8, 9, 9, 10, 11, 12, 12, 12}, DOWN[13] = {0, 0, 0, 1, 1, 2, 3, 4, 5, 7, 8, 9, 10};
	const float r = l2(gv(world, G_BPM) / gv(src, G_BPM));
	int n = (int)(ab(r) + (drums ? 0.35f : 0.5f));
	while (n-- > 0)
		step = r > 0 ? UP[step] : DOWN[step];
	return step;
}
static int step_slow(int step) { static const int8_t UP[13] = {2, 3, 5, 6, 7, 8, 9, 9, 10, 11, 11, 11, 12}; return UP[step]; }
static int trick_for(int t, int l, int src)     /* (a break written at 60 is a drill at 170) */
{
	return l < 2 && t < 40 && gv(world, G_BPM) > 1.7f * gv(src, G_BPM) ? 6 : t;
}

/* ---- what can't be there twice (deal() in compose.c) ---- */
static int kind(int s)
{
	return s < 0 ? 0 : s >= 920 ? 1 : s >= 900 ? 0 : s >= 800 ? 2 : s >= 700 ? 3 : s >= 600 ? 4 : s >= 500 ? 5 : s >= 400 ? 0 : s >= 230 ? 6 : s >= 200 ? 7 : s >= 100 ? 8 : s == 6 || s == 49 ? 9 : 0;
}
static int snd_of(int p, int l) { return p < 0 || !has(p, l) ? -1 : (int)hf(ln(p, l)[K_SND]); }
static int room_for(int l, int s)       /* 1: yes; 0: who has its place is going; -1: who has it stays */
{
	const int k = kind(s);
	int two = 0, r = 1;
	if (s == 502 && ga_ >= 0) {             /* (this kit and those glues have one memory: the glue goes) */
		fresh_ = 1;
		return 0;
	}
	if (!k)
		return 1;
	for (int j = 0; j < NL; j++) {
		const int t = (int)cx_of(j)[K_SND];
		if (j == l || kind(t) != k)
			continue;
		if (k == 9 && s == t)
			continue;
		if (k == 4 && t != s && ++two < 2)
			continue;
		if (pl[j].want == pl[j].src && pl[j].st == P_IN)
			return -1;
		r = 0;
	}
	return r;
}

/* ---- the sliders ---- */
static void slide(void)                 /* every 10 ms */
{
	int moving = 0;
	for (int f = 0; f < 4; f++) {
		const float d = hand_[f] - ref_[f];
		if (virt_[f] && (d > 0.05f || d < -0.05f))
			virt_[f] = 0;
		if (!virt_[f])
			ref_[f] = hand_[f];
		const float to = virt_[f] ? to_[f] : hand_[f], most = virt_[f] ? vel_[f] : 0.025f, e = to - s_[f];
		s_[f] += cl(e, -most, most);
		moving |= ab(e) > 0.004f;
		if (virt_[f] == 2 && ab(e) < 0.002f)
			virt_[f] = 0;           /* (back under the hand) */
		const int b = home_ >> (3 - f) & 1;
		x_[f] = cl(b ? 1 - s_[f] : s_[f], 0, 1);
		m_[f] = x_[f] < 0.01f * CORNER ? 0 : 4 * x_[f] * (1 - x_[f]);
	}
	if (moving)
		still_ = 0;
	else if (still_ < 10000)
		still_++;
	for (int f = 0; f < 4; f++)
		lfo_[f] = wave((float)(ms10 % (100u * WAVE[f])) / (100.0f * WAVE[f]));
}
static void glide(const float *to, float seconds, int back)
{
	for (int f = 0; f < 4; f++) {
		to_[f] = back ? hand_[f] : to[f];
		virt_[f] = back ? 2 : 1;
		ref_[f] = hand_[f];
		vel_[f] = cl(ab(to_[f] - s_[f]) / (100.0f * seconds), 1e-4f, 1);
	}
}
void hb_glide(const float *to, float seconds) { glide(to, seconds, !to); }
static float two_bars(void) { return cl(480.0f / cl(cx_all()[G_BPM], 40, 240), 3, 9); }

/* ---- the turn of the whole ---- */
static void world_on(int p)             /* the settings that don't lean, at the bar line */
{
	const int far_off = world / 7 != p / 7;
	static const uint8_t AT_ONCE[] = {G_KEY, G_SCALE, G_CHORDS, G_CSPEED, G_TEMPO, G_TFAR, G_TOFTEN, G_FORM, G_FEVERY, G_ECHO, G_ELEN, G_ROOM, G_SEED, G_AROUND, G_ASPEED, G_AWIDE, G_HAND, G_HFAR, G_HOFT,
		G_FX, G_FX0, G_FX1, G_FX2, G_FX3, G_ETYPE, G_EDARK, G_EROUGH};
	world = p;
	cx_set(G_RSIZE, gv(p, G_RSIZE));
	for (unsigned i = 0; i < sizeof AT_ONCE; i++)
		cx_set(AT_ONCE[i], gv(p, AT_ONCE[i]));
	bpm0 = cx_all()[G_BPM];
	bpm1 = gv(p, G_BPM);
	const float far = ab(l2(bpm1 / bpm0));
	glide_len = far < 0.02f ? 0 : cl(960.0f / (0.5f * (bpm0 + bpm1)) * (far < 0.3f || !far_off ? 0.5f : 1), 2, far_off ? 12 : 6);
	drumless = far > 0.42f;
	if (far_off && !hb_look.water)          /* (in the new key nothing of the old one) */
		pulse_ = ms10;
	turn_ = 3;
	turn_t = ms10;
}
static void turn(void)
{
	const int p = place(home_, stop_);
	int bar;
	const long t = cx_ticks(&bar);
	if (p != world && turn_ != 1 && turn_ != 2)
		turn_ = 1, turn_t = ms10;
	if (turn_ == 1) {                       /* (the echo and the room go quiet over the last 0.4 s of the bar; the new key comes with the next) */
		const float left = (float)(bar - t % bar) / (cl(cx_all()[G_BPM], 30, 260) * 0.8f);
		if (left < 0.45f || ms10 - turn_t > 600u)
			turn_ = 2;
	}
	if (turn_ == 2) {
		dry_ = cl(dry_ - 0.025f, 0, 1);
		if (dry_ <= 0)
			world_on(p);
	}
	if (turn_ == 3) {
		const float q = glide_len > 0 ? cl((float)(ms10 - turn_t) * 0.01f / glide_len, 0, 1) : 1;
		if (ms10 % 5u == 0 || q >= 1)
			cx_set(G_BPM, q >= 1 ? bpm1 : bpm0 * e2(l2(bpm1 / bpm0) * q * q * (3 - 2 * q)));
		const float to = drumless && q < 1 ? 0.35f : 1;
		dry_ += cl(to - dry_, -0.006f, 0.006f);
		if (q >= 1)
			drumless = 0;
		if (q >= 1 && dry_ >= 1)
			turn_ = 0;
	}
	cx_dry = dry_;
}

/* ---- who should play ---- */
static float w_[16];                    /* how near each harbor is */
static void near_(void)
{
	float s[4];
	for (int f = 0; f < 4; f++) {
		const float e = m_[f] * 0.10f * lfo_[f];
		s[f] = x_[f] < 0.01f * CORNER ? (float)(home_ >> (3 - f) & 1) : x_[f] > 1 - 0.01f * CORNER ? (float)(~home_ >> (3 - f) & 1) : cl(s_[f] + e, 0, 1);
	}
	for (int c = 0; c < 16; c++) {
		float w = 1;
		for (int f = 0; f < 4; f++)
			w *= c >> (3 - f) & 1 ? s[f] : 1 - s[f];
		w_[c] = w;
	}
}
static void plan(void)
{
	int on[NL], sum = HBP[world].base + (int)(6 * (m_[0] + m_[1] + m_[2] + m_[3])), n = 0, water = 0;
	/* (the glue takes its part. What covers the others lets more of them rest) */
	const int lim = 2 * LIM - (gs_ > 0.5f && ga_ >= 0 ? ga_ < G_SLICE ? 16 : 6 : 0);
	for (int f = 0; f < 4; f++)
		water |= x_[f] >= 0.01f * CORNER;
	for (int l = 0; l < NL; l++) {
		int c = home_, late = 0, any = 0;
		for (int f = 0; f < 4; f++) {
			const float at = 0.01f * TH[f][l] + 0.12f * m_[f] * wave((float)(ms10 % (100u * WAVE[f])) / (100.0f * WAVE[f]) + 0.13f * (float)l);
			flip_[f][l] = flip_[f][l] ? x_[f] > cl(at, 0.10f, 0.93f) - 0.03f : x_[f] > cl(at, 0.10f, 0.93f) + 0.03f;
			if (flip_[f][l])
				c ^= 8 >> f, any = 1, late |= x_[f] > 0.86f;
		}
		const int p = place(c, stop_), h = place(home_, stop_);
		on[l] = has(p, l) ? p : any && !late && has(h, l) ? h : -1;
		if (on[l] >= 0)
			sum += HBP[on[l]].cost[l], n++;
	}
	/* too much, out there: some rest, another one first every 40 seconds */
	if (water)
		for (int k = 0, from = (int)(ms10 / 4000u) % 6; k < 6 && sum > lim && n > 3; k++) {
			const int l = RESTS[(from + k) % 6];
			if (on[l] >= 0)
				sum -= HBP[on[l]].cost[l], on[l] = -1, n--;
		}
	for (int k = 0; k < rest_n && k < 6; k++)
		on[RESTS[k]] = -1;
	for (int l = 0; l < NL; l++) {
		if (ms10 % 400u < 5u)
			pl[l].no = 0;           /* (who was refused asks again) */
		if (on[l] == pl[l].want)
			continue;
		/* (nobody moves a slider: who came stays twelve seconds at least) */
		if (water && still_ > 100 && ms10 - pl[l].since < 1200u && rest_n == 0)
			continue;
		pl[l].want = (int16_t)on[l];
		pl[l].no = 0;
	}
	hb_look.water = (uint8_t)water;
}
/* ---- which glue, and how much: every 50 ms ---- */
static int crumbs(void)                 /* the kit that needs the glue's memory: here, or asked for */
{
	for (int l = 0; l < 2; l++)
		if ((int)cx_of(l)[K_SND] == 502 || snd_of(pl[l].want, l) == 502)
			return 1;
	return !cx_glue_room();
}
static void glue(void)
{
	float m = 0;
	for (int f = 0; f < 4; f++)
		m = m_[f] > m ? m_[f] : m;
	const int now_ = (int32_t)(pulse_ - ms10) > 0;
	float want = cl((m - 0.42f) * 2.4f, 0, 1);
	if (now_ && want < 0.8f)
		want = 0.8f;
	if (ga_ >= 0 && crumbs())
		fresh_ = 1;
	if (ga_ < 0 && gb_ < 0) {
		if (m > 0.02f || now_) {        /* (on the way out: the memory has to fill first) */
			fresh_ = 0;
			dealt_ = ms10;
			if (!crumbs())
				ga_ = (int8_t)draw(G_FREEZES, G_SWELL);
			if (ga_ < 0 || chance() < 0.55f)
				gb_ = (int8_t)draw(G_SWELL, GLUES);
			hb_look.deals++;
		}
	} else if (m <= 0.02f && !now_)
		fresh_ = 1;
	else if (ms10 - dealt_ > 2400u && still_ > 300)
		fresh_ = 1;
	if (fresh_)
		want = 0;
	gs_ += cl(want - gs_, -0.06f, 0.05f);
	if (fresh_ && gs_ <= 0 && (ga_ < 0 || cx_glue_idle()))
		ga_ = gb_ = -1, fresh_ = 0;
	cx_glue(ga_, gs_, gb_ == G_GAPS ? gs_ : 0);
	hb_look.glue = ga_;
	hb_look.glue2 = gb_;
	hb_look.glued = gs_;
}

/* ---- a player goes, another comes ---- */
static float lean(int p, int l, int k, const uint16_t *own)     /* a setting: the player's own, and out there nearer to what the harbors around have */
{
	const float v = hf(own[k]);
	float w = 0, a = 0;
	for (int c = 0; c < 16; c++)
		if (w_[c] > 0.03f) {
			const int q = place(c, stop_);
			if (has(q, l))
				w += w_[c], a += w_[c] * hf(ln(q, l)[k]);
		}
	(void)p;
	const float most = m_[0] > m_[1] ? m_[0] : m_[1], most2 = m_[2] > m_[3] ? m_[2] : m_[3], m = most > most2 ? most : most2;
	return w > 0 ? v + (a / w - v) * 0.7f * m : v;
}
static float whole_;                     /* the level of the whole, without the hand on it */
static float level_of(int p) { return gv(p, G_LEVEL) + 0.1f * HBP[p].lvl; }
/* what line l should have now, of place p. d: the settings a dial follows */
static void targets(int l, int p, float *v)
{
	const uint16_t *o = ln(p, l);
	for (int k = 0; k < LK; k++)
		v[k] = hf(o[k]);
	v[K_TRICK] = (float)trick_for((int)v[K_TRICK], l, p);
	v[K_STEP] = (float)step_for((int)v[K_STEP], p, l < 2);
	v[K_DB] += level_of(p) - whole_;              /* (as loud as in its own harbor) */
	const float f1 = m_[0], f2 = m_[1], f3 = m_[2], f4 = m_[3];
	if (gs_ > 0 && gb_ >= 0) {              /* the glues that are in how it is played */
		const int tune = l > L_BASS && l < L_PAD;
		if (gb_ == G_SWELL)
			v[K_ECH] = cl(v[K_ECH] + (l == L_BASS ? 0.08f : 0.28f) * gs_, -1, 1);
		else if (gb_ == G_HOLDS) {
			v[K_ROM] = cl(v[K_ROM] + (l == L_BASS ? 0.05f : 0.25f) * gs_, -1, 1);
			v[K_LEN] = tune ? cl(v[K_LEN] + 0.15f * gs_, 0, 1) : v[K_LEN];
		} else if (gb_ == G_OCTAVES && tune && gs_ > 0.4f) {
			const uint32_t h = (ms10 / 320u * 2654435761u ^ (uint32_t)l * 40503u) * 2246822519u;
			if ((h >> 29) < 3u)
				v[K_OCT] += v[K_OCT] >= 0 ? -1 : 1;
			else if ((h >> 29) == 7u && l >= L_TUNE && v[K_OCT] <= 0)
				v[K_OCT] += 1;
		} else if (gb_ == G_DRONE && tune && gs_ > 0.4f) {
			v[K_STEP] = (float)step_slow((int)v[K_STEP]);
			v[K_LEN] = cl(v[K_LEN] + 0.35f * gs_, 0, 1);
		}
	}
	if (f1 + f2 + f3 + f4 <= 0)
		return;
	static const uint8_t LEANS[6] = {K_HIGH, K_LOWC, K_TONE, K_LEN, K_ECH, K_ROM};
	for (int i = 0; i < 6; i++) {           /* (length and sends go a third of the way only: they add up) */
		const float to = lean(p, l, LEANS[i], o), own = v[LEANS[i]];
		v[LEANS[i]] = i < 3 || to < own ? to : own + 0.35f * (to - own);
	}
	const float w = lfo_[(l + 1) & 3];
	if (l > L_KIT2 && l < L_PAD) {
		v[K_ECH] += 0.15f * f1;         /* F1: the notes run into each other */
		v[K_LEN] = cl(v[K_LEN] + 0.1f * f1, 0, 1);
		if (f1 > 0.5f && lfo_[0] < -0.4f && l != L_BASS && (l & 1))
			v[K_OCT] -= 1;          /* ... and some go an octave down for a while */
	}
	if (l < 2) {                            /* F2: the kit turns, and the pattern drifts */
		if (f2 > 0.4f && v[K_TURN] < 3)
			v[K_TURN] = 3;
		v[K_D1] = cl(v[K_D1] + 0.22f * f2 * lfo_[1], 0, 1);
		v[K_D2] = cl(v[K_D2] + 0.18f * f2 * lfo_[3], 0, 1);
		v[K_ECH] += 0.1f * f2;
	}
	v[K_TONE] -= 0.12f * f3;                /* F3: further off, in the room */
	v[K_ROM] += 0.08f * f3;
	for (int k = K_V0; k <= K_V3; k++)      /* F4: the sound itself moves */
		if (v[k] >= 0)
			v[k] = cl(v[k] + 0.14f * f4 * ((k & 1) ? w : -w), 0, 1);
	v[K_ECH] = cl(v[K_ECH], -1, 1);
	v[K_ROM] = cl(v[K_ROM], -1, 1);
	v[K_TONE] = cl(v[K_TONE], -0.5f, 0.5f);
}
static void put(int l, const float *v, int all)
{
	for (int k = 0; k < LK; k++)
		if (k != K_OFF && (all || k != K_DB))
			cx_set(GK + l * LK + k, v[k]);
}
static void swap(int l)
{
	float v[LK], *now = cx_of(l);
	const int p = pl[l].want;
	pl[l].src = (int16_t)p;
	pl[l].since = ms10;
	cx_fade[l] = 1;
	if (p < 0) {
		cx_set(GK + l * LK + K_SND, -1);
		pl[l].st = P_GONE;
		return;
	}
	targets(l, p, v);
	put(l, v, 1);
	now[K_OFF] = pl[l].off;
	pl[l].st = P_IN;
}
static void players(void)               /* every 10 ms */
{
	int here = 0;
	for (int l = 0; l < NL; l++)
		here += pl[l].st == P_IN && pl[l].src >= 0;
	const int few = here < 4;
	const uint32_t gap = hb_look.water && !few ? 110u : few ? 30u : 45u;
	/* who is on the way out */
	for (int l = 0; l < NL; l++) {
		if (pl[l].st == P_IN && cx_got(l) == 0 && ms10 - pl[l].since > 3u) {    /* (there was no place for it after all) */
			pl[l].src = -1;
			pl[l].no = 1;
			pl[l].st = P_GONE;
			cx_set(GK + l * LK + K_SND, -1);
		}
		if (pl[l].st != P_OUT)
			continue;
		const uint32_t t = ms10 - pl[l].t, ring = l < 2 ? 25u : l >= L_PAD ? 85u : 110u;
		if (t > ring && t % 2u == 0) {
			cx_fade[l] = cl(cx_fade[l] - 0.08f, 0, 1);
			cx_dials(l);
		}
		if (cx_fade[l] <= 0 && t > ring + 30u) {
			const int r = pl[l].want < 0 ? 1 : room_for(l, snd_of(pl[l].want, l));
			if (r > 0)
				swap(l);
			else if (r < 0) {               /* (somebody has taken its place meanwhile) */
				cx_set(GK + l * LK + K_SND, -1);
				pl[l].src = -1;
				pl[l].st = P_GONE;
				pl[l].no = 1;
			}
			else if (cx_of(l)[K_SND] >= 0)          /* (its own place is free for the others at once) */
				cx_set(GK + l * LK + K_SND, -1);
		}
	}
	/* one more */
	if (ms10 - lastswap < gap)
		return;
	for (int pass = 0; pass < 2; pass++)
		for (int i = 0; i < NL; i++) {
			const int l = ENTERS[i];
			if (pl[l].src == pl[l].want || pl[l].st == P_OUT || pl[l].no)
				continue;
			const int a = snd_of(pl[l].src, l), b = snd_of(pl[l].want, l);
			/* who only leaves or only changes the tune goes first; with few of them left, who comes does */
			if (!pass && (few ? pl[l].st != P_GONE || b < 0 : b >= 0 && a != b))
				continue;
			if (a == b && a >= 0) {
				float v[LK];
				targets(l, pl[l].want, v);
				cx_set(GK + l * LK + K_TRICK, v[K_TRICK]);
				pl[l].src = pl[l].want;
				pl[l].since = lastswap = ms10;
				return;
			}
			if (pl[l].st == P_GONE) {
				const int r = room_for(l, b);
				if (r > 0) {
					swap(l);
					lastswap = ms10;
					return;
				}
				if (r < 0)
					pl[l].no = 1;
				continue;
			}
			if (b >= 0 && room_for(l, b) < 0) {     /* (it stays what it was) */
				pl[l].no = 1;
				continue;
			}
			pl[l].st = P_OUT;
			pl[l].t = lastswap = ms10;
			cx_of(l)[K_OFF] = 1;
			if (l == L_PAD)
				cx_set(GK + l * LK + K_OFF, 1);
			return;
		}
}
/* a line's dials, a little nearer to where they should be: each line every 50 ms */
static void follow(int l)
{
	if (pl[l].st != P_IN || pl[l].src < 0)
		return;
	float v[LK], *now = cx_of(l);
	targets(l, pl[l].src, v);
	int mel = 0;
	for (int j = 2; j < L_AIR; j++)
		mel += pl[j].st == P_IN && pl[j].src >= 0;
	const int off = l < 2 && (drumless || (gb_ == G_DRONE && gs_ > 0.5f && mel > 1));
	if (off != pl[l].off) {
		pl[l].off = (uint8_t)off;
		now[K_OFF] = (float)off;
	}
	static const uint8_t STEPS[4] = {K_STEP, K_ROLL, K_ALWAYS, K_TURN};
	for (int i = 0; i < 4; i++)
		if (now[STEPS[i]] != v[STEPS[i]])
			cx_set(GK + l * LK + STEPS[i], v[STEPS[i]]);
	if (now[K_OCT] != v[K_OCT])
		cx_set(GK + l * LK + K_OCT, v[K_OCT]);
	int moved = 0;
	static const uint8_t DIALS[15] = {K_DB, K_LEN, K_HIGH, K_LOWC, K_ECH, K_ROM, K_TONE, K_D0, K_D1, K_D2, K_D3, K_V0, K_V1, K_V2, K_V3};
	for (int i = 0; i < 15; i++) {
		const int k = DIALS[i];
		const float most = k == K_DB ? 0.3f : 0.02f, e = v[k] - now[k];
		if (e > 0.003f || e < -0.003f) {
			if (l == L_PAD && (k == K_D0 || k == K_D3))
				cx_set(GK + l * LK + k, v[k]);
			now[k] = (now[k] < 0 && k >= K_V0) || (v[k] < 0 && k >= K_V0) ? v[k] : now[k] + cl(e, -most, most);
			moved = 1;
		}
	}
	if (moved)
		cx_dials(l);
}
static float lev_;
static int lev_n;
/* the whole's: what leans */
static void whole(void)
{
	static const uint8_t LEANS[7] = {G_SWING, G_FDEPTH, G_PAUSE, G_ELEV, G_EFB, G_RLEV, G_RSIZE};
	float v[8] = {0}, *now = cx_all(), wet = 0;
	for (int c = 0; c < 16; c++)
		if (w_[c] > 0.01f) {
			const int q = place(c, stop_);
			for (int i = 0; i < 7; i++)
				v[i] += w_[c] * gv(q, LEANS[i]);
			v[7] += w_[c] * level_of(q);
			wet += w_[c] * 0.1f * HBP[q].wet;
		}
	const float f3 = m_[2], f4 = m_[3];
	if (now[G_ECHO] < 8.5f) {
		v[3] = cl(v[3] + 0.28f * f4 + 0.1f * m_[0], 0, 1);
		v[4] = v[4] + 0.2f * f4 * (0.7f + 0.3f * lfo_[3]);
		v[4] = v[4] > 0.8f && f4 > 0 ? (v[4] > 0.86f ? 0.86f : v[4]) : v[4];
	}
	if (gb_ == G_SWELL && now[G_ECHO] < 8.5f) {
		v[3] = cl(v[3] + 0.22f * gs_, 0, 1);
		v[4] = v[4] > 0.84f ? v[4] : cl(v[4] + 0.2f * gs_, 0, 0.84f);
	} else if (gb_ == G_HOLDS) {
		v[5] = cl(v[5] + 0.22f * gs_, 0, 1);
		v[6] = cl(v[6] + 0.2f * gs_, 0, 1);
	}
	v[5] = cl(v[5] + 0.18f * f3 * (0.8f + 0.2f * lfo_[2]), 0, 1);
	v[6] = cl(v[6] + 0.2f * f3, 0, 1);
	v[2] = cl(v[2] + 0.2f * f4 * (0.6f + 0.4f * lfo_[1]), 0, 1);
	if (hb_look.water) {                    /* (where the players come and go anyway, no long silences on top) */
		v[1] = cl(v[1], 0, 0.5f);
		v[2] = cl(v[2], 0, 0.35f);
	}
	/* a slow hand on the volume, for what two harbors add up to: 3 dB a second down over -16.5 dB, a fifth of that up again */
	static float loud, ride;
	loud += (lev_ / (float)(lev_n ? lev_n : 1) - loud) * 0.1f;
	lev_ = 0;
	lev_n = 0;
	ride = cl(ride + (loud > 0.0224f ? -0.15f : loud < 0.0158f ? 0.03f : 0), -9, 0);
	whole_ += cl(v[7] - whole_, -0.3f, 0.3f);
	v[7] = whole_ + ride;
	wet += 0.5f * ride;
	int sp = 0, lv = 0;
	if (now[G_ROOM] == 10)                  /* (the room made of shifts can't change its size while it sounds: it crackles) */
		v[6] = now[G_RSIZE];
	for (int i = 0; i < 8; i++) {
		const int k = i < 7 ? LEANS[i] : G_LEVEL;
		const float e = v[i] - now[k], most = i < 7 ? 0.015f : 0.3f;
		if (e > 0.003f || e < -0.003f) {
			now[k] += cl(e, -most, most);
			sp |= i > 2 && i < 7;
			lv |= i == 7;
		}
	}
	if (sp)
		cx_space();
	if (lv)
		for (int l = 0; l < NL; l++)
			cx_dials(l);
	/* ten of the pieces were tuned with the echo and the room as much as 9.5 dB up */
	static float db;
	db += cl(wet - db, -0.3f, 0.3f);
	gl_wet(dry_ * e2(db * 0.1660964f));
}

/* ---- the buttons ---- */
static uint32_t was_, held_[4];
static uint8_t back_, done_[4];
static void to_stop(int r)
{
	r = r < -3 ? -3 : r > 3 ? 3 : r;
	hb_look.taps++;
	if (r == stop_)
		return;
	stop_ = r;
	lastswap = ms10 - 200u;
	if (gs_ <= 0)
		ga_ = gb_ = -1;                 /* (a new one, if none is heard) */
	pulse_ = ms10 + 450u;
}
void hb_ask(int stop) { to_stop(stop); }
void hb_fader(int f, float v) { hand_[f] = v; }
void hb_buttons(uint32_t down)
{
	const uint32_t up = was_ & ~down, hit = down & ~was_;
	was_ = down;
	if ((up & BB_PLAY) && !(down & BB_FN))
		playing_ ^= 1;
	if (!(down & BB_FN) && (hit & (BB_FFWD | BB_RWD)))
		to_stop(stop_ + (hit & BB_FFWD ? 1 : -1));
	for (int k = 0; k < 4; k++) {
		const uint32_t b = 1u << k;
		if (hit & b) {
			held_[k] = 1;
			done_[k] = (down & (BB_FN | BB_PLAY)) != 0;
		} else if ((down & b) && held_[k]++ > 750u && !done_[k]) {      /* 1.5 s: this place is kept, its stop too */
			done_[k] = 1;
			for (int f = 0; f < 4; f++)
				saved_[k][f] = s_[f];
			savedstop_[k] = (int8_t)stop_;
			hb_look.going = 0;
			hb_look.at = (uint8_t)(k + 1);
			back_ = (uint8_t)(k + 1);
		} else if ((up & b) && !done_[k]) {     /* there in two bars; once more: back to where the sliders are */
			playing_ = 1;
			if (back_ == k + 1) {
				back_ = 0;
				glide(0, two_bars(), 1);
				hb_look.going = hb_look.at = 0;
			} else {
				back_ = (uint8_t)(k + 1);
				glide(saved_[k], two_bars(), 0);
				hb_look.going = (uint8_t)(k + 1);
				hb_look.at = 0;
				if (stop_ != savedstop_[k])
					to_stop(savedstop_[k]);
			}
		}
	}
}

/* ---- the load ---- */
static float load_sum;
static int load_n, calm_;
void hb_load(float load)                /* half a second over 84%: another one rests. Eight seconds under 68: one comes back */
{
	load_sum += load;
	if (++load_n < 250)
		return;
	const float a = load_sum * (1.0f / 250);
	load_sum = 0;
	load_n = 0;
	if (a > 0.84f && rest_n < 6)
		rest_n++, calm_ = 0;
	else if (a < 0.68f && rest_n && ++calm_ >= 16)
		rest_n--, calm_ = 0;
	else if (a >= 0.68f)
		calm_ = 0;
	hb_look.eased = rest_n;
}

void hb_all(void) { rest_n = calm_ = 0; }
void hb_deal(void) { fresh_ = 1; }
int hb_glues(char *b, uint32_t which)
{
	static const char N[GLUES][8] = {"freeze", "haze", "grains", "slice", "remix", "reverse", "bits", "swell", "hold", "octaves", "drone", "gaps"};
	int n = 0;
	*b = 0;
	for (int i = 0; i < GLUES; i++)
		if (which >> i & 1) {
			if (n++)
				strcat(b, "+");
			strcat(b, N[i]);
		}
	if (!n)
		strcpy(b, "none");
	return n;
}

/* ---- all of it, 10 ms at a time ---- */
static void control(int part)           /* part 0 to 4, one a block: the work spread over the ten ms */
{
	if (part == 0) {
		ms10++;
		slide();
		/* there: all four at one corner, for a third of a second */
		int c = 0, at = 1;
		for (int f = 0; f < 4; f++) {
			c |= (s_[f] > 0.5f) << (3 - f);
			at &= x_[f] < 0.01f * CORNER || x_[f] > 1 - 0.01f * CORNER;
		}
		arrived = at && c != home_ ? arrived + 1 : 0;
		if (arrived > 30u) {
			arrived = 0;
			home_ = c;
			memset(flip_, 0, sizeof flip_);
			for (int f = 0; f < 4; f++)
				x_[f] = m_[f] = 0;
			hb_look.enters++;
			pulse_ = ms10 + 900u;   /* (what brought it here goes on until the key turns) */
		}
		turn();
	} else if (part == 1) {
		if (ms10 % 5u == 0)
			near_(), plan();
		players();
	} else if (part == 2) {
		if (ms10 % 5u == 1)
			whole();
		if (ms10 % 5u == 3)
			glue();
	} else
		follow((int)(ms10 % 5u) * 2 + part - 3);
	if (part == 4) {
		uint16_t in = 0, want = 0;
		int busy = turn_ != 0;
		for (int l = 0; l < NL; l++) {
			in |= (uint16_t)((pl[l].st == P_IN && pl[l].src >= 0) << l);
			want |= (uint16_t)((pl[l].want >= 0 && !pl[l].no) << l);
			busy |= pl[l].st == P_OUT || (pl[l].src != pl[l].want && !pl[l].no) || (pl[l].st == P_IN && cx_in(l) < 0.02f && 0);
		}
		hb_look.in = in;
		hb_look.want = want;
		hb_look.still = !busy && still_ > 5;
		hb_look.home = (uint8_t)home_;
		hb_look.stop = (int8_t)stop_;
		hb_look.playing = (uint8_t)playing_;
		hb_look.bpm = cx_all()[G_BPM];
		for (int f = 0; f < 4; f++)
			hb_look.s[f] = s_[f];
		if (hb_look.going && still_ > 5) {
			hb_look.at = hb_look.going;
			hb_look.going = 0;
		}
	}
}
void hb_init(uint32_t seed, const float *sliders)
{
	cx_init();
	memset(virt_, 0, sizeof virt_);
	memset(flip_, 0, sizeof flip_);
	memset(pl, 0, sizeof pl);
	memset(&hb_look, 0, sizeof hb_look);
	rest_n = drumless = back_ = 0;
	ga_ = gb_ = -1;
	gs_ = 0;
	bag_ = fresh_ = 0;
	dealt_ = pulse_ = ms10;
	grs_ = seed;
	cx_glue(-1, 0, 0);
	turn_ = stop_ = still_ = 0;
	dry_ = cx_dry = 1;
	home_ = 0;
	for (int f = 0; f < 4; f++) {
		s_[f] = hand_[f] = ref_[f] = sliders[f];
		home_ |= (sliders[f] > 0.5f) << (3 - f);
	}
	/* T1 to T4 until they are saved anew: two far harbors, one between two, and the middle of everything */
	static const float FIRST[4][4] = {{0, 1, 0, 0}, {1, 1, 1, 0}, {0.5f, 0, 1, 1}, {0.5f, 0.5f, 0.5f, 0.5f}};
	memcpy(saved_, FIRST, sizeof saved_);
	const int p = world = place(home_, 0);
	for (int k = 0; k < 36; k++)
		cx_set(k, gv(p, k));
	cx_set(G_SEED, (float)(seed & 4095u));
	cx_all()[G_LEVEL] = whole_ = level_of(p);
	slide();
	near_();
	for (int l = 0; l < NL; l++) {
		pl[l].want = (int16_t)(has(p, l) ? p : -1);
		swap(l);
	}
	cx_apply();
	cx_start();
	plan();
}
void hb_render(int16_t *b, int n, float fade)
{
	static int ms;
	(void)n;
	const float g0 = out_;
	out_ = cl(out_ + (playing_ ? 0.008f : -0.008f), 0, 1);
	if (out_ <= 0 && g0 <= 0) {             /* (stopped: everything stands where it is) */
		memset(b, 0, 384);
		hb_look.playing = (uint8_t)playing_;
		hb_look.peak = hb_look.level = 0;
		return;
	}
	control(ms / 2);
	if (!ms)
		cx_plan();
	cx_ms(ms, b);
	cx_ms(ms + 1, b + 96);
	ms = ms + 2 > 9 ? 0 : ms + 2;
	const float g1 = out_ * out_ * fade, g = g0 * g0 * fade;
	float e = 0;
	int top = 0;
	for (int i = 0; i < 192; i += 6) {      /* (the left side: on one speaker there is no other) */
		const int x = b[i], y = b[i + 2], z = b[i + 4], p = x < 0 ? -x : x, q = y < 0 ? -y : y, r = z < 0 ? -z : z;
		top = p > top ? p : top;
		top = q > top ? q : top;
		top = r > top ? r : top;
		e += (float)(x * x);
	}
	if (g < 1 || g1 < 1)
		for (int i = 0; i < 96; i++) {
			const float q = g + (g1 - g) * (float)i * (1.0f / 96);
			b[2 * i] = (int16_t)((float)b[2 * i] * q);
			b[2 * i + 1] = (int16_t)((float)b[2 * i + 1] * q);
		}
	hb_look.peak = (float)top * (1.0f / 32768);
	hb_look.level = e * (1.0f / (32.0f * 32768 * 32768));
	lev_ += hb_look.level;
	lev_n++;
}
