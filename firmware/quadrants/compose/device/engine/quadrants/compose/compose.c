/* SPDX-License-Identifier: MIT
 * The composer's sequencer, and the bench's players beside it. Everything is worked out as it plays: nothing here is a recording, and all of it
 * could run on the SP-1 (no malloc, no libm). Time is counted in twelfths of a sixteenth, so triplets and dotted steps fall on it too. */
#define LAB_LIBC
#define LAB_RAIN
#define LAB_NOTAP
#define LAB_TIGHT                       /* the fifteen tight parts too */
#define TALLY
static int cx_hit_(int lane, float vel, int who);
static int cx_sing_(int w, float vel, float midi, float steps);
#define LAB_HIT_TO cx_hit_              /* what the bench's rhythm and tune makers play goes to a line instead */
#define LAB_SING_TO cx_sing_
#define tk tight_kit_
#include "../bench/lab.c"
#undef tk
#undef K_LEV
#undef L_FT
#include "cx.h"
#include "../../living_lfo/tuner/lt.h"
#include "bcost.h"
#include "bset.h"
#include "own.h"
#include "meld.h"
#define EXPORT __attribute__((visibility("default")))
int lq_set(int g, int f, float v);
void lq_init(uint32_t seed);
void lq_world(int k, float v);
float *lq_tick(int evn);
float *lq_now(void);
void lq_cost_begin(void);
extern float lq_pan[LG_N], lq_far[LG_N], lq_wet[LG_N], lq_snd[LG_N], lq_near[LG_N], lq_drums[24]; extern int lq_drums_on; void gl_echo_x(float);
int lq_channel(int g);
extern void (*gl_ext_pre)(float *, float *, float *, float *, int);
static void (*glag_pre)(float *, float *, float *, float *, int);
enum { F_INST, F_GAIN, F_LP, F_HP, F_OCT, F_TONE, F_LEN, F_ECHO, F_VERB, F_CHR, F_ROT, F_POLY, F_REF, F_MUTE };

/* ---- the settings ---- */
static float gp[GK], lp_[NL][LK];
#define X(k) lp_[l][k]
#define DL(k) lp_[l][K_D0 + (k)]
static const int8_t LG_OF[NL] = {LG_DRUMS, LG_HATS, LG_BASS, LG_ARP, LG_LOW, LG_COMP, LG_MEL, LG_ANS, LG_PAD, LG_WIND};
static const short STEPT[13] = {6, 8, 12, 16, 18, 24, 32, 36, 48, 72, 96, 144, 192};
static int got[NL];                     /* 1: the line has the player it asked for; 0: none was free; -1: there is none to ask for */
static int slot_[NL];                   /* the bench's slot it plays in: 0 1 voices, 2 hits, 3 air; 4 side A's texture; 5 an acid voice, 6 a kit, 7 a noise of our own; or -1 */
static float pres[NL], want_[NL];       /* how far in it is, and where that is going */
static float vu[NL];

/* ---- dice: h() is the same every time for the same roll, R() isn't ---- */
static u32 dice = 1;
static float R(void) { dice = dice * 1664525u + 1013904223u; return ((dice ^ (dice >> 15)) >> 8) * (1.0f / 16777216.0f); }
static float h(int l, int i, int s) { u32 x = (u32)i * 374761393u + (u32)s * 668265263u + (u32)((int)X(K_ROLL) * 131 + l * 7 + 1) * 2246822519u; x = (x ^ (x >> 13)) * 1274126177u; return ((x ^ (x >> 16)) >> 8) * (1.0f / 16777216.0f); }

/* ================================================================ chords
 * The bench's eleven progressions, one of them the owner's own, and six that go with the styles here */
static const cstep C_GROUND[] = {T_CH(0, 1, 8, 0, 0, 3, 7, 12), T_CH(-1, 1, 8, -1, 0, 3, 8, 12), T_CH(-1, 1, 8, -2, 0, 4, 7, 12), T_CH(-2, 0, 8, -3, 0, 3, 8, 12), T_CH(-2, 1, 8, -4, 0, 4, 7, 12), T_CH(-3, 1, 8, -5, 0, 3, 7, 12), T_CH(-4, 1, 8, -7, 0, 3, 7, 12), T_CH(-3, 8, 8, -5, 0, 4, 7, 10)};      /* a bass that walks down to the fifth, a chord a bar */
static const cstep C_FIFTHS[] = {T_CH(0, 1, 8, 0, 0, 3, 7, 12), T_CH(3, 1, 8, 5, 0, 3, 7, 12), T_CH(-1, 1, 8, -2, 0, 4, 7, 12), T_CH(2, 1, 8, 3, 0, 4, 7, 12), T_CH(-2, 1, 8, -4, 0, 4, 7, 12), T_CH(1, 1, 8, 2, 0, 3, 6, 12), T_CH(-3, 8, 8, -5, 0, 4, 7, 10), T_CH(0, 1, 8, 0, 0, 3, 7, 12)};
static const cstep C_LIQUID[] = {T_CH(-2, 1, 16, -4, 0, 4, 11, 14), T_CH(-3, 1, 16, -5, 0, 3, 10, 14), T_CH(-4, 1, 16, -7, 0, 3, 10, 14), T_CH(-1, 1, 16, -2, 0, 5, 10, 14)};      /* Glag's Liquid: major nine, two minor nines, a nine that hangs */
static const cstep C_KEEP[] = {D_(0, 64), S_CH(-1, 1, 32), S_CH(-2, 1, 32), S_CH(0, 1, 32), S_CH(-3, 1, 32)};      /* slow, for the dungeon */
static const cstep C_NYMAN[] = {T_CH(0, 1, 16, 0, 0, 3, 7, 12), T_CH(-3, 1, 16, -5, 0, 3, 7, 12), T_CH(-2, 1, 16, -4, 0, 4, 7, 12), T_CH(3, 1, 8, 5, 0, 3, 7, 12), T_CH(-3, 8, 8, -5, 0, 4, 7, 12)};
static const cstep C_BERLIN[] = {D_(0, 64), D_(0, 64), S_CH(-2, 1, 64), S_CH(-1, 1, 64)};
#define NPROG 17
static const struct { const cstep *s; int n; } PROG_[NPROG] = {{CH0, 1}, {CH1, 2}, {CH2, 4}, {CH3, 4}, {CH4, 3}, {CH5, 4}, {CH6, 6}, {CH7, 4}, {CH8, 8}, {CH9, 6}, {CH10, 5},
	{C_GROUND, 8}, {C_FIFTHS, 8}, {C_LIQUID, 4}, {C_KEEP, 5}, {C_NYMAN, 5}, {C_BERLIN, 4}};
static int pc_[6], npc, croot;          /* the chord from its root up, semitones; its root's note, near the key's */
static long cleft, clen, cage;          /* ticks left of it, its length, and since it began */
static int newchord, chords_seen;
static float cspeed(void) { static const float S_[5] = {0.25f, 0.5f, 1, 2, 4}; return S_[(int)cl(gp[G_CSPEED], 0, 4)]; }
static void go_chord(int i)
{
	const int p = (int)cl(gp[G_CHORDS], 0, NPROG - 1);
	chi = i % PROG_[p].n; chs = &PROG_[p].s[chi]; cdeg = chs->deg; cs_ = chs->sc >= 0 ? chs->sc : G.scale; chn++; chl = chs->len * 2;
	clen = cleft = (long)(chs->len * 24 / cspeed()); cage = 0; newchord = 1; chords_seen++;
	/* its tones, once each, in order */
	const int fancy = chs->t[2] != 0, r = (int)chord(0); int t[5], n = 0;
	for (int k = 0; k < (fancy ? 4 : 3 + (SC[cs_][0] > 5)); k++) { const int x = ((((int)chord(k) - r) % 12) + 12) % 12; int had = 0; for (int j = 0; j < n; j++) had |= t[j] == x; if (!had) t[n++] = x; }
	for (int a = 1; a < n; a++) for (int b = a; b > 0 && t[b - 1] > t[b]; b--) { const int q = t[b]; t[b] = t[b - 1]; t[b - 1] = q; }
	npc = n; for (int k = 0; k < n; k++) pc_[k] = t[k]; croot = r;
	int all[5]; for (int k = 0; k < n; k++) all[k] = (r + t[k]) % 12; cx_tex_chord(all, n);
}
/* the chord's nth tone up from its root near this note */
static float fold(float m, float lo) { while (m >= lo + 12) m -= 12; while (m < lo) m += 12; return m; }
static float tone(int n, float lo) { int o = 0; while (n < 0) { n += npc; o--; } return fold((float)croot, lo) + pc_[n % npc] + 12 * (n / npc + o); }
static float degm(int d, float lo) { const float r = deg2m(cdeg), f = fold(r, lo); return deg2m(d + cdeg) - r + f; }
static float nearest(float m) { float b = m, bd = 99; for (int o = -1; o < 9; o++) for (int k = 0; k < npc; k++) { const float c = (float)(croot % 12 + pc_[k] + 12 * o), d = ab(c - m); if (d < bd) { bd = d; b = c; } } return b; }

/* ================================================================ time */
static double now_t;                    /* ticks since the start */
static long tk; static int at_;         /* the tick at work; and where it falls in these ten milliseconds, samples */
static float rate, mult = 1, wantmult = 1;      /* ticks a second; the tempo trick's factor */
static long bar_no, hush_until; static int bar_ticks = 192;
static long half_stop; static float kickage = 9;       /* (seconds since a kick) */
static float tick_s(void) { return 1.0f / rate; }

/* ---- notes on their way ---- */
typedef struct { int wait; int8_t l, kind; int16_t a; float b, c, d; } onway;      /* wait: samples at 48 kHz; kind 0 a note, 1 a drum, 2 a pad's voice begins, 3 it ends */
static onway Q[128];
#ifndef CX_DEVICE
static float nlog[4 * 256]; static int nlogn;  /* the last notes, for the page to draw: line, note or drum, how hard, its tick */
#define NLOG(...) __VA_ARGS__
#else
#define NLOG(...)
#endif
static void put(int l, int kind, int a, float b, float c, float d, int wait) { NLOG(if (kind < 3) { float *o = &nlog[4 * (nlogn++ & 255)]; o[0] = (float)l; o[1] = kind == 2 ? b : (float)a; o[2] = kind == 2 ? c : b; o[3] = (float)tk; }) for (int i = 0; i < 128; i++) if (Q[i].kind < 0) { Q[i] = (onway){wait, (int8_t)l, (int8_t)kind, (int16_t)a, b, c, d}; return; } }
static long busy_;                      /* till when the tune sounds */
static int quiet_(int l) { return X(K_OFF) != 0 || got[l] < 1 || pres[l] < 0.05f; }
/* what was played last, for the answer */
static struct { float m[16], v[16]; long at[16]; int n; long said; float len[16]; int late[16]; } ear_;
static int lead(void) { for (int k = 0; k < 4; k++) { static const int8_t W[4] = {L_TUNE, L_LOOP, L_ARP, L_ARP2}; const int l = W[k]; if (!quiet_(l) && (int)X(K_TRICK) != 25) return l; } return -1; }
static int swing_wait(void) { return tk % 24 == 12 ? (int)(gp[G_SWING] * 0.36f * 12 * tick_s() * 48000) : 0; }
/* a note: how long in ticks, how much later in samples */
static void play(int l, float m, float v, float ticks, int wait)
{
	if (quiet_(l) || v < 0.03f || tk < hush_until) return;
	m += 12 * (int)X(K_OCT); while (m < 26) m += 12; while (m > 98) m -= 12;
	v *= 0.35f + 0.65f * pres[l]; v *= 0.94f + 0.12f * R();
	if (l == lead()) { const long to_ = tk + (long)ticks; if (to_ > busy_) busy_ = to_; const int i = ear_.n++ & 15; ear_.m[i] = m; ear_.v[i] = v; ear_.at[i] = tk; ear_.len[i] = ticks; ear_.late[i] = wait > 0 ? wait : 0; }
	put(l, 0, (int)(m + 0.5f), v, ticks * tick_s(), 0, at_ + swing_wait() + (wait > 0 ? wait : 0));
	vu[l] = vu[l] > v ? vu[l] : v;
}
/* a drum: 0 kick, 1 snare, 2 ghost, 3 hat, 4 long hat, 5 the odd one */
static long struck_at[2]; static int turn_[2]; static float okpan_[2];      /* (where our own kits put a hit) */
static void strike(int l, int role, float v, int wait)
{
	if (quiet_(l) || v < 0.03f || tk < hush_until) return;
	v *= 0.35f + 0.65f * pres[l]; v *= 0.93f + 0.14f * R();
	/* the kit turns: the kick stays, and the others change places */
	if (role && X(K_TURN) > 0 && (int)X(K_SND) < 500) { static const int8_t W[3][6] = {{0, 1, 2, 3, 4, 5}, {0, 3, 2, 1, 5, 4}, {0, 4, 3, 2, 1, 5}}; role = W[turn_[l] % 3][role]; }
	if (role == 0) kickage = 0;
	struck_at[l] = tk;
	put(l, 1, role, v, okpan_[l], 0, at_ + swing_wait() + (wait > 0 ? wait : 0));
	vu[l] = vu[l] > v ? vu[l] : v;
}

/* ================================================================ the form: who is in */
static int is_in(int l) { return !X(K_OFF) && X(K_SND) >= 0 && got[l] == 1; }
static const int8_t ENTER[NL] = {L_AIR, L_PAD, L_ARP, L_BASS, L_ARP2, L_KIT2, L_LOOP, L_KIT, L_TUNE, L_ANS};
static void form_bar(long b)
{
	static const uint8_t EV_[5] = {2, 4, 8, 16, 32}; static const uint8_t PR[NL] = {11, 7, 9, 8, 5, 13, 6, 10, 12, 7};
	const int f = (int)gp[G_FORM], e = EV_[(int)cl(gp[G_FEVERY], 0, 4)]; const float deep = gp[G_FDEPTH];
	int ord[NL], n = 0; for (int k = 0; k < NL; k++) { const int l = ENTER[k]; if (is_in(l) && !X(K_ALWAYS)) ord[n++] = l; }
	for (int l = 0; l < NL; l++) want_[l] = 1;
	if (f == 1 && n) {                      /* one by one: in, all of them for a while, and out in the same order */
		const int left = 1 + (int)((1 - deep) * (n - 1) * 0.6f), go = n - left, len = go * 2 + 2, p = (int)(b / e % (len > 0 ? len : 1));
		const int from = p <= go ? 0 : p - go - 1, to = p <= go ? left + p : n;
		for (int k = 0; k < n; k++) want_[ord[k]] = k >= from && k < to ? 1 : 0;
	} else if (f == 2) {                    /* waves: every line has its own length, and they are never in the same place twice */
		for (int k = 0; k < n; k++) { const int l = ord[k], len = PR[l] * e / 2 + 1; const float w = 0.5f - 0.5f * sin_u((u32)((float)((b + PR[(l + 3) % NL] * 3) % len) / len * 4294967040.0f) + 0x40000000u); want_[l] = cl(w * (1 + deep) * 1.5f - deep * 0.95f, 0, 1); }
	} else if (f == 3) {                    /* breakdowns: three parts of all, one without drums and bass */
		const int p = (int)(b % (4 * e)); if (p >= 3 * e) { want_[L_KIT] = want_[L_BASS] = 0; want_[L_KIT2] = deep > 0.3f ? 0 : 0.7f; if (deep > 0.65f) want_[L_LOOP] = want_[L_ARP2] = 0; }
	} else if (f == 5) {                    /* taking turns */
		static const uint8_t SIDE[NL] = {1, 2, 1, 1, 2, 2, 2, 1, 2, 3}; const int p = (int)(b % (2 * e)), half = p >= e, both = p % e >= e - (int)(deep * e * 0.5f + 0.01f);
		for (int k = 0; k < n; k++) want_[ord[k]] = both || SIDE[ord[k]] >> half & 1 ? 1 : 0;
	}
	/* (stop and go is in stops(); near and far is in place_()) */
	for (int l = 0; l < NL; l++) if (X(K_ALWAYS)) want_[l] = 1;
}
/* everything stops, and what is left is the echo */
static void stops(long b)
{
	static const uint8_t EV_[5] = {2, 4, 8, 16, 32}; const int e = EV_[(int)cl(gp[G_FEVERY], 0, 4)];
	if (gp[G_FORM] == 4 && b % e == e - 1) { const float d = gp[G_FDEPTH]; if (d < 0.35f) half_stop = tk + bar_ticks / 2; else hush_until = tk + bar_ticks; return; }
	const float p = gp[G_PAUSE]; if (p < 0.01f || b < 2 || gp[G_FORM] == 4) return;
	const float o = (b & 7) == 7 ? 0.95f : (b & 3) == 3 ? 0.55f : (b & 1) ? 0.12f : 0; if (R() < p * o) { if (R() < 0.5f + 0.3f * p) hush_until = tk + bar_ticks; else half_stop = tk + bar_ticks / 2; }
}

/* ================================================================ the tempo
 * The plan of a power violence song, a bar at a time: count, blast, d-beat, sludge at half time, stops, end */
static const char *const SONG[4] = {"CBBDDBBTSSSSBX", "CBDBDSSBBX", "CDDSSSSTSSBBX", "CBTBXCBDX"};
static char cell = 'C'; static int cell_i, cell_song, cell_left;
static void cell_next(void)
{
	static const uint8_t EV_[4] = {1, 2, 4, 8};
	if (--cell_left > 0) return;
	const char c = SONG[cell_song][cell_i]; if (!c) { cell_i = 0; cell_song = (int)(R() * 3.99f); } cell = SONG[cell_song][cell_i++];
	cell_left = EV_[(int)cl(gp[G_TOFTEN], 0, 3)]; if (cell == 'T' || cell == 'X') cell_left = 1;
}
static void tempo_bar(long b)
{
	static const uint8_t EV_[4] = {1, 2, 4, 8}; const int e = EV_[(int)cl(gp[G_TOFTEN], 0, 3)]; const float far = 1 + gp[G_TFAR]; float m = 1;
	switch ((int)gp[G_TEMPO]) {
	case 1: m = cell == 'B' ? far : cell == 'S' || cell == 'X' ? 1 / far : 1; break;                       /* fast and slow */
	case 2: m = 1 + 0.16f * gp[G_TFAR] * sin_u((u32)((float)(b % (4 * e)) / (4 * e) * 4294967040.0f)); break;       /* breathing */
	case 3: { const int p = (int)(b % (4 * e)); m = 1 - 0.55f * gp[G_TFAR] * p / (4 * e); break; }                  /* winding down, and back at once */
	case 4: { static const int8_t W[4] = {0, 1, 0, -1}; const int w = W[b / (2 * e) % 4]; m = w > 0 ? 1.5f : w < 0 ? 0.75f : 1; break; }      /* three against two: the triplet becomes the step */
	case 5: { const int p = (int)(b % (4 * e)); m = 1 + 0.6f * gp[G_TFAR] * p / (4 * e); if (p == 4 * e - 1) m = 0.5f; break; }      /* pushing, and a drop at half time */
	}
	const int smooth_ = gp[G_TEMPO] == 2 || gp[G_TEMPO] == 3 || gp[G_TEMPO] == 5; wantmult = m; if (!smooth_ || m < mult * 0.75f || m > mult * 1.2f) mult = m;
}

/* ================================================================ tricks for notes */
static struct { int8_t s[32]; int len, at, dir, lap; long next; float f; int8_t q[16]; int8_t g[16]; float x; int chord; } M[NL];      /* each line's own notes */
static int euc(int s, int k, int n) { return k >= n || (s * k) % n < k; }
static float acc8(int s) { s &= 7; return s == 0 ? 1.0f : s == 3 || s == 6 ? 0.86f : 0.62f; }      /* 3 3 2 */
static float LOW_(int l) { return l == L_BASS ? 28 : l == L_ARP2 ? 45 : l == L_LOOP ? 48 : l == L_TUNE ? 57 : l == L_ANS ? 50 : 52; }

/* the chord up, down, both, from the middle out, from the outside in, woven, or wandering; over one to four octaves */
static void t_arp(int l, int n, int st)
{
	const int o = 1 + (int)(DL(1) * 3.99f), K = npc * o + 1, ord = (int)(DL(0) * 6.99f), s = n & 15, k = 3 + (int)(DL(2) * 13.4f); int i, j = M[l].at;
	if (!euc((s + (int)X(K_ROLL) * 3) & 15, k, 16)) return;
	if (newchord && M[l].chord != chn) { M[l].chord = chn; if (ord < 5) j = 0; }
	switch (ord) {
	case 0: i = j % K; break; case 1: i = K - 1 - j % K; break; case 2: { const int p = 2 * K - 2; i = j % p; if (i >= K) i = p - i; break; }
	case 3: { const int q = j % K; i = K / 2 + (q & 1 ? -(q + 1) / 2 : q / 2); break; } case 4: { const int q = K - 1 - j % K; i = K / 2 + (q & 1 ? -(q + 1) / 2 : q / 2); break; }
	case 5: { const int q = j % (2 * K); i = q / 2 + (q & 1 ? 2 : 0); if (i >= K) i = 2 * K - 1 - i; if (i < 0) i = 0; break; }
	default: M[l].dir += R() < 0.5f ? 1 : -1; if (R() < 0.2f) M[l].dir += 2; if (M[l].dir < 0) M[l].dir = 1; if (M[l].dir >= K) M[l].dir = K - 2; i = M[l].dir; }
	M[l].at = j + 1; float m = tone(i < 0 ? 0 : i, LOW_(l)); if (DL(3) > 0.02f && R() < DL(3) * 0.4f) m += 12;
	play(l, m, 0.72f * acc8(s), st * 1.3f, 0);
}
/* Berlin: loops of sixteen, seven and five whose step lengths change places every few bars; a note swaps now and then */
static void t_berlin(int l, int n, int st)
{
	static const int8_t LO[3][16] = {{0, 7, 4, 7, 6, 7, 4, 2, 0, 7, 4, 7, 9, 7, 4, 6}, {0, 4, 7, 6, 4, 9, 7}, {0, -3, -1, 0, -3}}; static const uint8_t LN_2[3] = {16, 7, 5}, EV_[5] = {0, 16, 8, 4, 2};
	const int r = (int)X(K_ROLL), w = r % 3, ev = EV_[(int)(DL(0) * 4.99f)], b = n >> 4;
	if (M[l].len != 1000 + r) { M[l].len = 1000 + r; for (int i = 0; i < 16; i++) M[l].s[i] = r < 3 ? LO[w][i] : LO[w][(i * (1 + r % 5) + r / 3) % LN_2[w]]; }
	const int by = ev ? 1 + (b / ev + l) % 3 : 1; if (n % by) return;
	const int k = n / by, i = k % LN_2[w];
	if (DL(1) > 0.01f && k % 32 == 0 && k && R() < 0.25f + 1.2f * DL(1)) { static const int8_t C_[6] = {0, 2, 4, 7, 9, -3}; const int j = 1 + (int)(R() * (LN_2[w] - 1.01f)); M[l].s[j] = C_[(int)(R() * 5.99f)]; }
	if (DL(3) > 0.02f && b % 8 >= 8 - (int)(DL(3) * 3.4f) && (b / 8 + l) % 2) return;                  /* one sequence rests while the others go on */
	static const uint8_t AC[16] = {1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0}; const float a = AC[k & 15] ? 1 : 1 - 0.75f * DL(2); if (a < 0.4f && DL(2) > 0.85f) return;
	play(l, degm(M[l].s[i], LOW_(l) - (w == 0 ? 7 : 0)), 0.74f * a, st * by * 0.8f, 0);
}
/* two players, one figure of twelve: the second gets a step ahead little by little, and they lock for a moment */
static void t_pair(int l, int n, int st)
{
	static const int8_t F[12] = {0, 4, 1, 4, 3, 5, 1, 4, 7, 5, 3, 1}; const int r = (int)X(K_ROLL), few = 5 + (int)(DL(2) * 7.4f), L_ = 12;
	const int slide = 16 + (int)((1 - DL(0)) * 112), lock = 12 + (int)(DL(1) * 20); int i = n % L_; const float base = LOW_(l);
	if (M[l].x > 0 || M[l].lap > 0) {} 
	if (M[l].lap > 0) M[l].lap--; else { M[l].x += 1.0f / slide; if (M[l].x >= 1) { M[l].x = 0; M[l].at = (M[l].at + 1) % L_; M[l].lap = lock; if (r >= 0) { const int j = (int)(R() * 11.99f); M[l].q[j] = (int8_t)(M[l].q[j] ? 0 : R() < 0.5f ? 2 : -2); } } }
	const int k0 = (i * 5 + r) % L_; if (((k0 * 7) % 12) < few) play(l, degm(F[k0] + M[l].q[k0], base), 0.62f * (i % 3 == 0 ? 1.1f : 0.85f), st * 1.6f, 0);
	const float x = M[l].x; const int j = (i + M[l].at + (x > 0 ? 1 : 0)) % L_, k1 = (j * 5 + r) % L_; const float up = DL(3) < 0.33f ? 0 : DL(3) < 0.67f ? -12 : 12;
	if (((k1 * 7) % 12) < few) play(l, degm(F[k1] + M[l].q[k1], base) + up, 0.52f, st * 1.6f, x > 0 ? (int)((1 - x) * st * tick_s() * 48000) : 0);
}
/* a ground: one broken-chord figure over chords that walk */
static void t_ground(int l, int n, int st)
{
	static const int8_t F[6][8] = {{0, 2, 1, 2, 0, 2, 1, 2}, {0, 1, 2, 3, 4, 3, 2, 1}, {0, 1, 2, 1, 2, 3, 2, 3}, {0, 3, 0, 3, 0, 3, 0, 3}, {0, 2, 3, 4, 3, 2, 3, 2}, {4, 3, 2, 1, 0, 1, 2, 3}};
	if (M[l].chord != chn) { M[l].chord = chn; M[l].at = 0; if (R() < DL(0)) M[l].dir = (int)(R() * 5.99f); else if (DL(0) < 0.02f) M[l].dir = (int)X(K_ROLL) % 6; }
	const int i = M[l].at++, s = n & 7; if (DL(3) > 0.02f && (n >> 3) % 4 == 3 && s >= 8 - (int)(DL(3) * 6.4f)) return;
	const float v = (i & 3) == 0 ? 0.72f : 0.72f - 0.36f * DL(1), m = tone(F[M[l].dir % 6][i & 7], LOW_(l) - 5);
	play(l, m, v, st * 1.25f, 0); if (DL(2) > 0.02f && (i & 1) == 0 && h(l, i & 7, 3) < DL(2)) { const float t = nearest(m + 4); if (t > m) play(l, t, v * 0.7f, st * 1.25f, 0); }
}
/* adding up: three notes, then four, then five, and back again */
static void t_add(int l, int n, int st)
{
	const int most = 5 + (int)(DL(0) * 7.4f), rep = 1 + (int)(DL(1) * 3.4f); (void)n;
	if (M[l].len < 3 || M[l].len > 12) { M[l].len = 3; M[l].at = 0; M[l].dir = 1; M[l].lap = 0; }
	if (M[l].at >= M[l].len + (M[l].g[0] ? 2 : 0)) { M[l].at = 0; if (++M[l].lap >= rep) { M[l].lap = 0; M[l].len += M[l].dir; if (M[l].len >= most) M[l].dir = -1; if (M[l].len <= 3) { M[l].dir = 1; M[l].next++; } } M[l].g[0] = R() < DL(2) * 0.7f; }
	const int i = M[l].at++; if (i >= M[l].len) return;
	const int d = (int)(h(l, i, 1 + (int)(M[l].next & 3)) * 5.99f), last = i == M[l].len - 1; play(l, tone(d, LOW_(l) - 2), i == 0 ? 0.74f : 0.5f, st * (last ? 1.2f + 3 * DL(3) : 1.2f), 0);
}
/* a plain slow tune in the key: say it, say it again, go somewhere else, come home */
static void t_dungeon(int l, int n, int st)
{
	static const uint8_t RY[5][8] = {{4, 4, 4, 4, 8, 8, 0, 0}, {6, 2, 8, 6, 2, 8, 0, 0}, {8, 4, 4, 8, 8, 0, 0, 0}, {4, 2, 2, 8, 4, 4, 8, 0}, {12, 4, 12, 4, 0, 0, 0, 0}};
	if (n < M[l].next) return;
	if (M[l].len == 0 || M[l].at >= M[l].len) {      /* a phrase is over: the next one, after a while */
		if (M[l].len && !M[l].dir) { M[l].dir = 1; M[l].next = ((n + 15) & ~15) + 16 * (int)(DL(2) * 3.4f + 0.3f); return; }
		M[l].dir = 0; const int p = M[l].lap++ & 3; const uint8_t *y = RY[((int)X(K_ROLL) + (p == 2)) % 5]; int d = 0;
		if (p == 0 || p == 2 || R() < DL(3) * 0.6f) { const int top_ = SC[cs_][0] > 5 ? 7 : 5; d = p == 2 ? 4 : (int)(h(l, M[l].lap >> 2, 5) * 2.99f) * 2; int c = 0; for (; c < 8 && y[c]; c++) { M[l].s[c] = (int8_t)d; const float u = R(); d += u < 0.36f ? -1 : u < 0.66f ? 1 : u < 0.80f ? 0 : u < 0.9f ? 2 : -3; if (d > top_ + 2) d -= 3; if (d < -2) d += 3; } M[l].s[c - 1] = (int8_t)(p == 2 ? (R() < 0.5f ? 4 : 1) : 0); if (p == 2) M[l].g[1] = 1; }
		int c = 0; for (; c < 8 && y[c]; c++) M[l].g[2 + c] = (int8_t)y[c]; M[l].len = c; M[l].at = 0; if (tk < hush_until) return;
	}
	const int i = M[l].at++, g = M[l].g[2 + i], long_ = i == M[l].len - 1; if (!long_ && (n + i) % 2 && h(l, i, 9) > 0.35f + DL(0)) { M[l].next = n + g; return; }
	const float m = degm(M[l].s[i], LOW_(l) - 4), v = i == 0 ? 0.66f : 0.56f; M[l].next = n + g; play(l, m, v, st * g * 0.96f, 0);
	if (DL(1) > 0.02f && h(l, i, 11) < DL(1)) play(l, m - 5 - (SC[cs_][0] > 5 && ab(nearest(m - 7) - (m - 7)) < 0.5f ? 2 : 0), v * 0.55f, st * g * 0.96f, 0);
}
/* liquid: the root pushes, its fifth lifts, and a step leads into the next */
static void t_roll(int l, int n, int st)
{
	const int s = n & 15, odd = n >> 4 & 1; float m = -1, v = 0.82f, len = 3; const float r = fold((float)croot, LOW_(l)); if (DL(3) > 0.02f && (n >> 4) % 4 == 3 && s > 15 - (int)(DL(3) * 12)) return;
	if (s == 0) m = r, len = 5; else if (s == 10 && !odd) m = r, len = 4; else if (s == 6 && odd) m = r + pc_[npc > 2 ? 2 : 1], v = 0.66f; else if (s == 14 && odd && R() < 0.25f + DL(1)) m = r + (R() < 0.5f ? 2 : -2), v = 0.6f, len = 2;
	else if ((s == 3 || s == 8 || s == 13) && h(l, (n & 63), 4) < DL(0) * 0.7f) m = r, v = 0.44f, len = 1.4f;
	if (m < 0) return; if (s && R() < DL(2) * 0.4f) m += 12; play(l, m, v, st * len, 0);
}
/* the root, held; struck again now and then, and let go before the chord changes */
static void t_root(int l, int n, int st)
{
	static const uint8_t EV_[5] = {0, 32, 16, 8, 4}; const int ev = EV_[(int)(DL(0) * 4.99f)]; (void)n;
	const long gap = (long)(DL(2) * 0.6f * clen), left = cleft - gap; const int first = M[l].chord != chn; if (!first && (!ev || (cage / st) % ev)) { if (DL(3) > 0.02f && cleft <= st * 2 && cleft > st && R() < DL(3)) play(l, fold((float)croot, LOW_(l)) + (R() < 0.5f ? 7 : 10), 0.5f, st, 0); return; }
	M[l].chord = chn; if (left < st) return; const float r = fold((float)croot, LOW_(l)), len = (float)(ev && ev * st < left ? ev * st : left);
	play(l, !first && R() < DL(1) ? r + 7 : r, first ? 0.82f : 0.62f, len * 0.94f, 0);
}
/* a loop of an odd length: it never sits on the bar the same way twice, and one note changes each time round */
static void t_kilter(int l, int n, int st)
{
	static const uint8_t LN[6] = {5, 7, 9, 11, 13, 17}; const int L_ = LN[(int)(DL(0) * 5.99f)], i = n % L_, span = 3 + (int)(DL(3) * 7); const int r = (int)X(K_ROLL);
	if (M[l].len != 2000 + r) { M[l].len = 2000 + r; for (int k = 0; k < 17; k++) M[l].s[k] = (int8_t)(h(l, k, 1) * 10); }
	if (i == 0 && R() < DL(2)) M[l].s[(int)(R() * (L_ - 0.01f))] = (int8_t)(R() * 9.99f);
	if (i && h(l, i, 2) > 0.12f + DL(1) * 0.9f) return; play(l, tone(M[l].s[i] % span, LOW_(l) - 3), i == 0 ? 0.74f : 0.42f + 0.22f * h(l, i, 6), st * 1.7f, 0);
}
/* it waits until the tune has stopped, and says the end of it again: lower, slower, or upside down */
static void t_answer(int l, int n, int st)
{
	(void)n; if (M[l].len > 0) { if (tk < M[l].next) return; const int i = M[l].at++; play(l, (float)M[l].s[i], 0.6f - 0.03f * i, M[l].g[i] * 6.0f, 0); M[l].next = tk + M[l].g[i] * 6; if (M[l].at >= M[l].len) M[l].len = 0; return; }
	const int c = ear_.n; if (c < 2 || ear_.said == c) return; const long last = ear_.at[(c - 1) & 15]; const int wait = 24 + (int)(DL(1) * 168); if (tk - last < wait || (tk % 24)) return;
	ear_.said = c; if (R() > 0.15f + DL(0)) return; const int k = c < 3 ? 2 : 2 + (int)(R() * 2.99f), n0 = c < k ? c : k; const float slow = 1 + DL(2) * 1.6f; const float m0 = ear_.m[(c - n0) & 15]; int cnt = 0;
	for (int i = 0; i < n0; i++) { const int q = (c - n0 + i) & 15; float m = ear_.m[q]; if (DL(3) > 0.5f) m = nearest(2 * m0 - m); while (m > 67) m -= 12; if (cnt == 0 || 1) m = nearest(m); const long d = i < n0 - 1 ? ear_.at[(c - n0 + i + 1) & 15] - ear_.at[q] : 96; float g = d * slow / 6; M[l].s[cnt] = (int8_t)m; M[l].g[cnt++] = (int8_t)cl(g, 2, 32); }
	M[l].len = cnt; M[l].at = 0; M[l].next = tk + 1;
}
/* the bass goes down a step at a time under whatever is held */
static void t_sink(int l, int n, int st)
{
	static const uint8_t EV_[4] = {32, 16, 8, 4}; const int ev = EV_[(int)(DL(1) * 3.99f)], deep = 4 + (int)(DL(0) * 4.4f); if (n % ev) return; const int i = n / ev % deep;
	const float r = fold((float)croot, LOW_(l) + 5), m = DL(2) > 0.5f ? r - i : r + degm(-i, 48) - degm(0, 48); play(l, m, 0.78f, st * ev * 0.9f, 0);
	if (DL(3) > 0.02f && R() < DL(3)) play(l, nearest(m + 19), 0.4f, st * ev * 0.5f, (int)(st * ev * 0.5f * tick_s() * 48000));
}
/* a chord struck off the beat, for the echo to carry on */
static void t_stab(int l, int n, int st)
{
	static const uint8_t AT_[6][2] = {{4, 12}, {6, 14}, {2, 10}, {10, 10}, {7, 14}, {3, 11}}; const uint8_t *a = AT_[(int)X(K_ROLL) % 6]; const int s = n & 15, k = 1 + (int)(DL(0) * 3.4f); const int first = s == a[0], two = s == a[1];
	const int again = DL(2) > 0.02f && ((s == a[0] + 3 || s == ((a[1] + 3) & 15)) && R() < DL(2) * 0.5f); if ((!first && !two && !again) || R() < DL(1) * 0.8f) return;
	const int inv = (int)(R() * (0.4f + DL(3) * 3)); for (int i = 0; i < k; i++) play(l, tone(i + inv, LOW_(l)), (again ? 0.36f : 0.6f) * (i ? 0.85f : 1), st * 1.5f, i * 180);
}
/* a strum that falls like a ball: closer and closer together, softer and softer */
static void t_fall(int l, int n, int st)
{
	static const uint8_t EV_[5] = {64, 32, 24, 16, 8}; const int ev = EV_[(int)(DL(1) * 4.99f)], k = 4 + (int)(DL(0) * 12), dir = (int)(DL(3) * 2.99f); if ((n + (int)X(K_ROLL) * 3) % ev) return; float t = 0, g = st * tick_s() * 48000 * 1.9f; const float q = 0.95f - 0.28f * DL(2);
	for (int i = 0; i < k; i++) { const int j = dir == 0 || (dir == 1 && (n / ev & 1)) ? k - 1 - i : i; play(l, tone(j, LOW_(l) - 4), 0.72f * ex2(-0.11f * i), st * 2.5f, (int)t); t += g; g *= q; if (g < 900) g = 900; }
}
/* the owner's own loops at 102, as they were played: a bass of 129.3 sixteenths and a flute of 160. They drift past each other, and that's the point */
static void t_own(int l, int which)
{
	const float L_ = which ? 160 : 129.3f, dt = 1.0f / 12, sh = (float)(((G.root - 45) % 12 + 18) % 12 - 6) + (which ? 0 : 0);
	if (M[l].len != 3000 + which + 2 * (int)X(K_ROLL)) { M[l].len = 3000 + which + 2 * (int)X(K_ROLL); M[l].f = which ? L_ - 77.7f : 0; if (X(K_ROLL) > 0) M[l].f = h(l, 1, 7) * (L_ - 1); }
	const float a = M[l].f, b = a + dt; const int nn = which ? NOF : NOB;
	for (int i = 0; i < nn; i++) { const float at = (which ? OF[i].at : OB[i].at) * 0.1f; if (at < a || at >= b) continue; const float len = (which ? OF[i].len : OB[i].len) * 0.1f, v = mix((which ? OF[i].v : OB[i].v) / 127.0f, 0.66f, DL(1)); if (h(l, i, 8) > 0.1f + DL(0) * 0.95f) continue; play(l, (which ? OF[i].m : OB[i].m) + sh, v, len * 12 * (1 - 0.6f * DL(2)), 0); }
	M[l].f = b >= L_ ? b - L_ : b;
}

/* ---- the bench's own tune and rhythm makers, one of each at a time ---- */
static struct { int l, mod, n; long at0; } bt = {-1, 0, -1, 0}, br = {-1, 0, -1, 0};
static int playing_for;                 /* the line whose maker is at work */
static void clock_for(int n, int st, int fresh) { stepn = n; stepf = (float)(tk % st) / st; newstep = fresh; stepms = st * tick_s() * 1000; }
static int cx_sing_(int w, float vel, float midi, float steps)
{
	int l = bt.l < 0 ? playing_for : bt.l; float m = midi; if (w && l != L_ANS && (int)lp_[L_ANS][K_TRICK] == 21 && is_in(L_ANS)) { play(L_ANS, m, vel * 1.05f, (steps > 0 ? steps : 3) * STEPT[(int)X(K_STEP)], 0); return 1; } if (l == L_BASS && !w) m -= 12; if (l != L_BASS && w && m < 45) m += 12;
	play(l, m, vel * 1.05f, (steps > 0 ? steps : 3) * STEPT[(int)X(K_STEP)], 0); return 1;
}
static int cx_hit_(int lane, float vel, int who)
{
	const int l = br.l; if (l < 0) return 1; if (who > 20 && who < 25) return 1;                   /* (the skins of the owner's fills: no toms elsewhere) */
	static const uint8_t RO[5] = {0, 1, 3, 5, 5}; int ro = RO[lane < 0 || lane > 4 ? 3 : lane]; if (lane == 1 && vel < 0.45f) ro = 2; strike(l, ro, vel, 0); return 1;
}
static void bench_tune(int l, int k, int st)
{
	const int n = (int)(tk / st), fresh = tk % st == 0;
	if (bt.l != l || bt.mod != k) { if (bt.l >= 0 && bt.l != l && is_in(bt.l) && X(K_TRICK) == lp_[bt.l][K_TRICK]) return; bt.l = l; bt.mod = k; G.mod[NOTE] = k; ln.n = ln.i = 0; nidx = 0; clock_for(n, st, fresh); var[NOTE] = 3 + (int)X(K_ROLL) % 4; if (NT[k].on) NT[k].on(); }
	var[NOTE] = (int)X(K_ROLL) % 7; for (int i = 0; i < 4; i++) P[NOTE][i] = DL(i); clock_for(n, st, fresh);
	hush = tk < hush_until ? 2 : 0;
	if (NT[k].run) NT[k].run(P[NOTE]); else if (fresh && NT[k].next && (n & 1 ? h(l, n & 15, 12) < 0.55f : h(l, n & 15, 12) < 0.85f)) { const float m = NT[k].next(n & 3); if (m >= 0) play(l, l == L_BASS ? m - 12 : m, 0.7f * acc8(n), st * 1.6f, 0); }
	hush = 0;
}
static void bench_rhythm(int l, int k, int st)
{
	const int n = (int)(tk / st), fresh = tk % st == 0;
	if (br.l != l || br.mod != k) { br.l = l; br.mod = k; clock_for(n, st, fresh); var[RHY] = (int)X(K_ROLL) % 7; if (RT[k].on) RT[k].on(); }
	var[RHY] = (int)X(K_ROLL) % 7; for (int i = 0; i < 4; i++) P[RHY][i] = DL(i); clock_for(n, st, fresh); if (fresh) RT[k].run(P[RHY]);
}
/* those that keep their own time run every two milliseconds, not on the steps */
static int own_time(int k) { return k == 3 || k == 4 || k == 6 || k == 7 || k == 11; }

/* ================================================================ tricks for drums */
static void d_two(int l, int n)          /* liquid's two-step, with its ghosts, and a fill every eighth bar */
{
	const int s = n & 15, b = n >> 4; if (b % 8 == 7 && s >= 12 && DL(2) > 0.02f) { if (R() < 0.35f + DL(2) * 0.6f) strike(l, s & 1 ? 2 : 1, 0.32f + 0.13f * (s - 12), 0); if (s == 12) strike(l, 0, 0.7f, 0); return; }
	if (s == 0 || s == (b % 4 == 3 ? 13 : 10)) strike(l, 0, s ? 0.78f : 0.9f, 0); if (s == 4 || s == 12) strike(l, 1, 0.8f, 0);
	if ((s == 7 || s == 9 || s == 15) && R() < DL(0)) strike(l, 2, 0.18f + 0.12f * R(), 0);
	const float hv = s & 1 ? 0.22f + 0.05f * R() : (s & 3) == 2 ? 0.42f : 0.32f; if (h(l, s, 1) < 0.1f + DL(1) * 0.95f && s != 14) strike(l, 3, hv, 0); if (s == 14 && b & 1 && DL(3) > 0.02f) strike(l, 4, 0.25f + 0.25f * DL(3), 0);
}
static void d_cells(int l, int n)        /* the power violence song: count, blast, d-beat, sludge, stops */
{
	const int s = n & 15, open_ = DL(3) > 0.5f; const float hv = 0.2f + 0.4f * DL(2); char c = cell; if (c == 'B' && DL(0) < 0.15f) c = 'D';
	switch (c) {
	case 'C': if (!(s & 3)) strike(l, 3, hv + 0.15f, 0); if (s == 14) strike(l, 1, 0.5f, 0); break;
	case 'B': { const int by = DL(0) > 0.6f ? 1 : 2; if (s % by == 0) strike(l, s / by & 1 ? 1 : 0, s / by & 1 ? 0.6f : 0.74f, 0); if (!(s & 1)) strike(l, 3, hv * 0.8f, 0); if (s == 0) strike(l, open_ ? 4 : 3, 0.5f, 0); break; }
	case 'D': if (s == 0 || s == 8 || s == 10) strike(l, 0, 0.82f, 0); if (s == 4 || s == 12) strike(l, 1, 0.78f, 0); if (!(s & 1)) strike(l, 3, hv, 0); break;
	case 'S': if (s == 0 || s == 11) strike(l, 0, 0.92f, 0); if (s == 8) strike(l, 1, 0.86f, 0); if (!(s & 3)) strike(l, open_ ? 4 : 3, hv, 0); break;
	case 'T': if (s == 0 || s == 6) { strike(l, 0, 0.92f, 0); strike(l, 1, 0.7f, 0); } break;
	default: if (s == 0) { strike(l, 0, 0.9f, 0); strike(l, 4, 0.5f, 0); } }
	if (DL(1) > 0.02f && (n >> 4) % 4 == 3 && s > 11 && c != 'T' && c != 'X' && R() < DL(1)) strike(l, 2, 0.3f, 0);
}
static void d_march(int l, int n)        /* the dungeon's procession: a low drum, its answer, a roll before it begins again */
{
	const int s = n & 15, b = n >> 4 & 3; if (DL(3) > 0.02f && b == 3 && s < (int)(DL(3) * 12) && s) return;
	if (s == 0) strike(l, 0, 0.88f, 0); if (s == 8 && h(l, b, 1) < 0.2f + DL(0)) strike(l, 0, 0.62f, 0); if ((s == 6 || s == 14) && h(l, s + b * 16, 2) < DL(1)) strike(l, 2, 0.4f, 0); if (s == 12 && (b & 1)) strike(l, 1, 0.55f, 0);
	if (b == 3 && s > 11 && DL(2) > 0.02f && R() < DL(2)) strike(l, 2, 0.16f + 0.08f * (s - 11), 0);
}
static void d_clap(int l, int n)         /* clapping: one pattern of twelve against itself, moved on by one every so often */
{
	static const uint8_t W[12] = {1, 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0}; static const uint8_t EV_[4] = {8, 4, 2, 1}; const int ev = EV_[(int)(DL(0) * 3.99f)], i = n % 12, by = n / 12 / ev % 12;
	if (DL(3) > 0.02f && n / 12 % 8 >= 8 - (int)(DL(3) * 3.4f)) return; if (W[i]) strike(l, 1, i == 0 ? 0.6f : 0.42f, 0); if (W[(i + by) % 12] && h(l, i, 1) < 0.1f + DL(2)) strike(l, 3, 0.42f, 0); if (i == 0 && DL(1) > 0.02f) strike(l, 0, 0.3f + 0.5f * DL(1), 0);
}
static void d_sparse(int l, int n)       /* half time: a kick, a brush, ghosts, and room between them */
{
	const int s = n & 15, b = n >> 4; const int late = (int)(DL(2) * 1100); if (DL(3) > 0.02f && b % 4 == 3 && s > 15 - (int)(DL(3) * 13)) return;
	if (s == 0) strike(l, 0, 0.84f, 0); if (s == 8) strike(l, 1, 0.66f, late); if ((s == 7 || s == 10) && h(l, s + (b & 3) * 16, 1) < DL(0) * 0.8f) strike(l, 0, 0.55f, 0); if ((s & 1) && h(l, s + (b & 1) * 16, 2) < DL(1) * 0.55f) strike(l, 2, 0.2f + 0.1f * R(), late); if (!(s & 3) && s && h(l, s, 3) < 0.2f + DL(0)) strike(l, 3, s & 4 ? 0.36f : 0.24f, late);
}
static void d_broken(int l, int n)       /* a break cut into quarters, which come back in another order */
{
	static const uint8_t KI[2][16] = {{9, 0, 8, 0, 0, 0, 0, 0, 0, 0, 8, 7, 0, 0, 0, 0}, {9, 0, 8, 0, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0}}, SN[2][16] = {{0, 0, 0, 0, 8, 0, 0, 3, 0, 3, 0, 0, 8, 0, 0, 3}, {0, 0, 0, 0, 8, 0, 0, 3, 0, 3, 0, 0, 0, 0, 8, 0}};
	const int s = n & 15, b = n >> 4, q = s >> 2; if (s == 0) for (int i = 0; i < 4; i++) M[l].s[i] = (int8_t)(R() < DL(0) * 0.8f ? (int)(R() * 3.99f) : i); if (DL(3) > 0.02f && b % 4 == 3 && s >= 16 - (int)(DL(3) * 8.4f)) return;
	const int t = M[l].s[q] * 4 + (s & 3), o = b & 1; if (KI[o][t]) strike(l, 0, KI[o][t] * 0.1f, 0); if (SN[o][t]) strike(l, SN[o][t] > 5 ? 1 : 2, SN[o][t] * 0.1f, 0); if (!(s & 1) && h(l, s, 1) < 0.15f + DL(2)) strike(l, 3, s & 2 ? 0.4f : 0.28f, 0);
	if (DL(1) > 0.02f && (s == 14 || s == 6) && R() < DL(1) * 0.5f) for (int i = 1; i < 4; i++) strike(l, 2, 0.34f - 0.07f * i, (int)(i * 4 * tick_s() * 48000));
}
static void d_dub(int l, int n)          /* one drop: nothing on one, everything on three */
{
	const int s = n & 15, b = n >> 4; const int out_ = DL(2) > 0.02f && b % 8 >= 8 - (int)(DL(2) * 4.4f); if (s == 8 && !out_) { strike(l, 0, 0.88f, 0); strike(l, 1, 0.6f, 0); } if ((s & 3) == 2 && h(l, s, 1) < 0.1f + DL(0)) strike(l, 3, 0.4f, 0); if ((s & 3) == 3 && h(l, s, 2) < DL(0) * 0.6f) strike(l, 3, 0.2f, 0); if ((s == 7 || s == 11 || s == 13) && R() < DL(1) * 0.6f) strike(l, 2, 0.24f, 0);
	if (b % 4 == 3 && s > 11 && R() < DL(3) * 0.8f) strike(l, s & 1 ? 2 : 1, 0.3f + 0.08f * (s - 12), 0);
}
static void d_hats(int l, int n)         /* hats and ghosts, and nothing under them */
{
	const int s = n & 15, k = 2 + (int)(DL(0) * 13); if (DL(3) > 0.02f && (n >> 4) % 4 == 3 && s >= 16 - (int)(DL(3) * 12)) return; if (euc((s + (int)X(K_ROLL)) & 15, k, 16)) strike(l, 3, 0.5f * acc8(s + 2), 0); if (R() < DL(1) * 0.22f) strike(l, 2, 0.2f + 0.12f * R(), 0); if (s == 10 && h(l, n >> 4 & 3, 2) < DL(2)) strike(l, 4, 0.36f, 0);
}
static void d_holes(int l, int n)        /* it plays where the other kit doesn't */
{
	const int s = n & 15; const long since = tk - struck_at[l == L_KIT ? L_KIT2 : L_KIT]; if (since < 12 + (int)((1 - DL(1)) * 30)) return; if (DL(3) > 0.02f && (n >> 4 & 3) == 3 && s < (int)(DL(3) * 16)) return; if (R() > 0.1f + DL(0) * 0.8f) return;
	const float u = R(); strike(l, u < 0.4f + 0.4f * DL(2) ? 2 : u < 0.8f ? 3 : 5, 0.28f + 0.3f * R(), 0);
}
static void d_ticks(int l, int n)        /* a counter: clicks that come in clumps, then none for a while */
{
	(void)n; if (M[l].next > 0) { M[l].next--; return; } if (R() < DL(3) * 0.02f) { M[l].next = 8 + (int)(R() * 40); return; } const float p = 0.02f + 0.5f * DL(0) * DL(0) + (M[l].lap > 0 ? 0.5f * DL(1) : 0); if (M[l].lap > 0) M[l].lap--; if (R() > p) return; if (R() < DL(1) * 0.4f) M[l].lap = 3 + (int)(R() * 5); const float u = R(); strike(l, u < DL(2) ? (u < DL(2) * 0.3f ? 0 : 1) : R() < 0.5f ? 3 : 2, 0.2f + 0.5f * R() * R(), (int)(R() * 900));
}
static void d_own(int l, int n)          /* the owner's own drums at 102, five bars of them, without their toms */
{
	static const uint8_t KI[] = {2, 5, 11, 13, 19, 21, 26, 29, 34, 37, 43, 45, 50, 53, 58, 61, 66, 71, 75, 77}, SN[] = {1, 9, 16, 25, 33, 41, 49, 57, 64, 72}, HH[] = {0, 1, 3, 4, 5, 7, 8, 9, 11, 12, 13, 15, 16, 17, 23, 24, 25, 27, 28, 30, 31, 32, 35, 36, 37, 39, 40, 41, 44, 46, 48, 49, 51, 52, 53, 55, 56, 57, 59, 61, 62, 66, 67, 68, 69, 71, 72, 73, 75, 76, 77, 79}, OH[] = {19, 65, 68};
	const int s = n % 80; if (s % 16 == 0) M[l].dir = R() < DL(2) * 0.6f; if (M[l].dir) { if (s % 16 == 0) strike(l, 0, 0.6f, 0); return; } const int late = (int)((s & 1) * DL(3) * 0.4f * 12 * tick_s() * 48000);
	for (unsigned i = 0; i < sizeof KI; i++) if (KI[i] == s) strike(l, 0, i % 3 ? 0.70f : 0.86f, late); for (unsigned i = 0; i < sizeof SN; i++) if (SN[i] == s) strike(l, 1, 0.74f, late); if (s == 60) strike(l, 2, 0.4f, late);
	for (unsigned i = 0; i < sizeof HH; i++) if (HH[i] == s && h(l, s, 3) < 0.05f + DL(0)) strike(l, 3, s & 1 ? 0.3f : 0.46f, late); for (int i = 0; i < 3; i++) if (OH[i] == s && DL(1) > 0.02f) strike(l, 4, 0.2f + 0.3f * DL(1), late);
}

/* ================================================================ pads: up to four voices that move as little as they can */
static struct { int note[4], on[4]; long next, gapat; int chord, again; float open, gate, sw; } PAD_;
static int most_(float snd) { return snd >= 100 && snd < 200 ? 3 : 4; }      /* how many voices a pad has */
static int pad_snd(void) { const int s = (int)lp_[L_PAD][K_SND]; return s >= 0 && (s < 200 || (s >= 600 && s < 700) || (s >= 902 && s < 910)); }
static void pad_voice(int i, float m) { const int l = L_PAD; if (PAD_.on[i]) put(l, 3, i, 0, 0, 0, at_); PAD_.on[i] = 0; if (m > 0 && !quiet_(l)) { PAD_.note[i] = (int)m; PAD_.on[i] = 1; put(l, 2, i, m, 0.62f, 0, at_ + 60); } }
static void pad_off(void) { for (int i = 0; i < 4; i++) if (PAD_.on[i]) pad_voice(i, 0); }
static void pad_chord(int k, float wide, int colour)
{
	const int l = L_PAD; const float lo = 45 + 12 * 0; float to[4]; const int most = most_(X(K_SND)); if (k > most) k = most; if (k < 1) k = 1;
	for (int i = 0; i < k; i++) { to[i] = tone(i == 0 ? 0 : i, lo); if (i && !colour && npc > 3 && i == 3) to[i] = tone(npc, lo); if (wide > 0.02f && (i == 1 || i == 3)) to[i] += h(l, i + chn % 4, 3) < wide ? 12 : 0; if (i == 0 && wide > 0.55f) to[i] -= 12; }
	int used[4] = {0};
	for (int i = 0; i < 4; i++) {                   /* a voice that can stay stays */
		if (i >= k) { if (PAD_.on[i]) pad_voice(i, 0); continue; }
		int b = -1; float bd = 99; for (int j = 0; j < k; j++) if (!used[j]) { const float d = PAD_.on[i] ? ab(to[j] - PAD_.note[i]) : j; if (d < bd) { bd = d; b = j; } } used[b] = 1; if (!PAD_.on[i] || (int)to[b] != PAD_.note[i] || PAD_.again) pad_voice(i, to[b]);
	}
	PAD_.again = 0;
}
static void pad_tick(void)
{
	const int l = L_PAD, tr = (int)X(K_TRICK), k = 1 + (int)(DL(0) * 3.4f); if (!pad_snd()) return; if (quiet_(l)) { pad_off(); PAD_.again = 1; return; }
	const int st = STEPT[(int)X(K_STEP)]; const int fresh = PAD_.chord != chn || PAD_.again; float g = 1;
	if (tr == 3) {                                  /* swells: a chord comes up, goes, and nothing for a moment */
		const long len = 192L << (int)(DL(1) * 2.99f), p = tk % len; const float up = 0.5f * (1 - 0.8f * DL(2)), x = (float)p / len; g = x < up ? x / up : x < 2 * up ? 2 - x / up : 0; g = g * g * (3 - 2 * g); if (p == 0 || (fresh && g > 0.02f && g < 0.4f) || PAD_.again) { PAD_.chord = chn; pad_chord(k, DL(3), 1); }
	} else {
		if (fresh) { PAD_.chord = chn; pad_chord(k, DL(3), 1); PAD_.next = tk + 192; }
		const float gap = tr == 4 ? 0 : DL(2); if (gap > 0.02f && cleft < (long)(gap * 0.7f * clen)) g = 0;          /* a breath before the next one */
		if (tr == 2 && tk >= PAD_.next && g > 0) {            /* one voice at a time moves to a note next to it */
			static const short EV_[5] = {768, 384, 192, 144, 96}; PAD_.next = tk + EV_[(int)(DL(1) * 4.99f)]; const int i = (int)(R() * (k - 0.01f)) % (k > most_(X(K_SND)) ? most_(X(K_SND)) : k); if (PAD_.on[i]) { int m = PAD_.note[i]; const int by = R() < 0.5f ? 1 : -1; const int8_t *s = SC[cs_]; for (int q = 0; q < 4; q++) { m += by; const int pc = ((m - G.root) % 12 + 12) % 12; int ok = 0; for (int j = 0; j < s[0]; j++) ok |= s[1 + j] == pc; if (ok) break; } int clash = 0; for (int j = 0; j < 4; j++) clash |= j != i && PAD_.on[j] && ab(PAD_.note[j] - m) < 1.5f; if (!clash && m > 40 && m < 77) pad_voice(i, (float)m); }
		}
		if (tr == 4) { static const uint8_t PT[4] = {0x92, 0xB5, 0x55, 0xDA}; const int s = (int)(tk / st) & 7; const int o = PT[(int)(DL(1) * 3.99f)] >> (7 - s) & 1; const float x = (float)(tk % st) / st; g = o ? 1 : 1 - DL(2); if (o && x > 0.7f) g = 1 - DL(2) * (x - 0.7f) * 2; }      /* chopped */
	}
	if (tk < hush_until) g = 0; PAD_.sw = g;
}
/* ---- what sounds all the time is moved, so that it never just stays ---- */
static float airg[2], airc[2];          /* the pad line's and the noise line's level now, and its colour */
static void air_move(int l, int w)
{
	const int tr = (int)X(K_TRICK); const float deep = DL(0); float g = 1, c = 0.5f; const int bars = 1 << (3 - (int)(DL(1) * 3.99f)); const float x = (float)(tk % (192L * bars)) / (192 * bars);
	const float s = 0.5f - 0.5f * sin_u((u32)(x * 4294967040.0f) + 0x40000000u);
	switch (tr) {
	case 1: g = 1 - deep * (1 - s); c = 0.5f + (s - 0.5f) * DL(3); break;                          /* a tide */
	case 2: { if (tk % (48 * bars) == 0) { M[l].x = R(); } M[l].f += (M[l].x - M[l].f) * 0.02f; g = 1 - deep * (1 - M[l].f); c = 0.5f + (M[l].f - 0.5f) * DL(3) * 1.4f; break; }      /* gusts */
	case 3: { const float k = kickage / (0.08f + 0.5f * (1 - DL(1))); g = 1 - deep * (k < 1 ? 1 - k : 0); c = 0.5f + 0.5f * DL(3) * (k < 1 ? -(1 - k) : 0); break; }      /* it makes room for the kick */
	case 4: g = tk < hush_until || !(want_[L_KIT] > 0.5f) ? 1 : 1 - deep; c = 0.5f + (tk < hush_until ? 0.4f : 0) * DL(3); break;                             /* it fills the pauses */
	case 5: { const int st = STEPT[(int)X(K_STEP)], q = (int)(tk / st) & 7; g = q == 0 || q == 3 || q == 6 ? 1 : 1 - deep; c = 0.5f + (q == 0 ? 0.4f : 0) * DL(3); break; }      /* chopped, three three two */
	}
	if (tr == 6) { const float to = tk < busy_ ? 1 - deep : 1; M[l].x += (to - M[l].x) * (to > M[l].x ? 0.004f + 0.02f * DL(1) : 0.03f); g = M[l].x; c = 0.5f + (M[l].x - 0.6f) * DL(3); }      /* under the tune: it comes up where the tune rests */
	if (DL(2) > 0.02f && tr < 3 && (tk / 192) % (4 * bars) >= (long)(4 * bars * (1 - 0.5f * DL(2)))) g = 0;             /* and stays away for a while */
	if (tk < hush_until && tr != 4 && !X(K_ALWAYS)) g *= 0.5f; airg[w] = g; airc[w] = cl(c + X(K_TONE), 0, 1);
}

/* ================================================================ the players */
static struct { float p[4], e[5], bri, low, ech, rom, amt, col, gain_; } sl[4];       /* the bench's four places as they are asked to be */
static signed char kitof[4]; static int kitk = -1, turned_;
static struct { long due; int8_t kind, who; float a, b, c; } BQ[64];
static long bms;                        /* ms since the start, on the bench's side */
#ifdef CX_DEVICE                         /* (one: one speaker, so every sum is one; the sends at 12 kHz with what our own players make) */
static long bqn; static int one, due_ = 1, sent_; int gl_out_is_mono(void);
#else
enum { one = 0, due_ = 1 };
#endif
static void bput(int wait, int kind, int who, float a, float b, float c) { for (int i = 0; i < 64; i++) if (BQ[i].kind < 0) { BQ[i].due = bms + wait / 48; BQ[i].kind = (int8_t)kind; BQ[i].who = (int8_t)who; BQ[i].a = a; BQ[i].b = b; BQ[i].c = c;
#ifdef CX_DEVICE
	if (BQ[i].due < bqn) bqn = BQ[i].due;
#endif
	return; } }
static float dbx(float d) { return ex2(d * 0.1660964f); }
#define TO_GLAG 0.30f                   /* the bench's levels in Glag's mix */
static float bnow[4], tnow;             /* what each of them takes now, hundredths of the SP-1's processor */
static float capin[N]; static int cappos;
static float bo[4][N];
static struct { float pan, far, snd, l, r; } pl_[4] = {{0, 0, 0, 1, 1}, {0, 0, 0, 1, 1}, {0, 0, 0, 1, 1}, {0, 0, 0, 1, 1}};      /* where each of its four is */
static int step16;                      /* a sixteenth has begun since the last block */
static int bench_on(void) { return G.mod[VOX] || G.mod[ANS] || G.mod[HIT] || G.mod[AIR]; }
static float hear24[N], lightd[N], hearp_, hear_w;       /* (hear_w: how much of what isn't a drum) */ static int benchl = -1, lightl[2];
static float fader_(int l) { const float g = dbx(X(K_DB) + gp[G_LEVEL]); return X(K_OFF) ? 0 : 1 / (g < 0.03f ? 0.03f : g); }
#ifdef CX_DEVICE
static float hbus[4][NH], hl_[4]; static int hbs;     /* what is made at 12 kHz, together */
static void hbs_on(void) { if (hbs) return; hbs = 1; for (int c = 0; c < 4; c++) if (!one || c != 1) for (float *p = hbus[c], *e = p + NH; p < e; p += 8) p[0] = p[1] = p[2] = p[3] = p[4] = p[5] = p[6] = p[7] = 0; }
#endif
static void bench_block(void)
{
#ifdef CX_DEVICE
	for (int c = 0; c < (one ? 1 : 4); c++) for (float *p = bo[c], *e = p + N; p < e; p += 8) p[0] = p[1] = p[2] = p[3] = p[4] = p[5] = p[6] = p[7] = 0;
	sent_ = 0;
#else
	for (int i = 0; i < N; i++) bo[0][i] = bo[1][i] = bo[2][i] = bo[3][i] = 0;
#endif
	for (int k = 0; k < 4; k++) bnow[k] = 0;
	if (!bench_on()) { if (due_) for (int i = 0; i < 64; i++) if ((BQ[i].kind == 0 || BQ[i].kind == 1) && BQ[i].due <= bms) BQ[i].kind = -1; return; }
	static const uint8_t SL_[4] = {VOX, ANS, HIT, AIR};
	for (int b = 0; b < 4; b++) {
		for (int k = 0; k < 4; k++) P[SL_[b]][k] += (sl[b].p[k] - P[SL_[b]][k]) * 0.05f;
		const float far_ = pl_[b].far, to[NK] = {0.5f, sl[b].low, sl[b].bri * (1 - 0.62f * far_), sl[b].amt, sl[b].col, cl(sl[b].ech + pl_[b].snd, 0, 1), cl(sl[b].rom + 0.4f * far_, 0, 1), 0, 1}; for (int k = 0; k < NK; k++) SS[b][k] += (to[k] - SS[b][k]) * 0.08f;
	}
#ifdef CX_DEVICE
	for (int b = 0; b < 4; b++) if (G.mod[SL_[b]]) ZERO(BU[b]);
#else
	ZERO(BU);
#endif
	vibp += inc_hz(5.2f) * N; vib_ = sin_u(vibp);
	for (int c = 0; c < 2; c++) { const float *e = sl[c].e; EC[c].a = DT / (e[0] < DT ? DT : e[0]); EC[c].d = -9.966f * DT / (e[1] < 0.01f ? 0.01f : e[1]); EC[c].s = e[2]; EC[c].r = -9.966f * DT / (e[3] < 0.01f ? 0.01f : e[3]); EC[c].gate = e[4]; }
	for (int k = 0; k < 10; k++) tl_[k] = 0;
	if (due_) for (int i = 0; i < 64; i++) if ((BQ[i].kind == 0 || BQ[i].kind == 1) && BQ[i].due <= bms) {
		if (BQ[i].kind == 0) { const int c = BQ[i].who, v = G.mod[c ? ANS : VOX]; if (v) { use(c); dur_ = BQ[i].c; VT[v].play(BQ[i].a, BQ[i].b); use(0); ons[onn++ & 3] = cw; } }
		else if (G.mod[HIT]) { static const uint8_t LANE[6] = {0, 1, 1, 2, 3, 3}; const int ro = BQ[i].who; HT[(int)G.mod[HIT]].play(LANE[ro], BQ[i].a * (ro == 2 ? 0.55f : ro == 4 ? 0.7f : 1), ro == 2 ? 11 : (int)(BQ[i].b * 7)); strip_strike(); }
		BQ[i].kind = -1;
	}
	/* (the voice whose register moves on the beat goes by the piece's sixteenths, whatever plays it) */
	const int was_ = newstep, n0_ = stepn; for (int c = 0; c < 2; c++) { const int v = G.mod[c ? ANS : VOX]; if (!v) continue; use(c); if (v == 22) newstep = step16, stepn = (int)(tk / 12); VT[v].run(P[c ? ANS : VOX]); newstep = was_; stepn = n0_; } use(0);
	if (G.mod[HIT] == 3) { for (int i = 0; i < N; i++) cap[(cw + i) & (CB - 1)] = (int16_t)(cl(capin[i], -1, 1) * 32000); cw += N; ons[onn++ & 3] = cw; }
	if (G.mod[HIT]) HT[(int)G.mod[HIT]].run(P[HIT]);
	if (G.mod[AIR] >= 7) { const int was = newstep, n0 = stepn; const float m0 = stepms; newstep = step16; stepn = (int)(tk / 12); stepms = 12 * tick_s() * 1000; AT[(int)G.mod[AIR]].run(P[AIR]); newstep = was; stepn = n0; stepms = m0; } else
	if (G.mod[AIR]) AT[(int)G.mod[AIR]].run(P[AIR]);
	for (int b = 0; b < 4; b++) {
		const int m = G.mod[SL_[b]]; if (!m) { lev[b] = 0; continue; }
#ifdef CX_DEVICE
		strip_one = one;
#endif
		strip(b, BU[b][0], BU[b][1]); if (one && hearing) memcpy(BU[b][1], BU[b][0], sizeof BU[b][0]); if (hearing && b == 2 && benchl >= 0) { const float g = levT[2] * fader_(benchl) * 0.5f; for (int i = 0; i < N; i++) hear24[i] += (BU[2][0][i] + BU[2][1][i]) * g; } if (hearing && b < 2 && hear_w > 0.02f) { const float g = levT[b] * hear_w; for (int i = 0; i < N; i++) hear24[i] += (BU[b][0][i] + BU[b][1][i]) * g; } const float g0 = lev[b]; lev[b] += (levT[b] * (1 - 0.55f * pl_[b].far) - lev[b]) * 0.08f; const float pl = pl_[b].l, pr = pl_[b].r; pl_[b].l += (1 - cl(pl_[b].pan, 0, 1) - pl) * 0.1f; pl_[b].r += (1 + cl(pl_[b].pan, -1, 0) - pr) * 0.1f; const int side = pl != 1 || pr != 1;
#ifdef CX_DEVICE
		if (one) { if (str_[b].quiet <= 700) { const float dg = (lev[b] - g0) / N, w = pl + pr, e = SS[b][K_ECHO] * 0.5f * w, o = SS[b][K_ROOM] * 0.5f * w; float g = g0; hbs_on(); const float *x = BU[b][0]; float *d = bo[0], *s = hbus[2], *v = hbus[3]; for (int i = 0; i < N; i += 2) { g += dg; const float p = x[i] * g; g += dg; const float q = x[i + 1] * g, m = p + q; d[i] += p * w; d[i + 1] += q * w; *s++ += m * e; *v++ += m * o; } } } else
#endif
		if (str_[b].quiet <= 700) { const float dg = (lev[b] - g0) / N, e = SS[b][K_ECHO] * 2, o = SS[b][K_ROOM] * 2; float g = g0; for (int i = 0; i < N; i++) { g += dg; float x = BU[b][0][i] * g, y = BU[b][1][i] * g; if (side) x *= pl, y *= pr; const float q = (x + y) * 0.5f; bo[0][i] += x; bo[1][i] += y; bo[2][i] += q * e; bo[3][i] += q * o; } }
		/* what that took */
		float c = 0; if (b < 2) c = BC_V[m][0] + BC_V[m][1] * tl_[b]; else if (b == 2) { if (m == 5) { c = BC_D[7]; for (int k = 0; k < 7; k++) c += BC_D[k] * tl_[3 + k]; } else c = str_[2].quiet > 60 ? BC_H[m][0] * 0.4f : BC_H[m][0]; } else c = levT[3] < 0.002f && lev[3] < 0.002f ? 0 : BC_A[m][0];
		if (str_[b].quiet <= 700) c += 0.48f + (sl[b].low > 0.012f ? 1.4f : 0) + (sl[b].bri < 0.988f ? 2.3f : 0) + (G.ck[b] && sl[b].amt > 0.004f ? BC_CH[(int)G.ck[b]] : 0);
		bnow[b] = c;
	}
	sdw += N;
}
/* ---- our own players, beside the bench's ---- */
static struct { float to, g, l, r, ech, rom, pan, far, snd, low, hp[2]; int pts; } ol_[NL];      /* a line's level, sends and place */
static float onow[NL], xnow, enow, upnow; static signed char acof[NAC] = {-1, -1, -1, -1}, okkit[2] = {-1, -1}; static int oair = -1, oairl; static float okat[2], okpn[2];
#include "ownc.h"
static int meon;                         /* somebody has one of meld.h's voices */
static int own_on(void) { for (int v = 0; v < NAC; v++) if (acof[v] >= 0) return 1; return okkit[0] >= 0 || okkit[1] >= 0 || oair >= 0 || meon; }
#ifndef CX_DEVICE
static float hbus[4][NH], hl_[4]; static int hbs;     /* what is made at 12 kHz, together */
#endif
HOT static void mixh_(int l, const float *x, const float *y)
{
	const float pan = cl(ol_[l].pan, -1, 1), g = ol_[l].g += (ol_[l].to * (1 - 0.55f * ol_[l].far) - ol_[l].g) * 0.06f, l1 = g * (pan > 0 ? 1 - pan : 1), r1 = g * (pan < 0 ? 1 + pan : 1), l0 = ol_[l].l, r0 = ol_[l].r, dl = (l1 - l0) / NH, dr = (r1 - r0) / NH, e = cl(ol_[l].ech + ol_[l].snd, 0, 1.2f) * 1.0f, o = cl(ol_[l].rom + 0.4f * ol_[l].far, 0, 1.2f) * 0.5f;
#ifdef CX_DEVICE
	hbs_on();
#else
	if (!hbs) { hbs = 1; for (int c = 0; c < 4; c++) for (int i = 0; i < NH; i++) hbus[c][i] = 0; }
#endif
	float a = l0, b = r0; ol_[l].l = l1; ol_[l].r = r1; const float low = ol_[l].low, k = low > 0.01f ? poleh_(30 + 900 * low * low) : 0; float p = ol_[l].hp[0], q = ol_[l].hp[1];
#ifdef CX_DEVICE
	if (one) {
		float *D = hbus[0], *S = hbus[2], *V = hbus[3]; a += b; const float da = dl + dr;
		if (x != y) { const float ia = a > 1e-6f ? 1 / a : 0, wl = l1 * ia, wr = r1 * ia; if (k > 0) for (int i = 0; i < NH; i++) { a += da; const float z = x[i] * wl + y[i] * wr; p += (z - p) * k; const float m = (z - p) * a; D[i] += m; S[i] += m * e; V[i] += m * o; } else for (int i = 0; i < NH; i++) { a += da; const float m = (x[i] * wl + y[i] * wr) * a; D[i] += m; S[i] += m * e; V[i] += m * o; } }
		else if (k > 0) for (int i = 0; i < NH; i++) { a += da; p += (x[i] - p) * k; const float m = (x[i] - p) * a; D[i] += m; S[i] += m * e; V[i] += m * o; }
		else for (int i = 0; i < NH; i++) { a += da; const float m = x[i] * a; D[i] += m; S[i] += m * e; V[i] += m * o; }
		ol_[l].hp[0] = ol_[l].hp[1] = p; return;
	}
#endif
	if (k > 0) for (int i = 0; i < NH; i++) { a += dl; b += dr; p += (x[i] - p) * k; q += (y[i] - q) * k; const float u = (x[i] - p) * a, w = (y[i] - q) * b, m = u + w; hbus[0][i] += u; hbus[1][i] += w; hbus[2][i] += m * e; hbus[3][i] += m * o; }
	else for (int i = 0; i < NH; i++) { a += dl; b += dr; const float u = x[i] * a, w = y[i] * b, m = u + w; hbus[0][i] += u; hbus[1][i] += w; hbus[2][i] += m * e; hbus[3][i] += m * o; }
	ol_[l].hp[0] = p; ol_[l].hp[1] = q;
}
static void mixk_(int l, const float *x)        /* a kit: 24 kHz, and one sound in the middle */
{
	const float pan = cl(ol_[l].pan, -1, 1), g = ol_[l].g += (ol_[l].to * (1 - 0.55f * ol_[l].far) - ol_[l].g) * 0.06f, l1 = g * (pan > 0 ? 1 - pan : 1), r1 = g * (pan < 0 ? 1 + pan : 1), dl = (l1 - ol_[l].l) / N, dr = (r1 - ol_[l].r) / N, e = cl(ol_[l].ech + ol_[l].snd, 0, 1.2f) * 2.4f * g, o = cl(ol_[l].rom + 0.4f * ol_[l].far, 0, 1.2f) * g;
	float a = ol_[l].l, b = ol_[l].r, p = ol_[l].hp[0]; ol_[l].l = l1; ol_[l].r = r1; const float low = ol_[l].low, k = low > 0.01f ? pole_(30 + 900 * low * low) : 0; float *c = bo[0], *d = bo[1], *s = bo[2], *v = bo[3];
#ifdef CX_DEVICE
	if (one) {
		a += b; const float da = dl + dr; hbs_on(); s = hbus[2]; v = hbus[3]; const float e5 = e * 0.5f, o5 = o * 0.5f;
		for (int i = 0; i < N; i += 2) { float u = x[i], w = x[i + 1]; if (k > 0) { p += (u - p) * k; u -= p; p += (w - p) * k; w -= p; } a += da; c[i] += u * a; a += da; c[i + 1] += w * a; u += w; *s++ += u * e5; *v++ += u * o5; }
		ol_[l].hp[0] = p; return;
	}
#endif
	if (k > 0) for (int i = 0; i < N; i++) { a += dl; b += dr; p += (x[i] - p) * k; const float u = x[i] - p; c[i] += u * a; d[i] += u * b; s[i] += u * e; v[i] += u * o; }
	else for (int i = 0; i < N; i++) { a += dl; b += dr; const float u = x[i]; c[i] += u * a; d[i] += u * b; s[i] += u * e; v[i] += u * o; }
	ol_[l].hp[0] = p;
}
HOT static void half_up(void)               /* and up to 24 */
{
#ifdef CX_DEVICE
	if (one) {
		if (!hbs) { hl_[0] = hl_[2] = hl_[3] = 0; return; } hbs = 0; sent_ = 1;
		float p = hl_[0], *o = bo[0]; const float *x = hbus[0]; for (int i = 0; i < NH; i++) { const float q = x[i]; o[2 * i] += (p + q) * 0.5f; o[2 * i + 1] += p = q; } hl_[0] = p;
		for (int c = 2; c < 4; c++) { p = hl_[c]; o = bo[c]; x = hbus[c]; for (int i = 0; i < NH; i++) { const float q = x[i]; o[2 * i] = (p + q) * 0.5f; o[2 * i + 1] = p = q; } hl_[c] = p; }
		return;
	}
#endif
	if (!hbs) { hl_[0] = hl_[1] = hl_[2] = hl_[3] = 0; return; } hbs = 0; for (int c = 0; c < 4; c++) { float p = hl_[c], *o = bo[c]; const float *x = hbus[c]; for (int i = 0; i < NH; i++) { const float q = x[i]; o[2 * i] += (p + q) * 0.5f; o[2 * i + 1] += p = q; } hl_[c] = p; }
}
static float sl_own[NL];                /* (our own players' levels as the dials have them) */
/* what the listeners hear: the drums as loud as if their faders stood in the middle, so they can be turned all the way down and still be heard */
static void hear_(void)
{
	int any = okkit[0] >= 0 || okkit[1] >= 0 || benchl >= 0; for (int a = 0; a < 2; a++) if (lightl[a]) { any = 1; const float g = fader_(a) * 0.5f; for (int i = 0; i < N; i++) hear24[i] += lightd[i] * g; } for (int i = 0; i < N; i++) lightd[i] = 0;
	const float w = hear_w = any ? oap[3] : 1; if (w > 0.02f) for (int i = 0; i < N; i++) hear24[i] += capin[i] * w * 0.6f; float most = 0; for (int i = 0; i < NH; i++) { const float x = hear[i] = (hear24[2 * i] + hear24[2 * i + 1]) * 0.5f + (hbs ? (hbus[0][i] + hbus[1][i]) * w : 0); most = ab(x) > most ? ab(x) : most; } hearp_ = most > hearp_ ? hearp_ + (most - hearp_) * 0.2f : hearp_ * 0.9993f; const float g = 0.8f / (hearp_ + 0.035f); for (int i = 0; i < NH; i++) hear[i] = cl(hear[i] * g, -2, 2); for (int i = 0; i < N; i++) hear24[i] = 0;
}
static void own_block(void)
{
	nzok = 0; upnow = 0; for (int l = 0; l < NL; l++) onow[l] = 0; if (!own_on()) { if (due_) for (int i = 0; i < 64; i++) if (BQ[i].kind > 1 && BQ[i].due <= bms) BQ[i].kind = -1; if (one) half_up(); return; }
	if (due_) for (int i = 0; i < 64; i++) if (BQ[i].kind > 1 && BQ[i].due <= bms) { const int w = BQ[i].who; if (BQ[i].kind == 2) ac_on(w, BQ[i].a, BQ[i].b, BQ[i].c); else if (BQ[i].kind == 4) { if (slot_[w] == 8) me_on(w, (int)lp_[w][K_SND] - 902, BQ[i].a, BQ[i].b, BQ[i].c); } else { const int a = w >> 3, ro = w & 7, tn = (turn_[a] + 3 - (ro & 3)) / 4; if (okkit[a] >= 0) ok_hit(a, (okkit[a] + (lp_[a][K_TURN] > 0 ? tn : 0)) % 3, ro, BQ[i].a, BQ[i].b); okat[a] = BQ[i].c; } BQ[i].kind = -1; }
	float x[NH]; for (int v = 0; v < NAC; v++) if (acof[v] >= 0) { const int l = acof[v]; if (ac_run(v, x)) { mixh_(l, x, x); onow[l] = OC_AC[(int)ac[v].hollow] + OC_MIXH + (ol_[l].low > 0.01f ? OC_LOW : 0); } }
	if (meon) { int heard_nz = 0; me_beat = 48 * tick_s(); for (int l = 0; l < NL; l++) meused[l] = 0; for (int v = 0; v < NME; v++) if (me_[v].amp > 0) me_run(v); for (int l = 2; l < L_AIR; l++) if (meused[l]) { mixh_(l, meb[l], meb[l]); onow[l] = OC_MIXH + (ol_[l].low > 0.01f ? OC_LOW : 0); for (int k = 0; k < 6; k++) onow[l] += OC_ME[k] * men[l][k]; if ((men[l][0] || men[l][1] || men[l][5]) && !heard_nz) { heard_nz = 1; onow[l] += OC_NZ; } } else if (slot_[l] == 8) ol_[l].g += (ol_[l].to - ol_[l].g) * 0.06f; }
	if (okkit[0] >= 0 || okkit[1] >= 0) {
		int nt[2] = {0, 0}, np[2] = {0, 0}; for (int j = 0; j < NTH; j++) if (th_[j].e > 3e-4f) nt[(int)th_[j].at]++; for (int j = 0; j < NPF; j++) if (pf_[j].e > 3e-4f) np[(int)pf_[j].at]++;
		ok_run(); for (int a = 0; a < 2; a++) if (okused[a]) { if (hearing) { const float g = sl_own[a] * fader_(a); for (int i = 0; i < N; i++) hear24[i] += okb[a][i] * g; } const float p0 = ol_[a].pan; okpn[a] += (okat[a] - okpn[a]) * 0.05f; ol_[a].pan = cl(p0 + okpn[a] * 0.8f, -1, 1); mixk_(a, okb[a]); ol_[a].pan = p0; onow[a] = OC_KIT + OC_TH * nt[a] + (np[a] ? OC_NZ + OC_PF * np[a] : 0) + (ol_[a].low > 0.01f ? OC_LOW : 0); }
	}
	if (oair >= 0 && (ol_[oairl].to > 1e-4f || ol_[oairl].g > 1e-4f)) { for (int i = 0; i < NH; i++) OL[i] = OR[i] = 0; if (hearing) { hear_(); if (oair == 4) oa_strings(); else oa_vocoder(); } else OA_[oair](); mixh_(oairl, OL, OR); onow[oairl] = OC_AIR[oair] + OC_MIXH; }
	upnow = hbs ? OC_UP : 0; half_up();
}
/* the bench's two small effects, on what the bench and our own players make */
static int fxwas; static void fx_block(void)
{
	const int f = (int)gp[G_FX]; if (f != fxwas) { fxwas = f; ZERO(oc_); ZERO(sf); } xnow = 0; if (!f || (!bench_on() && !own_on())) return; for (int k = 0; k < 4; k++) P[FX][k] += (gp[G_FX0 + k] - P[FX][k]) * 0.05f; xnow = OC_FX[f];
	if (f == 1) oc_run(bo[0], bo[1], P[FX]); else { const int was = newstep; newstep = step16; sf_run(bo[0], bo[1], P[FX]); newstep = was; }
}
/* the one-bit echo and the room of shifts, for the whole of it, in place of Glag's: a block behind, which nobody hears */
#ifdef CX_DEVICE
extern float cx_dry;
#endif
static float ein[2][N], eot[4][N], ehand = 1, erep = 0.5f; static int ewas = -1, rwas = -1;
#ifdef CX_DEVICE
extern int16_t rring[]; void tex_mem(int16_t *m, unsigned n); int gl_room_asleep(void);
static int xron; static float xrg;      /* (xron: the room of shifts has the ring) */
#define XRG xrg
#define XR_ON (xron || gp[G_ROOM] > 9.5f)
#else
#define XRG 1.0f
#define XR_ON (gp[G_ROOM] > 9.5f)
#endif
static float echo_ticks(void);
static void space_block(void)
{
	const int e1 = gp[G_ETYPE] > 0.5f && gp[G_ECHO] < 8.5f; int r1 = gp[G_ROOM] > 9.5f; if (e1 != ewas) { ewas = e1; oe_on(); } 
#ifdef CX_DEVICE                         /* (each waits until the other has faded) */
	r1 = xron; { const int want = gp[G_ROOM] > 9.5f; if (xron && !want) { if ((xrg -= 0.04f) <= 0) { xrg = 0; xron = 0; } } else if (xron) xrg = xrg < 0.96f ? xrg + 0.04f : 1; else if (want && gl_room_asleep()) { ZERO(xr); ZERO(rm); xron = 1; xrg = 0; } }
#else
	if (r1 != rwas) { rwas = r1; ZERO(xr); ZERO(rm); }
#endif
	enow = 0;
	for (int i = 0; i < N; i++) eot[0][i] = eot[1][i] = 0; if (e1) { const float m0 = stepms; stepms = echo_ticks() * tick_s() * 1000; const float p[4] = {0, erep, gp[G_EDARK], gp[G_EROUGH]}; oe_run(ein[0], eot[0], eot[1], p, 2.2f); stepms = m0; const float g = 0.40f * cl(gp[G_ELEV] * 1.6f, 0, 1.4f) / 2.2f; for (int i = 0; i < N; i++) eot[0][i] *= g, eot[1][i] *= g; enow += OC_ECHO; }
	if (r1) { float in[NH], a[NH], b[NH]; for (int i = 0; i < NH; i++) in[i] = (ein[1][2 * i] + ein[1][2 * i + 1] + (eot[0][2 * i] + eot[1][2 * i + 1]) * 0.5f) * 0.5f; const float p[4] = {gp[G_RSIZE], 0.1f + 0.45f * gp[G_RSIZE], 0.5f, 0.8f}, g = XRG * gp[G_RLEV]; xr_run(in, a, b, p); static float la, lb; for (int i = 0; i < NH; i++) { eot[0][2 * i] += (la + a[i]) * 0.5f * g; eot[0][2 * i + 1] += (la = a[i]) * g; eot[1][2 * i] += (lb + b[i]) * 0.5f * g; eot[1][2 * i + 1] += (lb = b[i]) * g; } enow += OC_ROOM; }
#ifdef CX_DEVICE
	{ static float w0 = 1; const float d = (cx_dry - w0) * (1.0f / N); if (w0 != 1 || cx_dry != 1) for (int i = 0; i < N; i++) { w0 += d; eot[0][i] *= w0; eot[1][i] *= w0; } w0 = cx_dry; }
#endif
}
#ifdef CX_DEVICE
#include "glue.h"
#endif
static void my_pre(float *hl, float *hr, float *e, float *v, int n)
{
	lq_drums_on = hearing && (lightl[0] || lightl[1]); glag_pre(hl, hr, e, v, n);
	if (lq_drums_on) { const int k = (int)(bms & 1) * 24; for (int i = 0; i < 24; i++) lightd[k + i] = lq_drums[i]; }
#ifdef CX_DEVICE
	if (hearing || G.mod[HIT] == 3)
#endif
	for (int i = 0; i < 24; i++) capin[cappos + i] = (hl[i] + hr[i]) * 1.4f;
	cappos ^= 24;
	const int o = (int)(bms & 1) * 24, sp = gp[G_ETYPE] > 0.5f || XR_ON; if (!o) {
#ifdef CX_DEVICE
		const int w = one; one = gl_out_is_mono() && gp[G_FX] < 0.5f; if (one && !w) { for (int c = 0; c < 2; c++) hl_[0] += c ? hl_[1] : 0; hl_[1] = 0; } else if (w && !one) { hl_[0] *= 0.5f; hl_[1] = hl_[0]; for (int b = 0; b < 4; b++) { str_[b].l1[1] = str_[b].l1[0]; str_[b].d[1] = str_[b].d[0]; str_[b].hi[1] = str_[b].hi[0]; str_[b].lo[1] = str_[b].lo[0]; str_[b].f[1] = str_[b].f[0]; } }
		due_ = bms >= bqn;
#endif
		bench_block(); own_block(); fx_block(); if (sp) space_block(); step16 = 0;
#ifdef CX_DEVICE
		if (due_) { bqn = 0x7fffffff; for (int i = 0; i < 64; i++) if (BQ[i].kind >= 0 && BQ[i].due < bqn) bqn = BQ[i].due; }
#endif
	} bms++;
#ifdef CX_DEVICE
	if (one) { const float *a = bo[0] + o, *b = bo[2] + o, *c = bo[3] + o; if (bench_on() || sent_) for (int i = 0; i < 24; i++) hl[i] += a[i]; if (sent_) for (int i = 0; i < 24; i++) { e[i] += b[i]; v[i] += c[i]; } } else
#endif
	for (int i = 0; i < 24; i++) { hl[i] += bo[0][o + i]; hr[i] += bo[1][o + i]; e[i] += bo[2][o + i]; v[i] += bo[3][o + i]; }
	cx_tex_ms(hl, hr, e, v);
#ifdef CX_DEVICE
	gu_ms(hl, hr, e, v, gl_out_is_mono());
#endif
	{ static float th; const float to = gp[G_LTHROW] > 0.5f ? (gp[G_ETYPE] > 0.5f ? 0.9f : 1.8f) * (0.3f + 0.7f * ehand) : 0, d = (to - th) * (1.0f / 24), e1 = ehand; static float e0 = 1; const float de = (e1 - e0) * (1.0f / 24); if (to || th > 1e-3f || e1 != 1 || e0 != 1) for (int i = 0; i < 24; i++) { th += d; e0 += de; e[i] = e[i] * e0 + (hl[i] + hr[i]) * th; } th = to; e0 = e1; }
	if (sp) { const int e1 = gp[G_ETYPE] > 0.5f && gp[G_ECHO] < 8.5f, r1 = XR_ON; for (int i = 0; i < 24; i++) { ein[0][o + i] = e[i]; ein[1][o + i] = v[i]; if (e1) e[i] = 0; if (r1) v[i] = 0; hl[i] += eot[0][o + i]; hr[i] += eot[1][o + i]; } }
}

/* ---- who plays what. Each sound has its own place in one of the three engines, and a place can be taken ---- */
static float lvb[4], roomkind = 1, echokind = 0;      /* (the bench's levels before a line's own movement) */
static int windl = -1;                  /* the line that has the wind */
#ifdef CX_DEVICE
extern int16_t rring[]; void tex_mem(int16_t *m, unsigned n); int gl_room_asleep(void);
#endif
static int texk = -1;
static const signed char MKIT[9][4] = {{5, 22, 29, 37}, {4, 20, 28, 21}, {9, 12, 25, 11}, {6, 17, 26, 27}, {3, 15, 25, 32}, {8, 13, 33, 14}, {8, 23, 31, 25}, {2, 34, 38, 35}, {1, 24, 33, 36}};
static void kit_lanes(void)             /* a turning kit of the bench's: one drum after another comes from the next kit */
{
	if (G.mod[HIT] != 5 || kitk < 0) return; const signed char *a = BH_[kitk].dl; for (int k = 0; k < 4; k++) { const int t = (turned_ + 3 - k) / 4; if (!t) { G.dl[k] = a[k]; continue; } int at = 0; for (int j = 0; j < 9; j++) if (MKIT[j][0] == a[0]) at = j; G.dl[k] = MKIT[(at + t) % 9][k]; }
}
#ifdef CX_DEVICE
float cx_fade[NL] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, cx_dry = 1;      /* (the player's: a line on its way out, and the other echo and room while they change) */
#define GAIN_(l) (cx_fade[l] * dbx(X(K_DB) + X(K_TRIM) + gp[G_LEVEL]))
#else
#define GAIN_(l) (X(K_OFF) ? 0 : dbx(X(K_DB) + X(K_TRIM) + gp[G_LEVEL]))
#endif
static void dials(int l)                /* a line's dials, to whoever plays it */
{
	const int g = LG_OF[l], s = (int)X(K_SND); const float gain_ = GAIN_(l), lf = (X(K_LEN) - 0.5f) * 2;
	if (slot_[l] < 0) {
		const int q = s == 401 ? LG_HAMMER : s == 400 ? LG_WIND : g; lq_set(q, F_GAIN, gain_); lq_set(q, F_LP, X(K_HIGH)); lq_set(q, F_TONE, X(K_TONE)); lq_set(q, F_HP, X(K_LOWC)); lq_set(q, F_LEN, lf); lq_set(q, F_ECHO, X(K_ECH)); lq_set(q, F_VERB, X(K_ROM));
		if (l == L_PAD) lq_set(q, F_POLY, 4); return;
	}
	if (slot_[l] == 4) { sl[3].gain_ = gain_; return; }
	const int b = slot_[l]; float base[2] = {0.36f, 0.45f};
#define VF(k, d) (X(K_V0 + (k)) >= 0 ? X(K_V0 + (k)) : (d))
	if (b >= 5) {                           /* our own: 5 acid, 6 a kit, 7 a noise */
		const float hi = X(K_HIGH), tn = X(K_TONE);
		if (b == 5) { int v = 0; while (v < NAC - 1 && acof[v] != l) v++; const int h_ = s == 901; ac[v].hollow = (signed char)h_; acp[v].cut = cl(VF(0, h_ ? 0.36f : 0.34f) * (1 - 0.6f * hi) + 0.5f * tn, 0, 1); acp[v].res = VF(1, h_ ? 0.62f : 0.55f); acp[v].dep = VF(2, 0.50f) * (1 - 0.4f * hi); acp[v].dec = cl(VF(3, h_ ? 0.34f : 0.40f) + 0.4f * lf, 0, 1); acp[v].acc = 0.8f; base[0] = 0.22f; base[1] = 0.22f; }
		else if (b == 6) { okp[l].size = VF(0, 0.5f); okp[l].dust = VF(1, 0.5f); okp[l].len = lf; okp[l].tone = tn - 0.6f * hi; base[0] = s == 912 ? 0.34f : 0.06f; base[1] = s == 910 ? 0.34f : 0.2f; }
		else if (b == 8) { static const float MD_[6][4] = {{0.75f, 0.6f, 0.25f, 0.35f}, {0.3f, 0.375f, 0.35f, 0.25f}, {0.6f, 0.45f, 0.15f, 0.3f}, {0.5f, 0.6f, 0.45f, 0.4f}, {0.5f, 0.15f, 0.25f, 0.45f}, {0.7f, 0.45f, 0.5f, 0.2f}}; for (int k = 0; k < 4; k++) mep[l][k] = VF(k, MD_[s - 902][k]); melen[l] = lf; metone[l] = tn - 0.6f * hi; base[0] = 0.25f; base[1] = 0.32f; }
		else { static const float OD_[6][4] = {{0.5f, 0.6f, 0, 0}, {0.55f, 0.4f, 0.5f, 0}, {0.55f, 0.55f, 0.35f, 0.35f}, {0.7f, 0.4f, 0.5f, 0.45f}, {0.55f, 0.5f, 0.25f, 0}, {0.45f, 0.6f, 0.45f, 0}}; for (int k = 0; k < 4; k++) oap[k] = VF(k, OD_[s - 920][k]); oa_dark = tn - 0.5f * hi; base[0] = s == 922 ? 0.25f : 0.05f; base[1] = 0.35f; }
		const float lv = b == 5 ? 0.30f : b == 6 ? 0.42f : 0.30f; sl_own[l] = lv * gain_; if (b != 7 && !(b == 8 && l == L_PAD)) ol_[l].to = sl_own[l]; ol_[l].low = X(K_LOWC); ol_[l].ech = cl(base[0] + 0.9f * X(K_ECH), 0, 1.2f); ol_[l].rom = cl(base[1] + 0.9f * X(K_ROM), 0, 1.2f); return;
	}
	if (b < 2) {
		const bvoice *w = s < 600 + NBV ? &BV_[s - 600] : 0; const int m = G.mod[b ? ANS : VOX];
		for (int k = 0; k < 4; k++) sl[b].p[k] = VF(k, w ? w->p[k] : DEF[VOX][m][k]); const float *e = w ? w->e : ED[m], f = ex2(1.6f * lf);
		sl[b].e[0] = e[0]; sl[b].e[1] = e[1] * f; sl[b].e[2] = e[2]; sl[b].e[3] = e[3] * f; sl[b].e[4] = e[4] * f; sl[b].amt = w ? w->amt : 0; sl[b].col = w ? w->col : 0.5f; sl[b].bri = w ? w->bri : 1; levT[b] = lvb[b] = LVV[m] * TO_GLAG * gain_;
	} else if (b == 2) { const bhits *w = &BH_[s - 500]; for (int k = 0; k < 4; k++) sl[2].p[k] = VF(k, w->p[k]); sl[2].p[1] = cl(sl[2].p[1] + 0.3f * lf, 0, 1); sl[2].amt = w->amt; sl[2].col = w->col; sl[2].bri = w->bri; levT[2] = LVH[(int)G.mod[HIT]] * TO_GLAG * gain_; base[0] = 0.12f; base[1] = 0.26f; }
	else { const bair *w = &BA_[s - 700]; for (int k = 0; k < 4; k++) sl[3].p[k] = VF(k, w->p[k]); sl[3].amt = 0; sl[3].col = 0.5f; sl[3].bri = 1; sl[3].gain_ = gain_; base[0] = 0.05f; base[1] = 0.3f; }
	sl[b].bri = cl(sl[b].bri * (1 - 0.72f * X(K_HIGH)), 0.05f, 1); sl[b].low = X(K_LOWC) * 0.75f; sl[b].ech = cl(base[0] + 0.6f * X(K_ECH), 0, 1); sl[b].rom = cl(base[1] + 0.6f * X(K_ROM), 0, 1);
}
static void wear(int slot, int m, int ck)
{
	static const uint8_t SL_[4] = {VOX, ANS, HIT, AIR}; const int s = SL_[slot]; if (G.mod[s] == m && G.ck[slot] == ck) return;
	G.mod[s] = (signed char)m; G.ck[slot] = (signed char)ck; if (slot < NSDL) for (int j = 0; j < 1024; j++) sdl[slot][j] = 0; if (s == HIT && m == 3) { ZERO(cap); cw = 0; onn = 0; ZERO(cm); } ZERO(str_[slot]); str_[slot].vca = 1; if (ck == 6) str_[slot].pa = str_[slot].pb = 40; lev[slot] = 0; if (s == AIR && m && AT[m].on) AT[m].on();
}
static int want_deal = 1;
static void deal(void)                  /* after any sound has changed */
{
	int slots[4] = {-1, -1, -1, -1}, tex_ = -1, air_ = 0, kit_ = -1, light_ = 0; static int was[NL];
	/* first let go of what is no longer asked for */
	for (int l = 0; l < NL; l++) { const int s = (int)X(K_SND); if (s == was[l]) continue; me_off(l); if (slot_[l] < 0) { lq_set(was[l] == 401 ? LG_HAMMER : was[l] == 400 ? LG_WIND : LG_OF[l], F_INST, -2); } if (l == L_PAD) { for (int i = 0; i < 4; i++) PAD_.on[i] = 0; PAD_.again = 1; } for (int i = 0; i < 128; i++) if (Q[i].l == l) Q[i].kind = -1; ZERO(M[l]); M[l].chord = -1; }
	int newtex = -1, ks_who = 0; windl = -1; int acn = 0; signed char wasac[NAC]; for (int v = 0; v < NAC; v++) { wasac[v] = acof[v]; acof[v] = -1; } const int oawas = oair, oalwas = oairl; okkit[0] = okkit[1] = -1; oair = -1; oairl = L_AIR; meon = 0; benchl = -1; lightl[0] = lightl[1] = 0;
	for (int v = 0; v < NAC; v++) if (wasac[v] >= 0 && ((int)lp_[(int)wasac[v]][K_SND] == 900 || (int)lp_[(int)wasac[v]][K_SND] == 901)) acof[v] = wasac[v];      /* (who has one keeps it) */
	for (int l = 0; l < NL; l++) {
		const int s = (int)X(K_SND); slot_[l] = -1; got[l] = 0;
#ifdef CX_DEVICE                         /* (the kalimba and the tiny string: one memory) */
		if (s == 6 || s == 49) { if (ks_who && ks_who != s) { lq_set(LG_OF[l], F_INST, -2); was[l] = -2; continue; } ks_who = s; }
#endif
		if (s < 0) { got[l] = -1; if (l != L_AIR || windl < 0) lq_set(LG_OF[l], F_INST, -2); was[l] = s; continue; }
		if (s >= 920) { if (oair < 0 && l >= L_PAD) { oair = s - 920; oairl = l; slot_[l] = 7; got[l] = 1; if (oawas != oair || oalwas != l) { if (oair > 3) for (int i = 0; i < NST; i++) sts[i].m = 0, sts[i].g = 0; ZERO(oa); ZERO(mu); shv.len = 0; ol_[l].g = ol_[l].l = ol_[l].r = 0; } } }
		else if (s >= 910) { if (l < 2) { okkit[l] = (signed char)(s - 910); slot_[l] = 6; got[l] = 1; } }
		else if (s >= 902) { if (l > 1 && l < L_AIR) { if (was[l] != s) ol_[l].g = ol_[l].l = ol_[l].r = 0; slot_[l] = 8; got[l] = 1; meon = 1; } }
		else if (s >= 900) { int v = -1; for (int q = 0; q < NAC; q++) if (acof[q] == l) v = q; if (v < 0) for (int q = NAC - 1; q >= 0; q--) if (acof[q] < 0) v = q; if (v >= 0 && l > 1 && l < L_PAD) { if (acof[v] != l) { ZERO(ac[v]); ac[v].rest = 99; ol_[l].g = ol_[l].l = ol_[l].r = 0; } acof[v] = (signed char)l; slot_[l] = 5; got[l] = 1; } }
		else if (s >= 800) { if (tex_ < 0) { tex_ = l; newtex = s - 800; slot_[l] = 4; got[l] = 1; } }
		else if (s >= 700) { if (slots[3] < 0) { slots[3] = l; slot_[l] = 3; got[l] = 1; } }
		else if (s >= 600) { const int m = s < 600 + NBV ? BV_[s - 600].mod : s - 630; int b = slots[0] < 0 ? 0 : slots[1] < 0 ? 1 : -1; if (b == 1) { const int s0 = (int)lp_[slots[0]][K_SND]; if ((s0 < 600 + NBV ? BV_[s0 - 600].mod : s0 - 630) == m) b = -1; } if (b >= 0) { slots[b] = l; slot_[l] = b; got[l] = 1; } }
		else if (s >= 500) { if (slots[2] < 0) { slots[2] = benchl = l; slot_[l] = 2; got[l] = 1; } }
		else if (s == 401) got[l] = lq_set(LG_HAMMER, F_INST, 400);
		else if (s == 400) { if (windl < 0 && (got[l] = lq_set(LG_WIND, F_INST, 400))) windl = l; }
		else if (s >= 200) { const int light = s >= 230, own = s < 220; if ((light && light_) || (own && kit_ >= 0 && kit_ != s)) { lq_set(LG_OF[l], F_INST, -2); } else { got[l] = lq_set(LG_OF[l], F_INST, s); if (got[l]) { light_ |= light; if (light && l < 2) lightl[l] = 1; if (own) kit_ = s; } } }
		else if (s >= 100) { if (air_) lq_set(LG_OF[l], F_INST, -2); else { got[l] = lq_set(LG_OF[l], F_INST, s); air_ = 1; } }
		else got[l] = lq_set(LG_OF[l], F_INST, s);
		if (s >= 500 && got[l] < 1) lq_set(LG_OF[l], F_INST, -2);
		if (s < 200) lq_set(LG_OF[l], F_REF, 0.7f); was[l] = s;
	}
	for (int b = 0; b < 4; b++) { const int l = slots[b]; if (l < 0) { wear(b, 0, 0); continue; } const int s = (int)X(K_SND); if (b < 2) wear(b, s < 600 + NBV ? BV_[s - 600].mod : s - 630, s < 600 + NBV ? BV_[s - 600].ck : 0); else if (b == 2) { kitk = s - 500; wear(2, BH_[kitk].mod, BH_[kitk].ck); turned_ = 0; kit_lanes(); } else wear(3, BA_[s - 700].mod, 0); }
#ifdef CX_DEVICE                         /* the grains' memory: the crumbs', or, where those play too, what the small room leaves free */
	{ const int both = G.mod[HIT] == 3, small = gp[G_ROOM] == 4; if ((newtex == 0 || newtex == 3) && both && !small) { got[tex_] = 0; slot_[tex_] = -1; newtex = -1; } if (newtex == 0 || newtex == 3) { if (both) tex_mem(rring + 4096, 8192); else tex_mem(cap, 16384); } else if (both) tex_mem(rring + 4096, 8192); }
#endif
	hearing = oair > 3; if (newtex != texk) { texk = newtex; cx_tex_kind(texk, (u32)gp[G_SEED] + 5); }
	if (bt.l >= 0 && (int)lp_[bt.l][K_TRICK] < 40) bt.l = -1; for (int l = 0; l < NL; l++) dials(l);
}
static struct { long next, until; int what, who, ek; float rep; } hd = {0, 0, 0, -1, -1, 0};      /* the hand on the echo */
static const uint8_t LT_[9] = {5, 6, 7, 0, 1, 2, 3, 4, 8};
static int echo_kind_(void) { const int k = (int)cl(gp[G_ECHO], 0, 9); if (k == 9) return 9; if (gp[G_LIVE] > 0.5f) return LT_[(int)cl(gp[G_LTIME], 0, 7)]; return hd.ek >= 0 ? hd.ek : k; }
static float echo_ticks(void) { static const float B_[10] = {1.5f, 2, 3, 4, 8, 0.5f, 0.75f, 1, 0.5f, 0.75f}; return B_[echo_kind_()] * 48; }
static void space_(void)
{
	lt_space[0] = gp[G_ELEV]; lt_space[1] = gp[G_EFB]; lt_space[2] = 6; lt_space[3] = gp[G_RLEV]; lt_space[4] = 0.6f; lt_space[5] = gp[G_BPM];
	
#ifdef CX_DEVICE
	{ const float to = xron ? 10 : gp[G_ROOM]; if (roomkind != to) { roomkind = to; lq_world(3, roomkind > 9 ? 9 : roomkind); if (G.mod[HIT] == 3) want_deal = 1; } }
#else
	if (roomkind != gp[G_ROOM]) { roomkind = gp[G_ROOM]; lq_world(3, roomkind > 9 ? 9 : roomkind); }
#endif
	 static const signed char HALF_[10] = {6, 7, 0, 1, 3, 5, 6, 5, 8, 9}; const int ek0 = echo_kind_(); const float ek = gp[G_ETYPE] > 0.5f && ek0 < 9 ? 9 : gp[G_BPM] > 120 ? HALF_[ek0] : ek0;      /* (Glag's echo knows tempos up to 120: past that it counts at half) */
	if (echokind != ek) { echokind = ek; lq_world(4, echokind); } lq_world(5, 0.5f + gp[G_RSIZE]);
}

/* ================================================================ a tick, and ten milliseconds */
static int want_chords, evn; static float now_pts;
static void bar_(void)
{
	const long b = tk / bar_ticks; bar_no = b; G.root = (signed char)(48 + ((int)gp[G_KEY] + 6) % 12 - 6); G.scale = (signed char)cl(gp[G_SCALE], 0, 17); G.prog = 0;
	if (want_chords) { want_chords = 0; go_chord(0); }
	cell_next(); tempo_bar(b); stops(b); form_bar(b); if (gp[G_TEMPO] == 1 && cell == 'T') half_stop = tk + 96;
	static const uint8_t EV_[5] = {0, 8, 4, 2, 1}; for (int l = 0; l < 2; l++) { const int e = EV_[(int)cl(X(K_TURN), 0, 4)]; if (e && b && b % e == 0) { turn_[l]++; if (slot_[l] == 2) { turned_++; kit_lanes(); } } }
}
#include "ownt.h"

static void one_tick(void)
{
	newchord = 0; if (tk % bar_ticks == 0) bar_(); if (half_stop && tk >= half_stop) { half_stop = 0; hush_until = (tk / bar_ticks + 1) * bar_ticks; }
	if (cleft <= 0) go_chord(chi + 1); if (tk % 12 == 0) step16 = 1; if (newchord) own_chord(); hand_(); wsh.driven = 0; 
#ifdef CX_DEVICE
	if (tk % 12 == 0) gu_step((int)(tk / 12), at_ / 48);
#endif
	 if (tk % 12 == 0) cx_tex_step((u32)(tk / 12), (int)(cage / 12), (int)(clen / 12), 12 * tick_s() * 1000);
	for (int l = 0; l < NL; l++) {
		const int t = (int)X(K_TRICK), st = STEPT[(int)cl(X(K_STEP), 0, 12)], s = (int)X(K_SND), n = (int)(tk / st), on_ = tk % st == 0; if (s < 0 || got[l] < 1) continue; playing_for = l;
		if (l == L_PAD && pad_snd()) { pad_tick(); continue; } if (l >= L_PAD) { air_move(l, l - L_PAD); continue; }
		if (l < 2 && t == 13) { d_tumble(l); continue; }
		if (l < 2) { if (t >= 40) { if (!own_time(t - 40)) bench_rhythm(l, t - 40, st); continue; } if (!on_) continue; switch (t) { case 1: d_two(l, n); break; case 2: d_cells(l, n); break; case 3: d_march(l, n); break; case 4: d_clap(l, n); break; case 5: d_own(l, n); break; case 6: d_sparse(l, n); break; case 7: d_broken(l, n); break; case 8: d_dub(l, n); break; case 9: d_hats(l, n); break; case 10: d_holes(l, n); break; case 11: d_ticks(l, n); break; case 12: d_clamber(l, n); break; case 14: d_waltz(l, n); break; case 15: d_fill(l, n); break; } continue; }
		if (t >= 40) { bench_tune(l, t - 40, st); continue; } if (t == 16 || t == 17) { t_own(l, t - 16); continue; } if (t == 9) { t_answer(l, n, st); continue; } if (t == 25) { t_behind(l); continue; } if (!on_) continue;
		switch (t) { case 1: t_arp(l, n, st); break; case 2: t_berlin(l, n, st); break; case 3: t_pair(l, n, st); break; case 4: t_ground(l, n, st); break; case 5: t_add(l, n, st); break; case 6: t_dungeon(l, n, st); break; case 7: t_roll(l, n, st); break; case 8: t_root(l, n, st); break; case 10: t_kilter(l, n, st); break; case 11: t_sink(l, n, st); break; case 12: t_stab(l, n, st); break; case 13: t_fall(l, n, st); break; case 18: t_waltz(l, n, st); break; case 19: t_skate(l, n, st); break; case 20: t_acid(l, n, st); break; case 22: t_between(l, n, st); break; case 23: t_stairs(l, n, st); break; case 24: t_relay(l, n, st); break; case 26: t_tower(l, n, st); break; }
	}
	tk++; cleft--; cage++;
}
static struct { double sum, part[NL]; float top; long n; } CO; static float space_pts;
#define C_OWN 1.0f                      /* the sequencer itself, and three engines' outputs added up: on the processor's model */
#define C_BENCH 4.1f                    /* the bench's own mixing, once anything of it plays: its 16 without its echo and its room */
static void emit(void)
{
	int due[128], n = 0, e = 0; for (int i = 0; i < 128; i++) if (Q[i].kind >= 0) { if (Q[i].wait < 480) { int j = n++; for (; j > 0 && Q[due[j - 1]].wait > Q[i].wait; j--) due[j] = due[j - 1]; due[j] = i; } else Q[i].wait -= 480; }
	for (int k = 0; k < n; k++) {
		onway *q = &Q[due[k]]; const int l = q->l, s = (int)X(K_SND), b = slot_[l]; float *o = &lt_ev[LT_EVW * e]; const int kind = q->kind; q->kind = -1; if (e >= LT_EVN - 1 || got[l] < 1) continue;
		for (int j = 0; j < LT_EVW; j++) o[j] = 0; o[0] = (float)q->wait; o[2] = LG_OF[l];
		if (kind == 2 && (b == 0 || b == 1)) { bput(q->wait, 0, b, q->b + 12 * (int)X(K_OCT), q->c, (float)cleft * tick_s() + 0.3f); continue; }
		if (kind == 2 && b == 8) { bput(q->wait, 4, l, q->b + 12 * (int)X(K_OCT), q->c, (float)cleft * tick_s() + 0.1f); continue; } if (kind == 3 && b == 8) continue;
		if (kind == 0) { if (b == 0 || b == 1) { bput(q->wait, 0, b, q->a, q->b, q->c); continue; } if (b == 5) { int v = 0; while (v < NAC - 1 && acof[v] != l) v++; bput(q->wait, 2, v, q->a, q->b, q->c); continue; } if (b == 8) { bput(q->wait, 4, l, q->a, q->b, q->c); continue; } if (b >= 0) continue; o[1] = LE_ON; o[3] = q->a; o[4] = q->b; o[5] = q->c; o[7] = q->b; e++; }
		else if (kind == 1) { static const uint8_t GM[6] = {36, 38, 37, 42, 46, 46}; if (b == 2) { bput(q->wait, 1, q->a, q->b, R(), 0); continue; } if (b == 6) { bput(q->wait, 3, l * 8 + q->a, q->b, R(), q->c); continue; } if (s == 401) { if (q->a > 1 && q->a < 5) continue; o[1] = LE_HAMMER; o[2] = LG_HAMMER; o[3] = q->a == 0 ? 46 : 69; o[4] = q->b * 0.9f; e++; continue; } o[1] = LE_GDRUM; o[3] = GM[q->a]; o[4] = q->b; e++; }
		else if (kind == 2) { o[1] = LE_ON; o[3] = q->b + 12 * (int)X(K_OCT); o[4] = q->c; o[5] = 2.0e5f; o[6] = 500 + q->a; o[7] = q->c; e++; }
		else { o[1] = LE_OFF; o[6] = 500 + q->a; e++; }
	}
	evn = e;
}
void cx_plan(void);
void cx_plan(void)                      /* what these 10 ms have: the notes, the levels */
{
	if (want_deal) { want_deal = 0; deal(); }
	const float bpm = cl(gp[G_BPM], 30, 260); if (mult != wantmult) mult += cl(wantmult - mult, -0.004f, 0.004f); rate = bpm * 0.8f * mult;       /* (48 ticks a beat) */
	for (int l = 0; l < NL; l++) { const float w = X(K_OFF) ? 0 : want_[l]; pres[l] += cl(w - pres[l], -0.012f, tk < 400 ? 0.05f : 0.006f); vu[l] *= 0.93f; }
	kickage += 0.01f; const double t1 = now_t + rate * 0.01; if (now_t == 0 && tk == 0) { at_ = 0; one_tick(); } while (tk <= t1) { at_ = (int)((tk - now_t) / rate * 48000); if (at_ < 0) at_ = 0; if (at_ > 479) at_ = 479; one_tick(); } now_t = t1;
	if (br.l < 0 || (int)lp_[br.l][K_TRICK] < 40 || own_time((int)lp_[br.l][K_TRICK] - 40)) for (int l = 0; l < 2; l++) { const int k = (int)X(K_TRICK) - 40; if (k > 0 && own_time(k) && got[l] == 1) { const int st = STEPT[(int)X(K_STEP)]; for (int i = 0; i < 5; i++) { at_ = 96 * i; if (br.l != l || br.mod != k) { br.l = l; br.mod = k; var[RHY] = (int)X(K_ROLL) % 7; if (RT[k].on) RT[k].on(); } for (int j = 0; j < 4; j++) P[RHY][j] = DL(j); clock_for((int)(tk / st), st, 0); if (tk >= hush_until) RT[k].run(P[RHY]); } break; } }
	for (int i = 0; i < 40; i++) if (EV[i].t && (EV[i].t -= 5) <= 0) { EV[i].t = 0; at_ = 0; if (EV[i].lane == 9) cx_sing_(EV[i].who, EV[i].vel, EV[i].midi, EV[i].len); else cx_hit_(EV[i].lane, EV[i].vel, EV[i].who); }
	/* what is held or always there, and how loud it is now */
	PAD_.gate += (PAD_.sw - PAD_.gate) * (PAD_.sw > PAD_.gate ? 0.10f : 0.07f); const float pad = PAD_.gate * PAD_.gate * pres[L_PAD]; float *c = lt_ctl;
	for (int l = L_PAD; l < NL; l++) { const int w = l - L_PAD, b = slot_[l]; const float g = airg[w] * pres[l]; if (b == 7) { ol_[l].to = sl_own[l] * g; oa_dark = X(K_TONE) - 0.5f * X(K_HIGH) + (airc[w] - 0.5f - X(K_TONE)) * 0.6f - 0.3f * ol_[l].far; } else if (b == 3) { levT[3] = LVA[(int)G.mod[AIR]] * TO_GLAG * sl[3].gain_ * g; if (G.mod[AIR] >= 7 || X(K_V0 + (G.mod[AIR] == 4 ? 2 : 1)) >= 0) sl[3].bri = cl((0.62f + 0.5f * airc[w]) * (1 - 0.72f * X(K_HIGH)), 0.05f, 1); else if (G.mod[AIR] == 4) sl[3].p[2] = 0.05f + 0.42f * airc[w]; else sl[3].p[1] = cl(0.85f - 0.6f * airc[w], 0, 1); } else if (b == 4) { tnow = g > 0.02f ? 5.0f : 0.3f; cx_tex_level(0.35f + 0.65f * airc[w], g * sl[3].gain_); } }
	if (texk < 0) tnow = 0; const int wi = windl == L_PAD ? 0 : 1; const float wg = windl >= 0 ? airg[wi] * pres[windl] * 0.16f : 0;
	if (slot_[L_PAD] == 8) ol_[L_PAD].to = sl_own[L_PAD] * pad; if (slot_[L_PAD] == 0 || slot_[L_PAD] == 1) levT[slot_[L_PAD]] = lvb[slot_[L_PAD]] * pad;
	for (int m = 0; m < (int)(sizeof lt_ctl / sizeof lt_ctl[0]) / LC_N; m++, c += LC_N) { for (int k = 0; k < LC_N; k++) c[k] = 1; c[LC_PAD] = pad; c[LC_PAD_OPEN] = 3.5f; c[LC_PAD_TREM] = 0; c[LC_WIND] = wg; c[LC_WIND_HZ] = 170 * ex2(3.2f * airc[wi]); c[LC_WIND_LOW] = 0.8f; c[LC_WIND_BAND] = 0.45f; c[LC_SIREN] = 0; c[LC_SIREN_HZ] = 200; c[LC_OPEN] = c[LC_STIR] = 0; }
	place_(); emit();
}
#ifdef CX_DEVICE
void lq_ms(int ms, int evn, int16_t *pcm); void cx_ms(int ms, int16_t *pcm);
void cx_ms(int ms, int16_t *pcm) { lq_ms(ms, evn, pcm); }
#else
EXPORT float *cx_tick(void)
{
	cx_plan(); float *o = lq_tick(evn);
	/* what it took */
	const float *now = lq_now(); static const float RM[10] = {25, 13, 22, 21.5f, 6.6f, 0, 0, 0, 0, 0}; space_pts = 36 - 13 + RM[(int)cl(gp[G_ROOM], 0, 9)] - (gp[G_ECHO] >= 9 || gp[G_ETYPE] > 0.5f ? 5.6f : 0) + (gp[G_ETYPE] > 0.5f || gp[G_ROOM] > 9.5f ? enow : 0) + xnow + upnow + C_OWN + (bench_on() ? C_BENCH : 0) + (own_on() ? OC_ON : 0);
	float all = now[LG_N] - 36 + space_pts + bnow[0] + bnow[1] + bnow[2] + bnow[3] + tnow; for (int l = 0; l < NL; l++) all += onow[l]; now_pts = all; CO.sum += all; CO.top = all > CO.top ? all : CO.top; CO.n++;
	for (int l = 0; l < NL; l++) { const int b = slot_[l]; CO.part[l] += got[l] < 1 ? 0 : b == 4 ? tnow : b >= 5 ? onow[l] : b >= 0 ? bnow[b] : X(K_SND) == 401 ? now[LG_HAMMER] : l == windl ? now[LG_WIND] : now[LG_OF[l]]; }
	return o;
}
EXPORT float cx_now(void) { return now_pts; }
EXPORT void cx_cost_begin(void) { ZERO(CO); lq_cost_begin(); }
EXPORT float cx_cost(int i) { const float n = CO.n ? (float)CO.n : 1; return i == 0 ? (float)(CO.sum / n) : i == 1 ? CO.top : i == 2 ? space_pts : (float)(CO.part[(i - 3) % NL] / n); }
#endif
/* where it is: 0 bar, 1 step of the bar, 2 the chord's number, 3 its root's note, 4 the tempo now, 5 1 while all is stopped, 6 the cell; then each line: how far in, how loud, whether it has a player */
static float st_[8 + 3 * NL];
EXPORT float *cx_state(void)
{
	st_[0] = (float)bar_no; st_[1] = (float)(tk % bar_ticks) / 12; st_[2] = (float)chi; st_[3] = (float)croot; st_[4] = rate / 0.8f; st_[5] = tk < hush_until; st_[6] = cell; st_[7] = (float)npc;
	for (int l = 0; l < NL; l++) { st_[8 + 3 * l] = pres[l] * (l == L_PAD && pad_snd() ? PAD_.gate : l >= L_PAD ? airg[l - L_PAD] : 1); st_[9 + 3 * l] = vu[l]; st_[10 + 3 * l] = (float)got[l]; } return st_;
}
#ifndef CX_DEVICE
EXPORT float *cx_log(void) { return nlog; }
EXPORT int cx_logn(void) { return nlogn; }
#endif
EXPORT int cx_got(int l) { return got[l % NL]; }
EXPORT int cx_room(int l) { return lq_channel(LG_OF[l % NL]); }
EXPORT float cx_get(int i) { return i < GK ? gp[i] : lp_[(i - GK) / LK % NL][(i - GK) % LK]; }
EXPORT void cx_set(int i, float v)
{
	if (i < 0 || i >= GK + NL * LK) return;
	if (i < GK) { const float was = gp[i]; gp[i] = v; if (was == v) return; if (i == G_CHORDS || i == G_CSPEED || i == G_KEY || i == G_SCALE) want_chords = 1; if ((i >= G_ECHO && i <= G_RSIZE) || i == G_ETYPE || i == G_LIVE || i == G_LTIME) space_(); if (i == G_BPM) space_(); if (i == G_LEVEL && !want_deal) for (int l = 0; l < NL; l++) dials(l); return; }
	const int l = (i - GK) / LK, k = (i - GK) % LK; const float was = X(k); X(k) = v; if (was == v) return;
	if (k == K_SND) want_deal = 1; else if (k <= K_ROM || k == K_TRIM || k == K_OFF || k >= K_TONE) { if (!want_deal) dials(l); if (l == L_PAD && (k == K_OCT || k == K_OFF)) PAD_.again = 1; if (k == K_OCT && !want_deal) dials(l); } else if (k == K_ROLL || k == K_TRICK) { ZERO(M[l]); M[l].chord = -1; if (l < 2) okpan_[l] = 0; if (l == L_PAD) PAD_.again = 1; if (bt.l == l) bt.l = -1; if (br.l == l) br.l = -1; }
	if (l == L_PAD && k >= K_D0 && k <= K_D3) PAD_.again = k == K_D0 || k == K_D3;
}
EXPORT void cx_apply(void) { if (want_deal) { want_deal = 0; deal(); } }
/* from the top: the same seed plays the same piece again */
EXPORT void cx_start(void)
{
	const u32 seed = (u32)gp[G_SEED] * 2654435761u + 12345; if (want_deal) { want_deal = 0; deal(); } lq_init(seed | 1); glag_pre = gl_ext_pre; gl_ext_pre = my_pre;
	dice = seed ^ 0x9E3779B9u; lab_seed(seed); clear(); own_clear(); meld_clear(); ZERO(hear24); hearp_ = 0.2f; hear_w = 0; ZERO(lightd); ZERO(ol_); ZERO(hl_); ZERO(okpn); ZERO(okat); ZERO(ein); ZERO(eot); ewas = rwas = -1; ehand = 1; hd.next = hd.until = 0; hd.what = 0; hd.who = hd.ek = -1; hd.rep = 0; gl_echo_x(1); busy_ = 0; step16 = 0; okpan_[0] = okpan_[1] = 0; ZERO(M); ZERO(PAD_); ZERO(ear_); ZERO(CO); for (int i = 0; i < 128; i++) Q[i].kind = -1; for (int i = 0; i < 64; i++) BQ[i].kind = -1; ZERO(EV);
	for (int l = 0; l < NL; l++) { M[l].chord = -1; pres[l] = 0; vu[l] = 0; want_[l] = 1; } tk = 0; now_t = 0; bms = 0; hush_until = half_stop = 0; mult = wantmult = 1; turn_[0] = turn_[1] = turned_ = 0; kickage = 9; cell_song = (int)(R() * 3.99f); cell_i = cell_left = 0; bt.l = br.l = -1; PAD_.again = 1; chords_seen = 0; for (int b = 0; b < 4; b++) pl_[b].pan = pl_[b].far = pl_[b].snd = 0, pl_[b].l = pl_[b].r = 1; placed = 1;
	G.root = (signed char)(48 + ((int)gp[G_KEY] + 6) % 12 - 6); G.scale = (signed char)cl(gp[G_SCALE], 0, 17); go_chord(0); own_chord(); want_chords = 0; space_(); kit_lanes(); form_bar(0); for (int l = 0; l < NL; l++) { pres[l] = want_[l]; dials(l); } if (texk >= 0) cx_tex_kind(texk, seed);
}
EXPORT void cx_init(void)
{
	lab_init(); q_clear(); G.star = SLOTS; drive_off(); life_off(); for (int s = 0; s < SLOTS; s++) G.mod[s] = 0, var[s] = 3; clear(); lq_init(1); lq_world(3, 1); lq_world(4, 0);
	static const float D_[LK] = {-1, 1, 0, 0, 2, 0.5f, 0, 0, 0, 0, 0.5f, 0.5f, 0.5f, 0.5f, 0, 0, 0, 0, 0, 0, -1, -1, -1, -1}; for (int l = 0; l < NL; l++) { for (int k = 0; k < LK; k++) lp_[l][k] = D_[k]; slot_[l] = -1; got[l] = -1; }
	gp[G_BPM] = 100; gp[G_CSPEED] = 2; gp[G_ROOM] = 1; gp[G_ELEV] = 0.4f; gp[G_EFB] = 0.4f; gp[G_RLEV] = 0.5f; gp[G_RSIZE] = 0.5f; gp[G_FEVERY] = 2; gp[G_FDEPTH] = 0.5f; gp[G_TFAR] = 0.6f; gp[G_SEED] = 1; gp[G_ASPEED] = 1; gp[G_AWIDE] = 0.7f; gp[G_HFAR] = 0.6f; gp[G_HOFT] = 1; gp[G_FX0] = gp[G_FX1] = 0.45f; gp[G_FX2] = 0.2f; gp[G_FX3] = 0.3f; gp[G_EDARK] = 0.5f; gp[G_EROUGH] = 0.35f; gp[G_LREP] = 0.5f; cx_start();
}
#ifdef CX_DEVICE
/* for the player: the settings themselves, to change several at once, and what has to hear of it */
float *cx_all(void) { return gp; }
float *cx_of(int l) { return lp_[l]; }
void cx_dials(int l) { if (!want_deal) dials(l); }
void cx_space(void) { space_(); }
long cx_ticks(int *bar) { *bar = bar_ticks; return tk; }
float cx_in(int l) { return pres[l]; }
#endif
