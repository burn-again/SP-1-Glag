/* SPDX-License-Identifier: MIT
 * Side C's open water, included by sidec.c with QD_OPEN (OPEN_WATER.md): a slider on its way from one piece to the next, or to one of side A's harbors
 * where there is no piece.
 *
 * Home goes on, with its notes, key and tempo. The players change one at a time, on a bar line, the pulled slider's own first: from then on the
 * next piece's instrument plays home's notes. A part the next piece lacks goes. One that home lacks comes with the next piece's own notes: its rules
 * play along from the bar the first player changes in, at home's tempo and on home's bar lines, and what they play is moved to the nearest tone of
 * home's chord. The middle has side A's glue. Once all four sliders are in the next harbor it goes on alone from there (sidec.c, due_).
 *
 * One slider leads at a time: another's harbor waits until this one is back, or there. */
enum { P_PAD, P_LOW, P_ARP, P_MEL, P_ANS, P_BASS, P_COMP, P_MORE, P_DRUMS, P_HATS, P_WIND, P_SIREN, P_HAMMER, PARTS_C };      /* (pack.py) */
#define GONE 255                        /* a place without a channel: nobody plays there */
#define WAYS 12
#define KEPT 24                         /* notes of a bar, for the remix */
#define OW_LAST {12, 0, 8, 5, 5, 2, 2, 0, 5, 0, 0, 5, 5}    /* the part that is loudest in each piece at x1 */
/* frozen on the way: how loud the held chord is asked to be, dB, so that it comes out about as loud as the piece is at home over two minutes (a dark one is
 * asked for more than that, a bright one for less) */
#define OW_ICE {-29, -23, -26, -17, -21, -21, -31, -18, -24, -16, -21, -26, -22}
/* no player may be louder than the one it takes over from, on the same notes; and no new one louder than all of home less 2 dB: halves of a dB off, by
 * home, slider and way (made by host/ways.c). As the slider goes on it comes back to half of that */
#include "sidec/ways.h"
/* and the whole of a way, by home, slider and how far along it is (made by sidec/water/lift.py): up where next to nothing is left, down where it
 * would clip; half dB */
#include "sidec/lift.h"
/* and a glue's texture is some 7 dB under what plays, by home and slider: halves of a dB, measured on the host */
static const int8_t OW_TEX[13][4] = {{0}, {0}, {0, 3, 0, 0}, {0, 0, -18, 0}, {18, 0, 12, 0}, {0, 0, -22, 0}, {-1, 5, 12, 0}, {0, 0, 12, 0}, {0}, {0, 16, 16, 0}, {0, 14, 0, 0}, {0, 0, 8, 0}, {-1, 2, 3, 2}};
typedef struct { int8_t h, d; uint8_t part, slot; float at; } sc_way;           /* one player's: home's and the next piece's, or -1; the place it has; where it changes */
static struct {
	sc_player pl[SEVEN];
	sc_kit kit;
	sc_copy wind, hammer;
	uint8_t part[SEVEN], n;                 /* what each place plays; how many places */
	uint16_t two, even;
	uint8_t kit_two, wind_two;              /* those (bits) that go by the next piece's own movements; and side A's own, who have none */
	const sc_piece *d;                      /* the next piece, or 0 */
	uint8_t to, lead, ways;                 /* the harbor it is on the way to, or NO; by which slider */
	sc_way w[WAYS];
	uint16_t away;                          /* the ways (bits) that are the next piece's by now */
	int8_t q, last;                         /* the one changing in this bar, or -1; the one that did last */
	uint32_t since;                         /* and when (G.life) */
	float v[4], p[4], mid[4];               /* where the sliders are; how far from home, how near the middle */
	float much[8], est;                     /* the glues, eased; the points it takes */
	uint8_t glue, glue2, by, by2;           /* the glues, O_: the slider's nearest its middle, and the next one's on top; and which sliders */
	uint8_t head, slice, tape;              /* the echo's head and how many sixteenths, or 4: the reverb held; 1 + a texture */
	uint8_t s, bar, again;                  /* the sixteenth of the bar; bars; side C is what comes back */
	uint16_t sit;                           /* the ways (bits) that sit this bar out */
	float share[SEVEN + 3], rest[SEVEN + 3];        /* each place's level here: of the players, the kit, the wind and the hammer */
	float x[SEVEN + 3];                     /* what they go to */
	float tex, lift;                        /* how loud a glue's texture is; and the whole way */
	float trim[WAYS];                       /* each way's OW_TRIM as it is now, a factor */
	uint32_t ph[4], heard[12];              /* the waves; when each tone was last heard */
	float wave[4], stir[4], was[4];
	uint16_t ch16, chlen;                   /* sixteenths since the last chord, and how many the one before had */
	uint8_t on;                             /* the next piece's rules (G.set's other set): 1 its first ms is read, 2 they play along */
	uint32_t ms;                            /* how far in they are */
	float bpm, unit, bar_at;                /* their sixteenths a minute, their bar and where it began, as G has them */
	struct { uint8_t who, n, vel, key[5]; } chord;  /* the chord they are on */
	uint8_t echo;                           /* and their echo's length */
	float rate, even_, frac;                /* their ms to one of home's; and a little more or less, so that the bar lines meet */
	uint8_t skip;                           /* read, and not played */
	struct { float now, step, to; uint32_t left; } two_[STREAMS];
	struct { uint16_t t, ms; uint8_t who, note, vel; } kept[2][KEPT];
	uint8_t have[2], cut[8];
	uint32_t dice;
	sc_player a[2];                         /* side A's: the notes' and the pad's */
} W;
#define KIT W.kit
#define WIND W.wind
#define HAMMER W.hammer
#define MANY W.n
#define AWAY(i) (G.pl[i].ch == GONE)
#define SHARE(i) (W.share[i] * W.rest[i])
#define QUIET(i) (W.rest[i] <= 0.0f)     /* it sits this bar out, and has faded: no notes, which costs nothing */
#define KIT_SHARE (W.share[SEVEN] * W.rest[SEVEN])
#define WIND_SHARE (W.share[SEVEN + 1] * W.rest[SEVEN + 1])
#define KNOCK_SHARE W.share[SEVEN + 2]
#define SC_NOW(next, j) ((next) ? W.two_[j].now : G.s[j].now)
#define MOVES_(j) SC_NOW(W.wind_two, j)
#define NOW_OF(i, j) ((W.even >> (i)) & 1 ? 1.0f : SC_NOW((W.two >> (i)) & 1, j))
#define KIT_NOW (W.kit_two == 2 ? 1.0f : SC_NOW(W.kit_two, W.kit.move))
#define OW_SLICE ((float)W.slice * G.unit * (1.0f / 16.0f))

static const float C_GLUES[8] = {0, 0, 0, 1.4f, 4.0f, 5.3f, 7.0f, 7.5f};
static void end_(held *h);
static void put(int who, int note, int vel, int left, int chord, int no, int wait);
static void dress(int i);
static void hit(int b, float vel);
static void let_(int who, int no);
static void second_(int h);
static void tempo_(int stop, float bpm);
static void ow_rate(void);
static float all_(void);
static uint32_t byte_(void);
static uint32_t many(void);
static uint32_t two(void);
static float value(int s);
static float bpm_(void);
static float unit_(float bpm);
static void moves(float to_, float *now, float *step, float *to, uint32_t *left);
static int rd_;
static const sc_piece *piece_of(int h);
static float ow_cost(void)
{
	const float a = TAKES[G.p - PIECE], b = W.d ? TAKES[W.d - PIECE] : 45.0f;
	return a + (W.to != NO ? (b - a) * W.p[W.lead] : 0.0f) + C_GLUES[W.glue] + C_GLUES[W.glue2];
}
/* what the glues, the waves and a change add to a player's sends and tone (i -1: the kit) */
static int changing(int i) { return W.q >= 0 && W.w[W.q].slot == (i < 0 ? SEVEN : i); }
static float MORE_ECHO(int i)
{
	const float x = (float)((vw.step - 1u) & 31u) * (1.0f / 32.0f), two_ = 1.0f - 8.0f * (x < 0.5f ? 0.5f - x : x - 0.5f) * 0.5f;
	float e = W.much[O_ECHO] * (0.24f + 0.12f * two_) + 0.15f * W.much[O_SLICE] + 0.20f * W.much[O_HAZE];
	if (W.to == NO)
		return e;
	if (i < 0)
		e += 0.35f * (W.wave[1] > 0.0f ? W.wave[1] : 0.0f);
	return e + (changing(i) ? 0.20f : 0.0f);
}
static float MORE_VERB(int i) { return 0.20f * W.much[O_HELD] + 0.18f * W.much[O_FROZEN] + (W.to != NO && changing(i) ? 0.25f : 0.0f); }
static float MORE_TONE(int i) { return W.to != NO && W.part[i] == P_PAD ? 0.20f * (W.wave[0] + W.wave[2]) : 0.0f; }
/* the echo and the room lean, too; the room's kind and size and the echo's length stay home's */
static void ow_space(float g[3], float *size, float *tail, float *level)
{
	(void)size;
	const float most = g[1] > 0.88f ? g[1] : 0.88f;         /* (it swells no further) */
	if (W.to != NO && (!W.d || W.on)) {
		const int late_ = G.p->h == 10 || G.p->h == 8;          /* (pads that never let go: they would pile up in a bigger room) */
		const float x = W.p[W.lead] * (late_ ? W.p[W.lead] * W.p[W.lead] : 1.0f);
		const sc_piece *d = W.d;
		const float e = !d ? 0.45f : d->no_echo ? 0.0f : clamp01(clamp01(0.15f + 0.9f * W.two_[16].now + 0.4f * (W.two_[17].now - 0.5f)) + d->echo);
		g[1] += (e - g[1]) * x;
		if (!d)
			g[2] += (0.45f - g[2]) * x;
		else if ((d->room == GR_SMALL) == (G.p->room == GR_SMALL) && d->room != 9 && G.p->room != 9) {
			const float r = clamp01(0.15f + 0.8f * W.two_[19].now);
			const int small = d->room == GR_SMALL;
			g[2] += (clamp01(small ? r : r + d->verb) - g[2]) * x;
			*tail += (d->tail - *tail) * x;
			*level += ((small ? 1.0f + d->verb * (1.0f / 0.6f) : 1.0f) - *level) * x;
		}
	}
	if (W.to != NO)
		g[1] += 0.15f * W.wave[3] - 0.12f * W.wave[0];
	g[1] += 0.20f * W.much[O_ECHO] + 0.08f * W.much[O_SLICE];
	g[1] = g[1] > most ? most : g[1] < 0.0f ? 0.0f : g[1];
}
static uint32_t ow_rand(void) { return (W.dice = W.dice * 1664525u + 1013904223u) >> 16; }
#define C_IS(g) (W.glue == (g) || W.glue2 == (g))
static int notes_(int part) { return part == P_ARP || part == P_MEL || part == P_ANS || part == P_MORE; }

/* ---- a player's place ---- */
static int glags(const sc_piece *p)     /* the place that is Glag's kit, or -1 */
{
	for (int i = 0; p && p->kit.how == 1 && i < p->n; i++)
		if (PLAYER[p->first + i].kind == GV_KIT && PLAYER[p->first + i].ch < 4)
			return i;
	return -1;
}
static const sc_player *next_(int d) { return W.d ? &PLAYER[W.d->first + d] : &W.a[d]; }
static int part_next(int d) { return W.d ? ROLE[W.d->first + d] : d ? P_PAD : P_ARP; }
static float level_next(void) { return (W.d ? W.d->level : 1.0f) / G.p->level; }
/* a channel of that kind that nobody has, or GONE. (own: the one it has now will be free) */
static int channel(int kind, int own)
{
	const int from = kind < 4 ? 0 : kind < 7 ? 4 : 7, to = kind < 4 ? 4 : kind < 7 ? 7 : 8;
	for (int c = from; c < to; c++) {
		int taken = 0;
		for (int i = 0; i < W.n; i++)
			taken |= i != own && W.pl[i].ch == c;
		if (!taken)
			return c;
	}
	return GONE;
}
static int could(const sc_way *w)       /* is there a channel for whom it is to be? */
{
	if (w->d >= 0 && w->h < 0 && W.d && W.on < 2)   /* (it plays the next piece's own notes: they are to be there) */
		return 0;
	if (w->part >= P_DRUMS || w->d < 0 || (W.away & (1u << (w - W.w))))
		return 1;
	return channel(next_(w->d)->ch, w->h >= 0 ? w->h : -1) != GONE;
}
static void off_(int i)                 /* nobody there any more */
{
	const int c = W.pl[i].ch;
	for (int j = 0; j < MOST; j++)
		if (H[j].on && H[j].who == i) {
			const held was = H[j];
			end_(&H[j]);
			if (was.chord && was.left > 100000) {   /* (its chord: struck again by the next) */
				H[j] = was;
				H[j].on = 1;
			}
		}
	if (c < 4) {
		gl_ch_gain(c, 0.0f);
		gl_dials(c, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f);
		gl_ch_anew(c);
	} else if (c < 7)
		tiny[c - 4].on = tiny[c - 4].q.on = 0;
	else if (c == 7) {
		air_cut();
		air_dials = 0;
		air_wear(0);
		memset(line_, 0, sizeof line_);
	}
	W.pl[i].ch = GONE;
	G.dyn[i] = 0.0f;
}
/* place i is to be p's, who plays the notes of `of` (0: its own); g: as loud as it is there */
static void on_(int i, const sc_player *p, const sc_player *of, float g)
{
	off_(i);
	const int c = channel(p->ch, i);
	if (c == GONE) {
		for (int j = 0; j < MOST; j++)
			if (H[j].on && H[j].who == i)
				H[j].on = 0;
		return;
	}
	W.pl[i] = *p;
	W.pl[i].ch = (uint8_t)c;
	W.pl[i].gain *= g;
	if (of) {
		W.pl[i].move = of->move;
		W.pl[i].pad = of->pad;
		W.pl[i].ref = of->ref;
		W.pl[i].poly = c == 7 ? 3 : of->poly;
	}
	dress(i);
}

/* ---- home: a piece as it is ---- */
static void kit_on(const sc_kit *k, float g, int two_)
{
	drums_cut();
	W.kit = *k;
	W.kit.gain *= g;
	W.kit_two = (uint8_t)two_;
	if (k->how == 2)
		side_drums(k->kit, 0.7f, k->echo, k->verb);
}
static void alone(void)                 /* no way to anywhere */
{
	W.to = NO;
	W.q = W.last = -1;
	W.ways = 0;
	W.away = W.sit = 0;
	W.glue = W.glue2 = W.head = W.tape = 0;
	W.d = 0;
	W.on = 0;
	W.lift = 1.0f;
	for (int i = 0; i < SEVEN + 3; i++)
		W.share[i] = W.rest[i] = W.x[i] = 1.0f;
	W.two = W.even = W.kit_two = W.wind_two = 0;
	vw.water = vw.water2 = vw.rest = 0;
}
static void ow_home(const sc_piece *p)
{
	alone();
	memcpy(W.pl, &PLAYER[p->first], p->n * sizeof *W.pl);
	memcpy(W.part, &ROLE[p->first], p->n);
	W.n = p->n;
	W.kit = p->kit;
	W.wind = p->wind;
	W.hammer = p->hammer;
	memset(W.heard, 0, sizeof W.heard);
	W.have[0] = W.have[1] = 0;
	W.ch16 = 0;
	W.chlen = 64;
	G.pl = W.pl;
	W.s = 255;
	for (int i = 0; i < 4; i++) {
		W.v[i] = W.was[i] = vw.v[i];
		W.stir[i] = 0.35f;
	}
	if (!W.dice)
		W.dice = vw.seed ^ 0xA511E9B3u;
	fs[2] = fader[2] = 0.0f;
	gain[2] = 1.0f;
}
static void ow_taken(void) { W.again = 0; }
static void ow_left(void)
{
	alone();
	fs[2] = 0.0f;
	for (int g = 0; g < 8; g++)
		W.much[g] = 0.0f;
}
static void ow_land(int h) { W.again = piece_of(h) == 0; }
/* side A, in a harbor that has no side C, and the sliders are where there is one: that one, or -1 */
static int ow_again(void)
{
	const int c = W.again ? sea_corner() : -1;
	return c >= 0 && c != chr.now && piece_of(c) ? c : -1;
}

/* ---- the way to another ---- */
/* side A's players: what they are there, as side C has players */
static void from_a(int h)
{
	const uint8_t *in = qd_harbor_at(h)->inst;
	static const sc_player NOBODY = {.ch = GONE};
	W.a[0] = W.a[1] = NOBODY;
	for (int j = 0; j < 2; j++) {
		const int q = j ? 3 : 0;
		if (in[q] == NO)
			continue;
		const preset_def *p = &(j ? PAD : ARP)[in[q]];
		const int air = j ? pad_airs(in[q]) : 0;
		W.a[j] = (sc_player){.kind = air ? (uint8_t)air : p->voice, .ch = air ? 7 : 0, .poly = air ? 3 : 4, .pad = (uint8_t)j, .ref = 1.0f, .gain = p->level * (1.0f / 0.7f),
			.tn = 0.5f, .len = 0.5f, .e0 = p->echo, .v0 = p->verb, .pan = 0.5f, .chr = p->chr, .we = 1.0f, .wv = 1.0f, .a = j ? 0.35f : 0.012f, .d = j ? 2.0f : 0.5f, .s = j ? 0.85f : 0.75f, .r = j ? 1.4f : 0.75f};
	}
}
/* who becomes whom: the same part, or one like it; then in which order, the pulled slider's own first and home's loudest last */
static void begin_way(int i)
{
	static const uint8_t LAST[PIECES] = OW_LAST;
	static const uint8_t OWN[4][4] = {{P_ARP, P_MEL, P_ANS, P_COMP}, {P_DRUMS, P_HATS, P_HAMMER, P_DRUMS}, {P_PAD, P_MORE, P_WIND, P_PAD}, {P_LOW, P_BASS, P_LOW, P_BASS}};
	static const uint8_t LIKE[PARTS_C] = {1, 2, 3, 3, 3, 2, 1, 3, 4, 4, 5, 6, 7};
	const int h = sidec.at, to = h ^ (8 >> i), kh = glags(G.p);
	sc_way got[WAYS];
	int n = 0;
	uint32_t taken = 0;
	W.to = (uint8_t)to;
	W.lead = (uint8_t)i;
	W.d = piece_of(to);
	if (!W.d)
		from_a(to);
	const int kd = glags(W.d), nd = W.d ? W.d->n : 2;
	for (int a = 0; a < G.p->n; a++)
		if (a != kh)
			got[n++] = (sc_way){(int8_t)a, -1, W.part[a], (uint8_t)a, 0.0f};
	const int last = LAST[G.p - PIECE], both = !W.d && last == P_HAMMER;      /* (home's pad stays: the next one comes to it, below) */
	for (int like = 0; like < 2 && !both; like++)
		for (int d = 0; d < nd; d++)
			for (int a = 0; a < n && !((taken >> d) & 1); a++)
				if (d != kd && next_(d)->ch != GONE && got[a].d < 0 && (like ? LIKE[got[a].part] == LIKE[part_next(d)] : got[a].part == part_next(d))) {
					got[a].d = (int8_t)d;
					taken |= 1u << d;
				}
	/* (room tone is its hammer, and next to silent without it: that goes last, on F2's way too) */
	int slot = G.p->n;
	for (int d = 0; d < nd; d++)
		if (d != kd && !((taken >> d) & 1) && next_(d)->ch != GONE && slot < SEVEN && n < WAYS - 3)
			got[n++] = (sc_way){-1, (int8_t)d, (uint8_t)part_next(d), (uint8_t)slot++, 0.0f};
	const int kit = W.d ? W.d->kit.how != 0 : qd_harbor_at(to)->inst[1] >= QD_HEAVY && qd_harbor_at(to)->inst[1] != NO;
	if (G.p->kit.how || kit)
		got[n++] = (sc_way){G.p->kit.how ? 0 : -1, kit ? 0 : -1, P_DRUMS, SEVEN, 0.0f};
	if (G.p->wind.gain > 0.0f || (W.d && W.d->wind.gain > 0.0f))
		got[n++] = (sc_way){G.p->wind.gain > 0.0f ? 0 : -1, W.d && W.d->wind.gain > 0.0f ? 0 : -1, P_WIND, SEVEN + 1, 0.0f};
	if (G.p->hammer.gain > 0.0f || (W.d && W.d->hammer.gain > 0.0f))
		got[n++] = (sc_way){G.p->hammer.gain > 0.0f ? 0 : -1, W.d && W.d->hammer.gain > 0.0f ? 0 : -1, P_HAMMER, SEVEN + 2, 0.0f};
	/* the places of those that are still to come */
	for (int a = W.n; a < slot; a++) {
		W.pl[a].ch = GONE;
		G.dyn[a] = 0.0f;
	}
	W.n = (uint8_t)slot;
	W.ways = 0;
	uint32_t put_ = 0;
	for (int turn = 0; turn < 5; turn++)
		for (int j = 0; j < (turn ? n : 4); j++) {
			for (int a = turn ? j : 0; a < (turn ? j + 1 : n); a++) {
				if ((put_ >> a) & 1)
					continue;
				const int mine = got[a].h >= 0, is = turn == 0 ? got[a].part == OWN[i][j] && !(last == P_HAMMER && got[a].part == last) : turn == 1 ? mine && got[a].part != last : turn == 2 ? !mine : 1;
				if (is) {
					put_ |= 1u << a;
					W.w[W.ways++] = got[a];
				}
			}
		}
	for (int a = 0; a < W.ways; a++)
		W.w[a].at = W.ways < 2 ? 0.5f : 0.38f + 0.48f * (float)a / (float)(W.ways - 1);
	/* side A's harbors have next to nothing here before they are there: home's loudest stays until then; and where that is the hammer, which leaves
	 * silences, the pad too */
	for (int a = W.ways - 1; !W.d && a >= 0; a--)
		if (W.w[a].h >= 0 && W.w[a].d < 0 && (W.w[a].part == last || (both && W.w[a].part == P_PAD)))
			W.w[a].at = 2.0f;
	W.away = 0;
	W.s = 255;
	W.q = -1;
	W.ch16 = 0;
	W.on = 0;
	if (W.d)
		second_(to);
}
/* way a's player changes hands: to the next piece's, or back to home's */
static void turn_(int a)
{
	const sc_way *w = &W.w[a];
	const int to = !((W.away >> a) & 1), b = to ? w->d : w->h;
	const float g = to ? level_next() : 1.0f;
	static const sc_copy NONE;
	W.away ^= (uint16_t)(1u << a);
	vw.swaps++;
	W.share[w->slot] = 0.0f;
	if (w->part == P_DRUMS || w->part == P_HATS) {
		const int kh = glags(G.p);
		if (kh >= 0 && to)
			off_(kh);
		if (b < 0)
			W.kit.gain = 0.0f;
		else if (!to) {
			kit_on(&G.p->kit, 1.0f, 0);
			if (kh >= 0)
				on_(kh, &PLAYER[G.p->first + kh], 0, 1.0f);
		} else if (W.d && W.d->kit.how == 1) {     /* (Glag's: it needs a channel, too) */
			kit_on(&W.d->kit, g, w->h < 0);
			const int slot = kh >= 0 ? kh : W.n < SEVEN ? W.n : -1;
			if (slot >= 0) {
				if (slot == W.n) {
					W.pl[W.n].ch = GONE;
					W.part[W.n++] = P_HATS;
				}
				on_(slot, next_(glags(W.d)), 0, g);
				W.kit.ch = W.pl[slot].ch;
				W.kit.how = W.kit.ch == GONE ? 0 : 1;
				if (w->h < 0)
					W.two |= (uint16_t)(1u << slot);
			}
		} else if (W.d)
			kit_on(&W.d->kit, g, w->h < 0);
		else {
			const int p = qd_harbor_at(W.to)->inst[1];
			kit_on(&(sc_kit){2, (uint8_t)(p - QD_HEAVY), 7, G.p->kit.move, PERC[p].level * (1.0f / 0.7f), 0.0f, 0.0f, PERC[p].echo, PERC[p].verb}, g, w->h < 0 ? 2 : 0);
		}
		if (to && w->h >= 0)
			W.kit.move = G.p->kit.move;
		return;
	}
	if (w->part == P_WIND) {
		W.wind = b < 0 ? NONE : to ? W.d->wind : G.p->wind;
		W.wind.gain *= g;
		W.wind_two = to && w->h < 0;
		return;
	}
	if (w->part == P_HAMMER) {
		W.hammer = b < 0 ? NONE : to ? W.d->hammer : G.p->hammer;
		W.hammer.gain *= g;
		return;
	}
	W.two &= (uint16_t)~(1u << w->slot);
	W.even &= (uint16_t)~(1u << w->slot);
	if (b < 0) {
		off_(w->slot);
		return;
	}
	const sc_player *home = w->h >= 0 ? &PLAYER[G.p->first + w->h] : 0;
	on_(w->slot, to ? next_(b) : home, to ? home : 0, g);
	W.part[w->slot] = w->part;
	if (to && !home && W.d)
		W.two |= (uint16_t)(1u << w->slot);
	if (to && !home && !W.d)
		W.even |= (uint16_t)(1u << w->slot);
}

/* ---- the next piece's rules, playing along ---- */
static int tones(uint16_t *m)           /* home's chord; or what it has played in the last twelve seconds */
{
	int n = 0;
	*m = 0;
	for (int i = 0; i < MOST; i++)
		if (H[i].on && H[i].chord && H[i].who < G.p->n)
			*m |= (uint16_t)(1u << (H[i].note % 12));
	for (int i = 0; i < 12; i++)
		n += (*m >> i) & 1;
	for (int i = 0; i < 12 && n < 3; i++)
		if (W.heard[i] && G.life - W.heard[i] < 12000u)
			*m |= (uint16_t)(1u << i);
	return *m != 0;
}
static int nearest(int note)            /* the tone next to it, the lower one of two */
{
	uint16_t m;
	if (!tones(&m))
		return -1;
	for (int d = 0; d < 7; d++)
		for (int s = -1; s < 2; s += 2)
			if ((m >> ((note + s * d) % 12)) & 1)
				return note + s * d;
	return -1;
}
static int there(int d)                 /* the place where the next piece's own player d plays its own notes, or -1 */
{
	for (int a = 0; a < W.ways; a++)
		if (W.w[a].h < 0 && W.w[a].d == d && W.w[a].part < P_DRUMS && ((W.away >> a) & 1))
			return W.w[a].slot;
	return -1;
}
static int own_(int part)               /* does the next piece's drum, wind or hammer play by its own notes? */
{
	for (int a = 0; a < W.ways; a++)
		if (W.w[a].part == part && W.w[a].h < 0 && ((W.away >> a) & 1))
			return 1;
	return 0;
}
static void next_record(void)                 /* one record of theirs */
{
	const int b = (int)byte_(), x = b & 31;
	switch (b >> 5) {
	case R_NOTE: {
		const int note = (int)byte_(), vel = (int)byte_(), no = (int)byte_(), wait = (int)((float)many() / W.rate), ms = (int)((float)many() / W.rate);
		const int slot = there(x), k = slot < 0 || W.skip ? -1 : nearest(note);
		if (k > 0)
			put(slot, k, vel, ms < 25 ? 25 : ms, 0, no, wait);
		break;
	}
	case R_LET: {
		const int no = (int)byte_(), slot = there(x);
		if (slot >= 0)
			let_(slot, no);
		break;
	}
	case R_HIT: {
		const float v = (float)two() * (1.0f / 4095.0f);
		if (!W.skip && !G.froze && own_(P_DRUMS))
			hit(x, v);
		break;
	}
	case R_CHORD: {
		const int slot = there(x);
		W.chord.who = (uint8_t)x;
		W.chord.n = (uint8_t)byte_();
		W.chord.vel = (uint8_t)byte_();
		for (int j = 0; j < W.chord.n; j++) {
			const uint8_t k = (uint8_t)byte_();
			if (j < 5)
				W.chord.key[j] = k;
		}
		W.chord.n = W.chord.n > 5 ? 5 : W.chord.n;
		if (slot < 0 || W.skip)
			break;
		for (int i = 0; i < MOST; i++)
			if (H[i].on && H[i].who == slot)
				end_(&H[i]);
		for (int j = 0; j < W.chord.n; j++) {
			const int k = nearest(W.chord.key[j]);
			if (k > 0)
				put(slot, k, W.chord.vel, 90000, 0, 0, 0);
		}
		break;
	}
	case R_KNOCK: {
		const float hz = (float)two() * (1.0f / 16.0f), v = (float)two() * (1.0f / 4095.0f);
		if (W.skip || G.froze || !own_(P_HAMMER))
			break;
		X.env = 1.0f;
		X.ph = 0.0f;
		X.n = 0;
		X.f = hz * W.hammer.hz;
		X.vel = v;
		break;
	}
	case R_MOVE:
		moves(value(x), &W.two_[x].now, &W.two_[x].step, &W.two_[x].to, &W.two_[x].left);
		break;
	case R_SET:
		W.two_[x].now = value(x);
		W.two_[x].left = 0;
		break;
	default:
		if (x & 16)
			W.echo = (uint8_t)(x & 15);
		else if (x == 2) {
			(void)byte_();
			W.bpm = bpm_();
			W.unit = unit_(W.bpm);
			ow_rate();
		} else if (x == 1) {            /* a bar of theirs begins: how far is home's? It is made up for in the next one */
			const float into = (float)G.ms - G.bar, off = into > 0.5f * G.unit ? into - G.unit : into;
			W.bar_at = (float)rules_when(rd_);
			W.even_ = W.skip ? 1.0f : 1.0f + clampf_(off / G.unit, -0.1f, 0.1f);
		}
		break;
	}
}
static void ow_rate(void) { W.rate = W.on && W.unit > 0.0f ? W.unit / G.unit : 1.0f; }
static void second_records(void)        /* what there is at this ms of theirs */
{
	rd_ = G.set ^ 1;
	while (rules_due(rd_, W.ms))
		next_record();
}
static void second_ms(void)
{
	if (W.ms >= rules_upto(G.set ^ 1)) {
		G.late++;
		return;
	}
	second_records();
	W.ms++;
	for (int s = 0; s < STREAMS; s++)
		if (W.two_[s].left) {
			W.two_[s].now += W.two_[s].step;
			if (--W.two_[s].left == 0)
				W.two_[s].now = W.two_[s].to;
		}
}
static void second_to(float ms)         /* on to there, unheard */
{
	const uint32_t upto = rules_upto(G.set ^ 1), to = (uint32_t)(ms + 0.5f) < upto ? (uint32_t)(ms + 0.5f) : upto;
	if (to <= W.ms)
		return;
	W.skip = 1;
	W.ms = to - 1u;
	second_records();
	W.ms = to;
	W.skip = 0;
	for (int s = 0; s < STREAMS; s++)
		if (W.two_[s].left) {
			W.two_[s].now = W.two_[s].to;
			W.two_[s].left = 0;
		}
}
static void second_begins(void)         /* their beginning is there: the levels and the room as they are at first */
{
	W.on = 1;
	W.ms = 0;
	W.frac = 0.0f;
	W.even_ = W.rate = 1.0f;
	W.bar_at = 0.0f;
	W.chord.n = 0;
	for (int i = 0; i < STREAMS; i++)
		W.two_[i].left = 0;
	W.skip = 1;
	second_records();
	W.skip = 0;
}
/* The next piece is home: it goes on where it is, from its next bar line, which is home's. Before the players change: 1, and it is there */
static int ow_on(const sc_piece *p)
{
	if (W.to != p->h || W.d != p || W.on < 2)
		return 0;
	const float into = (float)W.ms - W.bar_at;
	if (into > 0.25f * W.unit)
		second_to(W.bar_at + W.unit);
	return 1;
}
/* and after */
static void ow_goes_on(void)
{
	G.ms = W.ms;
	G.bar = (float)W.ms - W.bar_at > 0.25f * W.unit ? (float)W.ms : W.bar_at;
	tempo_(G.want, W.bpm);
	G.at = G.bar + G.unit;
	G.echo = W.echo;
	memcpy(G.s, W.two_, sizeof G.s);
	for (int j = 0; j < W.chord.n; j++)
		put(W.chord.who, W.chord.key[j], W.chord.vel, 1 << 28, 1, 0, 0);
}
/* side A's have no rules: the lines their presets have there, on home's chord */
static void lines(uint32_t k)
{
	const uint8_t *in = qd_harbor_at(W.to)->inst;
	const float st = G.unit * (1.0f / 16.0f);
	const int slot = there(0), kit = own_(P_DRUMS) && !G.froze;
	for (int l = 0; l < QD_LANES; l++) {
		for (int j = 0; j < 2; j++) {
			if (j ? !kit : slot < 0)
				continue;
			const lane_def *d = &(j ? PERC[in[1]].lane : ARP[in[0]].lane)[l];
			if (k % d->div)
				continue;
			const uint32_t s = k / d->div % d->len, n = (uint32_t)((float)d->len * (0.35f * d->dens0 + 0.65f * d->dens1) + 0.5f);
			if ((s * n) % d->len >= n)
				continue;
			if (j) {
				hit(l | (s & 1 ? 4 : 0), clamp01(d->vel * (s ? 0.65f : 0.85f)));
				continue;
			}
			int note = (d->base ? d->base : 57) - 1;
			uint16_t m;
			if (!tones(&m))
				continue;
			for (uint32_t up = 1u + (s * 5u + (uint32_t)l * 2u) % 4u; up && note < 84; )
				up -= (m >> (++note % 12)) & 1;
			put(slot, note, (int)(100.0f * d->vel), (int)(st * (float)(d->div * d->gate) * (1.0f / 16.0f)) + 40, 0, 0, 0);
		}
	}
}

/* ---- home's notes as they come ---- */
static void ow_chord(void)
{
	W.chlen = W.ch16 < 16 ? 16 : W.ch16 > 128 ? 64 : W.ch16;
	W.ch16 = 0;
}
static int eighth(int *t)               /* of home's bar, and the ms into it */
{
	const int e = (int)(G.unit * 0.125f), ms = (int)((float)G.ms - G.bar), x = ms / (e ? e : 1);
	*t = x > 7 ? ms - 7 * e : ms - x * e;
	return x < 0 ? 0 : x > 7 ? 7 : x;
}
/* a note (who 255: a hit) of home's. 1: this eighth is another one's in the remix */
static int ow_note(int who, int note, int vel, int ms, int no, int wait)
{
	int t;
	const int e = eighth(&t);
	uint8_t *const n = &W.have[W.bar & 1];
	if (who != 255)
		W.heard[note % 12] = G.life | 1u;
	if (W.to == NO)
		return 0;
	if (*n < KEPT) {
		W.kept[W.bar & 1][*n].t = (uint16_t)(e * 8192 + (t > 8191 ? 8191 : t));
		W.kept[W.bar & 1][*n].ms = (uint16_t)(ms > 65535 ? 65535 : ms);
		W.kept[W.bar & 1][*n].who = (uint8_t)who;
		W.kept[W.bar & 1][*n].note = (uint8_t)note;
		W.kept[W.bar & 1][*n].vel = (uint8_t)vel;
		++*n;
	}
	if (C_IS(O_REMIX) && W.cut[e] != e)
		return 1;
	/* F1 near its middle: they fall an octave and come back */
	if (who != 255 && notes_(W.part[who]) && W.wave[0] < -0.45f && note >= 50) {
		put(who, note - 12, vel, ms, 0, no, wait);
		return 1;
	}
	return 0;
}
static void remix_ms(void)
{
	int t;
	const int e = eighth(&t), of = W.cut[e], b = (W.bar - 1) & 1;
	if (!C_IS(O_REMIX) || of == e)
		return;
	for (int i = 0; i < W.have[b]; i++)
		if (W.kept[b][i].t == of * 8192 + t) {
			if (W.kept[b][i].who != 255)
				put(W.kept[b][i].who, W.kept[b][i].note, W.kept[b][i].vel, W.kept[b][i].ms, 0, 0, 0);
			else if (!G.froze)
				hit(W.kept[b][i].note, (float)W.kept[b][i].vel * (1.0f / 255.0f));
		}
}

/* ---- each bar, sixteenth and ms of home's ---- */
#define MORE_COST ((W.d && sidec.at == 15 ? 10.0f : 0.0f) + (vw.stop == 2 ? 3.0f : 0.0f))
void sidec_zone(qd_zone *z, int set)
{
	const int go = set && W.to != NO && z->home == sidec.at;
	if (go && W.lead != z->at[2] && z->at[2] < 4 && W.p[z->at[2]] > 0.0f) {
		for (int a = 0; a < W.ways; a++)
			if ((W.away >> a) & 1)
				turn_(a);
		begin_way(z->at[2]);
	}
	const uint32_t away = z->at[0] | (uint32_t)z->at[1] << 8;
	for (int a = 0; go && W.lead == z->at[2] && a < W.ways; a++)
		if (((away ^ W.away) >> a) & 1)
			turn_(a);
	for (int i = 0; i < 4; i++) {
		if (set) {
			W.ph[i] = (uint32_t)z->wave[i] << 16;
			W.stir[i] = (float)z->stir[i] * (1.0f / 255.0f);
		} else {
			z->wave[i] = (uint16_t)(W.ph[i] >> 16);
			z->stir[i] = (uint8_t)(255.0f * W.stir[i] + 0.5f);
		}
	}
	if (!set) {
		z->at[0] = (uint8_t)W.away;
		z->at[1] = (uint8_t)(W.away >> 8);
		z->at[2] = W.to != NO ? W.lead : NO;
		z->at[3] = 0;
	}
}
static void rests_c(void)
{
	int n = 0, who[WAYS];
	for (int a = 0; a < W.ways; a++)
		if (W.w[a].part != P_HAMMER && ((W.away >> a) & 1 ? W.w[a].d : W.w[a].h) >= 0)
			who[n++] = a;
	/* (full bloom, on the way to another piece, takes some 15 more than the two between them, and x4 has more notes: measured) */
	W.est = sidec_cost() + MORE_COST;
	const int most = n - (n > 2 && W.est > OPEN_LIMIT_C) - (n > 3 && W.est > OPEN_LIMIT_C + 6.0f);     /* (too much: one of them has a bar off; or two) */
	W.sit = 0;
	for (int j = most; j < n; j++)
		W.sit |= (uint16_t)(1u << who[(W.bar + j) % n]);
	vw.rest = 0;
	for (int a = 0; a < W.ways; a++)
		if ((W.sit >> a) & 1)
			vw.rest |= W.w[a].part == P_PAD || W.w[a].part == P_LOW || W.w[a].part == P_BASS ? 8 : W.w[a].part >= P_WIND || W.w[a].part == P_MORE ? 4 : W.w[a].part >= P_DRUMS ? 2 : 1;
}
static int wants(int a) { return W.p[W.lead] > W.w[a].at - ((W.away >> a) & 1 ? 0.05f : 0.0f); }
/* What is held is caught again. Home's chord on a voice that dies away: struck once a bar. A pad that is new to home: home's chord, three notes of it
 * from E3 up, and again when that changes */
static int dies(const sc_player *p)
{
#define V_(x) (1ull << GV_##x)
	const uint64_t they = V_(BELLS) | V_(PIANO) | V_(MARIMBA) | V_(KALIMBA) | V_(ARP) | V_(EP) | V_(GONG) | V_(PIZZ) | V_(TAILS) | V_(GLOW) | V_(SEQ) | V_(FUNK) | V_(HARP) | V_(HARPSI) | V_(MBOX) | V_(KOTO) | V_(UPRIGHT) | V_(VIBES) | V_(RHODES) | V_(GUITAR);
#undef V_
	return p->ch != 7 && (p->s < 0.3f || ((they >> p->kind) & 1));
}
static void caught(void)
{
	for (int a = 0; a < W.ways; a++) {
		const int i = W.w[a].slot, fresh = W.w[a].h < 0 && W.w[a].part == P_PAD;
		if (!((W.away >> a) & 1) || W.w[a].d < 0 || W.w[a].part >= P_DRUMS || W.pl[i].ch == GONE)
			continue;
		uint16_t m = 0;
		int n = 0;
		if (fresh && !tones(&m))
			continue;
		for (int j = 0; j < MOST; j++) {
			if (!H[j].on || H[j].who != i || H[j].left < 45000)
				continue;
			const held was = H[j];
			if (fresh) {
				n += (m >> (was.note % 12)) & 1;
				if (!((m >> (was.note % 12)) & 1))
					end_(&H[j]);
			} else if (was.chord && was.on == 2 && dies(&W.pl[i])) {
				end_(&H[j]);
				H[j] = was;
				H[j].on = 1;
			}
		}
		for (int note = 52, last = 0; fresh && !n && note < 76 && last < 3; note++)
			if ((m >> (note % 12)) & 1) {
				put(i, note, 80, 1 << 27, 0, 0, 0);
				last++;
				note += 2;
			}
	}
}
/* the glue of the slider nearest its middle, side A's for it; and that of the next one on top, if it is of the other kind (a texture; a room or an
 * echo) and nobody would have to sit out for it */
static int glue_of(int i)
{
	int g = open_glue(sidec.at, i);
	g = g ? g : O_HELD;                     /* (1001 and 1011 are one harbor on side A) */
	if (G.p->no_echo || (W.d && W.d->no_echo))      /* (where there is no echo) */
		g = g == O_ECHO ? O_HELD : g == O_SLICE ? O_REMIX : g;
	return !G.froze && W.mid[i] > (C_IS(g) ? 0.68f : 0.75f) ? g : 0;
}
static void glues_c(void)
{
	if (open_.ice)                          /* (frozen: ice_c) */
		return;
	int m = W.lead, by = 0, second = 0;
	for (int i = 0; i < 4; i++)
		m = W.mid[i] > W.mid[m] ? i : m;
	const int g = qd_glues[0] ? qd_glues[0] : glue_of(m);
	if (qd_glues[0] && qd_glues[1]) {
		second = qd_glues[1];
		by = m;
	}
	for (int i = 0; g && !qd_glues[0] && i < 4; i++) {
		const int o = i != m ? glue_of(i) : 0;
		if (o && O_TEXTURE(o) != O_TEXTURE(g) && (!second || W.mid[i] > W.mid[by])) {
			second = o;
			by = i;
		}
	}
	W.glue = (uint8_t)g;
	W.glue2 = (uint8_t)second;
	if (second && !qd_glues[0] && sidec_cost() + MORE_COST > OPEN_LIMIT_C)
		W.glue2 = 0;
	W.by = (uint8_t)m;
	W.by2 = (uint8_t)by;
	vw.water = W.glue;
	vw.water2 = W.glue2;
	const int t = O_TEXTURE(g) ? g : W.glue2, tape = t == O_GRAINS ? 1 : t == O_HAZE ? 2 : t == O_FROZEN ? 4 : 0;
	if (tape) {
		W.tex = exp2_((float)OW_TEX[G.p - PIECE][t == g ? m : by] * (0.5f / 6.0206f));
		if (vw.preset[2] != tape - 1)
			tex_wear(tape - 1);
	}
	W.tape = (uint8_t)tape;
}
/* how much louder or softer the way is than its players are: OW_LIFT, straight from one point to the next */
static float lift_c(void)
{
	/* (tide and glass are near full scale at home: where nothing is missing, a little less for every other slider that is partway) */
	const float brim = sidec.at == 10 ? 2.0f : sidec.at == 6 ? 1.0f : 0.0f, more = W.mid[0] + W.mid[1] + W.mid[2] + W.mid[3] - W.mid[W.lead];
	static const float AT[LIFTS] = {0.35f, 0.50f, 0.65f, 0.80f, 0.92f};
	const int8_t *t = OW_LIFT[G.p - PIECE][W.lead];
	const float p = W.p[W.lead];
	float y = p < AT[0] ? (float)t[0] * p / AT[0] : (float)t[LIFTS - 1];
	for (int i = 1; i < LIFTS; i++)
		if (p >= AT[i - 1] && p < AT[i])
			y = (float)t[i - 1] + (float)(t[i] - t[i - 1]) * (p - AT[i - 1]) / (AT[i] - AT[i - 1]);
	y -= 2.0f * brim * more * (1.0f - ramp01(y, 0.0f, 6.0f));
	y += W.glue == O_HELD && W.by != W.lead && brim == 0.0f ? 2.0f : 0.0f;                  /* (a held room is softer than what the table was made with) */
	return y == 0.0f ? 1.0f : exp2_(y * (0.5f / 6.0206f));
}
static void bar_(void)
{
	W.bar++;
	W.have[W.bar & 1] = 0;
	/* who was to change has gone silent: now */
	if (W.last >= 0 && G.life - W.since > (uint32_t)(1.4f * G.unit))
		W.last = -1;
	if (W.q >= 0) {
		if (wants(W.q) != ((W.away >> W.q) & 1) && could(&W.w[W.q])) {
			turn_(W.q);
			vw.swaps++;
			W.last = W.q;
			W.since = G.life;
			G.age = 0;
		}
		W.q = -1;
	}
	for (int a = 0; a < W.ways && W.q < 0; a++)
		if (wants(a) != ((W.away >> a) & 1) && could(&W.w[a]))
			W.q = (int8_t)a;
	if (W.q >= 0 && W.on == 1 && rules_ready(G.set ^ 1)) {    /* the first change: they play along from here, from their first bar line */
		second_to((float)rules_first_bar(G.set ^ 1));
		W.on = 2;
		ow_rate();
	}
	caught();
	glues_c();
	/* the remix: the more of the bar's eighths change places the nearer the middle; the first stays */
	const uint32_t how = ow_rand() % 4u;
	for (int e = 0; e < 8; e++)
		W.cut[e] = (uint8_t)e;
	for (int i = 0; i < 1 + (int)(4.0f * W.much[O_REMIX]); i++) {
		const uint32_t e = 1u + ow_rand() % 7u;
		W.cut[e] = (uint8_t)(how == 0u ? W.cut[e - 1u] : how == 1u ? e ^ 4u : how == 2u ? 8u - e : ow_rand() % 8u);
	}
	rests_c();
}
static void ow_ms(void)
{
	/* (a little less of all of it in the middle, where the glue comes on top) */
	const float all = G.p->level * (W.to == NO ? 1.0f : W.lift * (1.0f - 0.16f * W.mid[W.lead]));
	if (sidec.out != all)
		sidec.out = __builtin_fabsf(sidec.out - all) < 1e-4f * all ? all : sidec.out + (all - sidec.out) * 0.01f;
	if (W.to == NO && !W.tape)
		return;
	const float into = (float)G.ms - G.bar, st = G.unit * (1.0f / 16.0f);
	const int s = (int)(into / st);
	if (s != W.s && s < 16) {
		if (s == 0 || W.s == 255) {
			if (s == 0)
				bar_();
		}
		W.s = (uint8_t)s;
		W.ch16 += W.ch16 < 30000;
		if (W.to != NO && !W.d)
			lines((uint32_t)W.bar * 16u + (uint32_t)s);
		/* the glues that come and go: a chord caught, and again after two bars; a beat round and round */
		W.head = 0;
		if (C_IS(O_HELD)) {
			const int t = W.ch16 % 32;
			W.head = t >= (W.much[O_HELD] > 0.5f ? 6 : 14) && t < 31 ? 4 : 0;
		} else if (C_IS(O_SLICE) && s >= 12 && (W.bar & 1 || W.much[O_SLICE] > 0.7f)) {
			static const uint8_t LEN[4] = {4, 2, 3, 1};
			W.head = 1;
			W.slice = LEN[(W.bar >> 1) & 3];
		}
	}
	if (W.to == NO)
		return;
	if (W.on && G.second != W.to)           /* (the sliders are somewhere else at once: the other rules are for that) */
		W.on = 0;
	if (W.d && !W.on && G.second == W.to && rules_there(G.set ^ 1))
		second_begins();
	if (W.on > 1) {
		W.frac += W.rate * W.even_;
		while (W.frac >= 1.0f) {
			W.frac -= 1.0f;
			second_ms();
		}
	}
	remix_ms();
	/* each one's level: less on its way out, not all at once on its way in, and over the bar it changes in */
	const float p = W.p[W.lead], left = G.unit - into;
	for (int a = 0; a < W.ways; a++) {
		const sc_way *w = &W.w[a];
		const int away = (W.away >> a) & 1, both = w->h >= 0 && w->d >= 0;
		float x;
		if (away) {
			const float least = both ? 0.55f : w->part == P_PAD ? 0.35f : 0.20f;
			x = w->d < 0 ? 0.0f : (least + (1.0f - least) * ramp01(p, w->at, 1.0f)) * W.trim[a];
		} else {
			const float r = p < w->at ? p / w->at : 1.0f;
			x = w->h < 0 ? 0.0f : 1.0f - (both ? 0.30f : 0.45f) * r * r;
		}
		if (W.q == a)
			x *= (1.0f - (both ? 0.8f : 0.5f) * ramp01(into, 0.0f, 0.94f * G.unit)) * ramp01(left, 25.0f, 25.0f + (float)OUT);
		else if (W.last == a) {
			const float since = (float)(G.life - W.since), full = (both ? 0.75f : 1.4f) * G.unit;
			x *= 0.2f + 0.8f * ramp01(since, 0.0f, full);
		}
		W.x[w->slot] = x;
		const float r = (W.sit >> a) & 1 ? 0.0f : 1.0f;
		W.rest[w->slot] += (r > W.rest[w->slot] ? 1.0f : -1.0f) * (1.0f / 300.0f);
		W.rest[w->slot] = clamp01(W.rest[w->slot]);
	}
	/* F2 up: the groove before the drums, as gaps in the pad */
	float gap = 1.0f;
	if (W.lead == 1 && !G.p->kit.how) {
		const float at = W.w[0].at, g = 0.75f * (p < at ? ramp01(p, 0.0f, at) : 1.0f - ramp01(p, at, 1.0f));
		gap = char_beat(char_gate(W.to), (uint32_t)s) ? 1.0f : 1.0f - g;
	}
	for (int i = 0; i < W.n; i++)
		if (W.part[i] == P_PAD)
			W.x[i] *= gap;
	for (int i = 0; i < SEVEN + 3; i++)
		W.share[i] += (W.x[i] - W.share[i]) * (W.x[i] < W.share[i] ? 0.12f : 0.03f);
}
static void ow_step(void)               /* a sixteenth of the lights' clock, which the textures go by */
{
	if (W.tape && !G.lead)
		tex_turn(vw.step - 1u);
}
/* the chord, as the textures ask for it */
int sidec_chord(int what, int x)
{
	if (what == 0)
		return W.chlen < 24 ? 24 : W.chlen;
	if (what == 1)
		return W.ch16 % (W.chlen < 24 ? 24 : W.chlen);
	uint16_t m;
	return tones(&m) && ((m >> (x % 12)) & 1);
}
static void ow_tex(void)
{
	if (!W.tape)
		return;
	gain[2] = all_() * W.tex;
	if (vw.playing)
		tex_turn(QD_NONE_K);
}
static int ow_head(void) { return G.froze ? 0 : W.head; }

/* ---- 50 times a second ---- */
/* frozen on the way between two pieces: what rings is held, as the frozen chord does it, about as loud as home (texs.c) */
static void ice_c(void)
{
	static const int8_t LOUD[PIECES] = OW_ICE;
	const uint8_t on_ = G.froze && W.to != NO && !G.go;
	if (on_ == open_.ice)
		return;
	open_.ice = on_;
	if (!on_) {
		tex_ice(0.0f);
		return;
	}
	W.glue = vw.water = O_FROZEN;
	W.glue2 = vw.water2 = 0;
	W.by = W.lead;
	W.tape = 4;
	W.tex = 1.0f / G.p->level;
	if (vw.preset[2] != W.tape - 1)
		tex_wear(W.tape - 1);
	tex_ice(exp2_((float)LOUD[G.p - PIECE] * (1.0f / 6.0206f)));
}
static void ow_tick(void)
{
	ice_c();
	const float most = 20.0f / G.unit;      /* (a whole throw takes a bar) */
	int far = -1;
	float other = 0.0f, s[4];
	for (int i = 0; i < 4; i++) {
		const float d = vw.v[i] - W.v[i];
		W.v[i] = d > most ? W.v[i] + most : d < -most ? W.v[i] - most : vw.v[i];
		const float v = W.v[i], p = (sidec.at & (8 >> i)) ? 1.0f - v : v, moved = v - W.was[i];
		static const uint32_t TURN[4] = {1827645u, 6607641u, 965161u, 2770946u};       /* 2^32 / (50 x 47, 13, 89, 31 s) */
		W.p[i] = p < 0.03f ? 0.0f : p;
		W.mid[i] = 4.0f * W.p[i] * (1.0f - W.p[i]);
		W.was[i] = v;
		W.stir[i] = moved > 0.002f || moved < -0.002f ? clamp01(W.stir[i] + 0.04f) : W.stir[i] > 0.35f ? W.stir[i] - 0.65f * 20.0f / (8.0f * G.unit) : W.stir[i];
		s[i] = W.mid[i] * ((float)(int32_t)W.ph[i] * (1.0f / 2147483648.0f));
		s[i] = 4.0f * s[i] * (1.0f - (s[i] < 0.0f ? -s[i] : s[i]));
		other += s[i];
		W.ph[i] += (uint32_t)((float)TURN[i] * (1.0f + 0.2f * (other - s[i])));
		far = W.p[i] > 0.0f && (far < 0 || W.p[i] > W.p[far]) ? i : far;
	}
	for (int i = 0; i < 4; i++)
		W.wave[i] = s[i] * W.stir[i];
	for (int g = 1; g < 8; g++)
		W.much[g] += ((W.glue == g ? open_.ice ? ICE_MUCH : clamp01((W.mid[W.by] - 0.55f) * (1.0f / 0.45f)) : W.glue2 == g ? 0.6f * clamp01((W.mid[W.by2] - 0.55f) * (1.0f / 0.45f)) : 0.0f) - W.much[g]) * 0.02f;
	const float up = W.to != NO && !open_.ice ? lift_c() : 1.0f;
	W.lift += (up - W.lift) * (up < W.lift ? 0.1f : 0.004f);        /* (up in some five seconds: what was louder goes first) */
	/* a way that is over: back home, with every player home's */
	if (W.to != NO && W.p[W.lead] <= 0.0f && !W.away && W.q < 0) {
		const uint8_t tape = W.tape;
		if (W.on > 1 || G.second != W.to) {     /* (they have moved on: next time from the beginning again) */
			G.second = NO;
			rules_rest(G.set ^ 1);
		}
		alone();
		W.n = G.p->n;
		W.tape = tape;
	}
	if (W.to == NO && far >= 0 && !G.go)
		begin_way(far);
	for (int a = 0; a < W.ways; a++)
		W.trim[a] = sidec_fall(-(float)OW_TRIM[G.p - PIECE][W.lead][a] * (0.5f / 6.0206f) * (1.0f - 0.5f * ramp01(W.p[W.lead], W.w[a].at, 1.0f)));
	/* the glue's texture */
	const float to = open_.ice ? ICE_F : W.tape && W.to != NO ? 0.30f + 0.55f * W.much[W.tape == 1 ? O_GRAINS : W.tape == 2 ? O_HAZE : O_FROZEN] : 0.0f;
	fs[2] += (to - fs[2]) * 0.02f;
	if (fs[2] < 0.004f && to == 0.0f) {
		fs[2] = 0.0f;
		W.tape = 0;
	}
	if (W.tape) {
		for (int l = 6; l < 9; l++) {
			const lane_def *d = &TEX[vw.preset[2]].lane[l - 6];
			vw.lane[l].level = ramp01(fs[2], d->enter, d->full);
			lp[l].phase += 1431655u * (uint32_t)(l - 4);
			const float x = (float)(int32_t)lp[l].phase * (1.0f / 2147483648.0f);
			vw.lane[l].lfo = 0.5f + 2.0f * x * (1.0f - (x < 0.0f ? -x : x));
		}
	}
	if (W.kit.how == 2 && W.to != NO)
		side_drums(W.kit.kit, 0.7f, clamp01(W.kit.echo + MORE_ECHO(-1)), clamp01(W.kit.verb + MORE_VERB(-1)));
}
