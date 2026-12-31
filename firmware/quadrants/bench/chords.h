/* SPDX-License-Identifier: MIT
 * The chords. A step is a place in the scale, a scale of its own if it has one, and how many eighths it lasts; t spells the
 * chord out where the scale can't. Number 8 is the owner's own progression (GP_TIDE in the Living LFO), lengths and all. */
typedef struct { signed char deg, sc, len, semi, t[4]; } cstep;
#define D_(d, l) {d, -1, l, 0, {0}}
#define S_CH(d, s, l) {d, s, l, 0, {0}}
#define T_CH(d, s, l, r, a, b, c, e) {d, s, l, r, {a, b, c, e}}
static const cstep CH0[] = {D_(0, 64)}, CH1[] = {D_(0, 64), D_(-2, 64)}, CH2[] = {D_(0, 32), D_(3, 32), D_(-2, 32), D_(0, 32)}, CH3[] = {D_(0, 32), D_(-2, 32), D_(2, 32), D_(-1, 32)}, CH4[] = {D_(0, 64), D_(5, 32), D_(3, 32)};
static const cstep CH5[] = {S_CH(-2, 1, 16), S_CH(-1, 1, 16), S_CH(-3, 1, 16), S_CH(0, 1, 16)};                                      /* the royal road */
static const cstep CH6[] = {S_CH(0, 1, 32), S_CH(-2, 1, 16), S_CH(3, 1, 16), S_CH(1, 1, 16), T_CH(-3, 8, 16, -5, 0, 4, 10, 13), S_CH(0, 1, 32)};    /* the noir turn: V7 with its flat ninth */
static const cstep CH7[] = {S_CH(0, 6, 16), S_CH(0, 9, 16), S_CH(0, 5, 16), S_CH(0, 9, 16)};                                        /* one root, scales trading places: hirajoshi, in, insen, in */
static const cstep CH8[] = {T_CH(-3, 1, 12, -5, 0, 3, 7, 14), T_CH(3, 1, 4, 5, 0, 3, 7, 12), T_CH(-2, 1, 11, -4, 0, 4, 7, 14), T_CH(2, 1, 4, -5, 0, 3, 8, 12), T_CH(-3, 1, 4, -2, 0, 4, 9, 12), T_CH(3, 1, 13, 5, 0, 3, 7, 17), T_CH(0, 1, 6, 0, 0, 3, 7, 14), T_CH(2, 1, 10, 3, 0, 4, 7, 14)};
static const cstep CH9[] = {T_CH(0, 1, 16, 0, 0, 3, 7, 12), T_CH(0, 8, 16, 0, 0, 3, 7, 11), T_CH(0, 1, 16, 0, 0, 3, 7, 10), T_CH(0, 0, 16, 0, 0, 3, 7, 9), T_CH(3, 1, 16, 5, 0, 3, 7, 14), T_CH(-3, 8, 16, -5, 0, 4, 10, 13)};    /* one voice sinking inside the chord */
static const cstep CH10[] = {T_CH(3, 7, 16, 5, 0, 4, 11, 14), T_CH(3, 10, 16, 5, 0, 3, 9, 14), T_CH(2, 7, 16, 4, 0, 3, 10, 17), T_CH(-2, 7, 8, -3, 0, 3, 10, 14), T_CH(1, 7, 8, 2, 0, 3, 10, 14)};    /* the sigh: the major four turns minor (Umbrella) */
static const struct { const cstep *s; int n; } HARM[] = {{CH0, 1}, {CH1, 2}, {CH2, 4}, {CH3, 4}, {CH4, 3}, {CH5, 4}, {CH6, 6}, {CH7, 4}, {CH8, 8}, {CH9, 6}, {CH10, 5}};
#define NHARM ((int)(sizeof HARM / sizeof HARM[0]))
#ifdef LAB_TIGHT
#define NSC 18
static float qq[15];
#define FORCED (qq[0] >= 0)
#define FORCED_ (int)qq[0]
#else
#define NSC 11
#define FORCED 0
#define FORCED_ 0
#endif
static const signed char SC[NSC][8] = {{7, 0, 2, 3, 5, 7, 9, 10}, {7, 0, 2, 3, 5, 7, 8, 10}, {7, 0, 1, 3, 5, 7, 8, 10}, {7, 0, 2, 4, 6, 7, 9, 11}, {5, 0, 3, 5, 7, 10, 0, 0}, {5, 0, 1, 5, 7, 10, 0, 0}, {5, 0, 2, 3, 7, 8, 0, 0},
	{7, 0, 2, 4, 5, 7, 9, 11}, {7, 0, 2, 3, 5, 7, 8, 11}, {5, 0, 1, 5, 7, 8, 0, 0}, {7, 0, 2, 4, 5, 7, 8, 11}
#ifdef LAB_TIGHT
	, {7, 0, 2, 4, 5, 7, 9, 10}, {5, 0, 2, 4, 7, 9, 0, 0}, {5, 0, 2, 5, 7, 9, 0, 0}, {7, 0, 1, 4, 5, 7, 8, 10}, {7, 0, 1, 4, 5, 7, 8, 11}, {6, 0, 3, 5, 6, 7, 10, 0}, {6, 0, 2, 4, 6, 8, 10, 0}      /* mixolydian, major pentatonic, yo, phrygian dominant, double harmonic, blues, whole tone */
#endif
};
static int cdeg, cs_, chi, chn; static long chl; static const cstep *chs = CH0;
static void chord_at(int i) { const int h = G.prog; chi = i % HARM[h].n; chs = &HARM[h].s[chi]; cdeg = chs->deg; cs_ = FORCED ? FORCED_ : chs->sc >= 0 ? chs->sc : G.scale; chl = chs->len * 2; chn++; }
static float deg2m(int d) { const signed char *s = SC[cs_]; const int n = s[0]; int o = d / n, r = d % n; if (r < 0) { r += n; o--; } return G.root + 12 * o + s[1 + r]; }
static float chord(int i)
{
	if (chs->t[2] && !FORCED) { static const signed char W[8] = {0, 2, 1, 3, 3, 2, 1, 3}, O[8] = {0, 0, 0, 0, 0, 12, 12, 12}; const int k = W[i & 7]; return G.root + chs->semi + chs->t[k] + O[i & 7]; }
	static const signed char C[8] = {0, 4, 2, 6, 8, 4, 9, 11}; const int seven = SC[cs_][0] > 5; return deg2m(cdeg + (seven ? C[i & 7] : i));
}
