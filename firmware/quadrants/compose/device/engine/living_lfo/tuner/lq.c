/* SPDX-License-Identifier: MIT
 * Side C's tuner: who plays the parts of a v23 harbor that are given away (lt.h). Four are Glag's channels at most; beside them one light
 * pad (Quadrants' airs.c), light drums (drums.c, kits.c), and cheap copies of v23's wind, siren and hammer. The notes, when they
 * come, how loud and how long, are v23's. And what it would cost: from what each of these was weighed at (tune_cost.h). */
#include "../../quadrants/qd_core.h"
#include "../../quadrants/tune_filter.h"
#include "../../quadrants/tune_cost.h"
#include "lt.h"
void tune_light(int kit, int role, int soft, int note, float vel, float ring, float bright);
void tune_light_levels(int kit, const float *c, float g);
void gl_tune(int c, float gain, float lp, float hp, float tone, float echo, float verb, int mute);
void gl_tune_wipe(void);
#ifdef CX_DEVICE                         /* (the page's tail that follows the dials, and its meters: not here) */
#define gl_tail_in(...) ((void)0)
#define gl_tail_dial(...) ((void)0)
#define gl_tail_who(...) ((void)0)
#define gl_tail_split(...) ((void)0)
#endif
float gl_tune_seen(int c);
int gl_tune_units(int ch);
int lq_ready(int c, int v);
/* the tiny players' own places, beside Glag's four channels (tune_hits.h) */
#define PLACES 10
int hx_can(int v);
void hx_wear(int x, int v);
void hx_set(int x, const float *ch, float gain, float lp, float hp, float tone, float echo, float verb, int mute);
void hx_held(int x, float a, float d, float s, float r);
void hx_gain(int x, float g);
void hx_who(int x, int s);
void hx_note(int x, int note, int v);
int hx_units(int x);
float hx_seen(int x);
void hx_mix(float *hl, float *hr, float *e, float *v);
extern float gl_heard_in[12];            /* (tune_hits.h: what plays outside this Glag) */
void drum_bus(int l, float left, float right, float echo, float verb);
void drums_mix(float *hl, float *hr, float *e, float *v);
void drums_init(uint32_t seed);
void drums_cut(void);
int drums_busy(void);
void airs_init(uint32_t seed);
void airs_mix(float *hl, float *hr, float *e, float *v);
int airs_busy(void);
void air_wear(int kind);
void air_shape(float a, float r);
void air_note(int i, int note, int vel);
void air_end(int i);
void gl_rv_fixed(int on);
void gl_out_fixed(int on);
#ifdef __wasm__
#define EXPORT __attribute__((visibility("default")))
#else
#define EXPORT
#endif

/* ---- what airs.c, drums.c and kits.c know of Quadrants ---- */
struct chr_ chr;
struct sea_ sea;
struct drama_ drama;
qd_view vw;
uint32_t clock_ph;
float gain[QD_QUADS] = {1.0f, 1.0f, 1.0f, 1.0f};
gl_patch pt;
float exp2_(float x)
{
	union { float f; int32_t i; } u;
	x = x < -126.0f ? -126.0f : x > 126.0f ? 126.0f : x;
	const int n = (int)x - (x < 0.0f);
	const float f = x - (float)n;
	u.i = (n + 127) << 23;
	return u.f * (1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * 0.0096181f))));
}
float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }

/* ---- the parts ---- */
enum { I_OWN = -1, I_OFF = -2, I_AIR = 100, I_KIT = 200, I_WITH = 300, I_COPY = 400 };
enum { F_INST, F_GAIN, F_LP, F_HP, F_OCT, F_TONE, F_LEN, F_ECHO, F_VERB, F_CHR, F_ROT, F_POLY, F_REF, F_MUTE, F_N };
typedef struct {
	int16_t inst;
	int8_t ch;                      /* its channel of Glag's; 4 and up: a place of its own; or -1 */
	uint8_t fresh;                  /* it has just been given: a pad's chord is to be played again */
	float f[F_N];
	float dyn, seen, cost, tdyn;
} part;
static part T[LG_N];
/* v23's own sends and places, about: echo, reverb, pan, how long; by part */
static const float BASE[LG_N][4] = {
	{0.08f, 0.42f, 0.5f, 0.7f}, {0.16f, 0.24f, 0.46f, 0.55f}, {0.30f, 0.38f, 0.58f, 0.55f}, {0.30f, 0.38f, 0.56f, 0.55f}, {0.34f, 0.42f, 0.36f, 0.55f},
	{0.04f, 0.08f, 0.5f, 0.55f}, {0.22f, 0.34f, 0.40f, 0.5f}, {0.36f, 0.45f, 0.62f, 0.55f}, {0.08f, 0.14f, 0.5f, 0.5f}, {0.14f, 0.18f, 0.6f, 0.5f},
	{0.0f, 0.3f, 0.5f, 0.5f}, {0.6f, 0.3f, 0.5f, 0.5f}, {0.3f, 0.8f, 0.5f, 0.5f},
	{0.2f, 0.3f, 0.5f, 0.5f}, {0.2f, 0.3f, 0.5f, 0.5f}, {0.2f, 0.3f, 0.5f, 0.5f}, {0.2f, 0.3f, 0.5f, 0.5f}};
static const uint8_t CTL[LG_N] = {LC_PAD, LC_BASS, LC_LEAD, LC_LEAD, LC_LEAD, LC_BASS, LC_COMP, LC_LEAD, LC_DRUMS, LC_HATS, LC_WIND, LC_SIREN, LC_N, LC_N, LC_N, LC_N, LC_N};
float lt_ev[LT_EVN * LT_EVW], lt_ctl[LT_MS * LC_N], lt_space[6];     /* (as the other engine left them, a tick at a time) */
float lq_pan[LG_N], lq_far[LG_N], lq_wet[LG_N], lq_snd[LG_N], lq_near[LG_N];     /* where each part is from moment to moment, on top of its dials: side to side, darker, more of the room, of the echo, louder. All 0 but in the composer */
static int room_kind = -1, echo_kind = -1;    /* one of Glag's four rooms or the small one (4), one of its nine echoes; -1 as it was, 9 none */
static float room_size = 1.0f, room_tail = 1.0f;
void gl_rooms(float size, float tail, float level);
void lq_roomless(int off);
static float les[48], user_echo, user_verb;     /* Lesnoto's own settings; the harbor's echo and room, more or less of them */
static gl_patch now_, was_;
static int here0;                               /* harbor 0001 */
static int posted, age, idle, begun, turned;    /* (turned: a dial, so not to wait for the next 20 ms) */
static uint32_t seed_ = 1;

#define NHELD 64
typedef struct { uint8_t on, g, note, line; int16_t from; int wait, left; uint32_t id, at; float vel, raw; } held_t;      /* on: 1 waiting, 2 sounding */
static held_t H[NHELD];
static int top_;                        /* (none from here on) */
static uint32_t clock_;
static float chord_[5];
static tune_eq eq[2], eqs[2][2];
static float air_ch[GL_NCP], air_seen, drum_seen;
static uint8_t line_[3];
static int air_hold;                    /* ms until a light pad just put on takes notes */

#ifdef CX_DEVICE                         /* (here every part has a player of its own) */
#define owner(g) (g)
#else
static int owner(int g)                 /* who plays for part g: itself, or the one it is together with */
{
	const int i = T[g].inst;
	return i >= I_WITH && i < I_WITH + LG_N && T[i - I_WITH].inst < I_WITH ? i - I_WITH : g;
}
#endif
static int is_kit(int v) { return v == GV_KIT || v == GV_LITEKIT || v == GV_BRUSH || v == GV_PULSE || v == GV_CAUGHTKIT; }
static int kit_voice(int k) { return k < 20 ? GV_KIT : k == 20 ? GV_LITEKIT : k == 21 ? GV_BRUSH : k == 22 ? GV_PULSE : k == 23 ? GV_CAUGHTKIT : -1; }
static int tiny(int inst) { return inst >= 0 && inst < I_AIR ? hx_can(inst) : inst == I_KIT + 23; }
static void key(int ch, int note, int v)
{
	if (ch < 4)
		gl_midi_note(ch, note, v);
	else
		hx_note(ch - 4, note, v);
}
static int voice_of(const part *p) { return p->inst < 0 ? -1 : p->inst < I_AIR ? p->inst : p->inst >= I_KIT && p->inst < I_WITH ? kit_voice(p->inst - I_KIT) : -1; }
/* it and whoever is with it are all to be silent: then what still rings goes too */
static int hushed(int o)
{
#ifdef CX_DEVICE
	return T[o].f[F_MUTE] != 0.0f;
#endif
	for (int g = 0; g < LG_N; g++)
		if (owner(g) == o && T[g].f[F_MUTE] == 0.0f)
			return 0;
	return 1;
}
/* those who share a player: how loud each one's notes were meant, and were played, as far as they still sound. So that a shared part's level, too, is heard at once: the player
 * goes to where they would be at the levels as they are now */
static float raw_[LG_N], got_[LG_N], mix_[LG_N];     /* (let go, or struck: dying away); by player: its level for it */
static int shared_(int o)
{
#ifdef CX_DEVICE
	return 0;
#endif
	for (int g = 0; g < LG_N; g++)
		if (g != o && owner(g) == o)
			return 1;
	return 0;
}
/* a player's own dial */
static float level_(int g) { return hushed(g) ? 0.0f : T[g].f[F_GAIN]; }
static float own_g(int g) { return T[g].f[F_MUTE] != 0.0f ? 0.0f : owner(g) == g ? 1.0f : T[g].f[F_GAIN]; }
/* what a note of part g is played at, and it is written down */
static float play_(int g, float vel, float most)
{
	const int o = owner(g);
	/* (next to nothing of the others sounds: the player at this part's level, and the note as hard as it was meant) */
	float left = 0.0f;
	for (int k = 0; k < LG_N; k++)
		if (owner(k) == o)
			left += got_[k];
	for (int i = 0; i < NHELD; i++)
		left += H[i].on == 2 && owner(H[i].g) == o ? H[i].vel * H[i].vel : 0.0f;
	if (left < 0.02f * vel * vel) {
		const float to = own_g(g);
		mix_[o] = to < 0.05f ? 0.05f : to > 4.0f ? 4.0f : to;
	}
	const float want = vel * own_g(g) / (mix_[o] > 0.05f ? mix_[o] : 0.05f), v = want < 0.03f ? 0.03f : want > most ? most : want;
	return v;
}
static int poly_(const part *p) { const int n = (int)p->f[F_POLY]; return n < 1 ? 8 : n; }

/* ---- the notes ---- */
static int same(const held_t *h)        /* the same note sounds for another on that channel */
{
	const int c = T[owner(h->g)].ch;
	for (int i = 0; i < NHELD; i++)
		if (&H[i] != h && H[i].on == 2 && H[i].note == h->note && T[owner(H[i].g)].ch == c)
			return 1;
	return 0;
}
static void end_(held_t *h)
{
	if (h->on == 2) {
		const part *p = &T[owner(h->g)];
		raw_[h->g] += h->raw * h->raw;
		got_[h->g] += h->vel * h->vel;
		if (p->ch >= 0) {
			if (!same(h))
				key(p->ch, h->note, 0);
		} else if (h->line < 3 && line_[h->line] == (uint8_t)(h - H) + 1) {
			air_end(h->line);
			line_[h->line] = 0;
		}
	}
	h->on = 0;
}
static void quiet(int g)
{
	for (int i = 0; i < NHELD; i++)
		if (H[i].on && H[i].g == g)
			end_(&H[i]);
}
static void begin_(held_t *h)
{
	const int o = owner(h->g);
	part *p = &T[o];
	/* no more at once than asked: the oldest gives way */
	int n = 0, old = -1;
	for (int i = 0; i < NHELD; i++)
		if (H[i].on == 2 && owner(H[i].g) == o) {
			n++;
			old = old < 0 || H[i].at < H[old].at ? i : old;
		}
	if (n >= poly_(p) && old >= 0)
		end_(&H[old]);
	const float v = shared_(o) ? play_(h->g, h->raw, 1.0f) : h->raw < 0.04f ? 0.04f : h->raw > 1.0f ? 1.0f : h->raw;
	h->vel = v;
	if (p->ch >= 0) {
		if (same(h))
			key(p->ch, h->note, 0);
		key(p->ch, h->note, (int)(127.0f * v));
		h->line = 9;
	} else {
		int l = -1;
		for (int i = 0; i < 3; i++)
			l = l < 0 && !line_[i] ? i : l;
		if (l < 0) {
			l = 0;
			for (int i = 1; i < 3; i++)
				l = H[line_[i] - 1].at < H[line_[l] - 1].at ? i : l;
			H[line_[l] - 1].on = 0;
		}
		line_[l] = (uint8_t)(h - H) + 1;
		h->line = (uint8_t)l;
		air_note(l, h->note, (int)(127.0f * v));
	}
	h->on = 2;
	h->at = ++clock_;
}
/* what has to be held to be heard at all */
static int slow_(int v)
{
	static const uint8_t S[] = {GV_PAD, GV_DRONE, GV_FLUTE, GV_SWELL, GV_SHIMMER, GV_TAILS, GV_STRINGS, GV_SUPER, GV_RIBBON, GV_BREATH, GV_CHOIR, GV_TRUMPET, GV_SAX, GV_CELLO, GV_PROPHET, GV_TINY_BREATH, GV_TINY_GENDY, GV_CAUGHT};
	for (unsigned i = 0; i < sizeof S; i++)
		if (S[i] == v)
			return 1;
	return v >= I_AIR && v != I_AIR + 6;
}
static void note_(int g, float midi, float vel, int wait, int left, uint32_t id)
{
	const part *p = &T[owner(g)], *own = &T[g];
	if (p->inst < 0 || p->inst >= I_KIT || own->f[F_MUTE] != 0.0f)
		return;
	if (left < 1 << 27) {
		const int least = slow_(p->inst) ? 220 : 60;
		left = (int)((float)(left < least ? least : left) * exp2_(2.0f * p->f[F_LEN]));
	}
	int m = (int)(midi + 0.5f) + 12 * (int)own->f[F_OCT] + (p != own ? 12 * (int)p->f[F_OCT] : 0);
	while (m > 108)
		m -= 12;
	while (m < 22)
		m += 12;
	int k = 0;
	for (int i = 0; i < NHELD; i++) {
		if (!H[i].on) {
			k = i;
			break;
		}
		k = H[i].at < H[k].at ? i : k;
	}
	if (H[k].on)
		end_(&H[k]);
	top_ = k >= top_ ? k + 1 : top_;
	H[k] = (held_t){.on = 1, .g = (uint8_t)g, .note = (uint8_t)m, .wait = wait, .left = left < 25 ? 25 : left, .id = id, .raw = vel, .at = clock_};
}
static void chord_on(int g)
{
	quiet(g);
	const int n = poly_(&T[g]) < 5 ? poly_(&T[g]) : T[owner(g)].ch >= 0 ? 4 : 3;
	for (int i = 0; i < 5 && i < n; i++)
		if (chord_[i] > 0.0f)
			note_(g, chord_[i], 0.7f, 0, 1 << 28, 0xF0000000u + (uint32_t)i);
}

/* ---- the drums: v23's lanes, by their places ---- */
/* role: 0 the kick's, 1 the snare's, 2 the hats'; soft: a ghost, a rim, a brush */
static void struck(int g, int role, int soft, float vel, float ring)
{
	const int o = owner(g);
	const part *p = &T[o], *own = &T[g];
	if (p->inst < I_KIT || p->inst >= I_WITH || own->f[F_MUTE] != 0.0f)
		return;
	const int kit = p->inst - I_KIT;
	role = (role + (int)p->f[F_ROT]) % 3;
	if (shared_(o)) {
		const float raw = vel;
		vel = play_(g, raw, 1.0f);
		raw_[g] += raw * raw;
		got_[g] += vel * vel;
	} else
		vel = vel < 0.03f ? 0.03f : vel > 1.0f ? 1.0f : vel;
	if (kit >= 30) {
		tune_light(kit - 30, role, soft, role == 0 ? 36 : role == 1 ? 50 : 74, vel, ring, 1.0f);
		return;
	}
	if (p->ch < 0 || (p->ch < 4 && !lq_ready(p->ch, kit_voice(kit))))
		return;
	if (kit < 20) {
		static const float KG[11] = {0.60f, 1.10f, 1.0f, 2.0f, 1.6f, 1.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.9f};       /* (percs.c) */
		gl_hit h = {(uint8_t)(role == 0 ? 0 : role == 2 ? (ring > 1.2f ? 6 : 2) : soft ? 7 : 1), 0, role == 0 ? 36 : role == 1 ? 50 : 74, vel, role == 0 ? 0.40f : 0.45f, role == 0 ? 0.35f : role == 1 ? 0.22f : 0.12f, 0.3f};
		h.vel *= KG[h.lane];
		h.vel = h.vel > 0.98f ? 0.98f : h.vel;
		gl_kit_hit(p->ch, &h);
	} else {
		static const uint8_t N[4][4][2] = {{{36, 36}, {38, 37}, {42, 42}, {46, 46}}, {{36, 36}, {38, 40}, {42, 42}, {46, 46}}, {{36, 36}, {38, 38}, {42, 42}, {46, 46}}, {{36, 36}, {38, 37}, {42, 42}, {46, 46}}};
		const int n = N[kit - 20][role == 2 && ring > 1.2f ? 3 : role][soft], v = (int)(118.0f * vel * (soft ? 0.7f : 1.0f));
		key(p->ch, n, v < 1 ? 1 : v);
		key(p->ch, n, 0);
	}
}
/* v23's kick, snare, clap, hat, open hat, ride, rim, tom, brush */
static const uint8_t ROLE_[9] = {0, 1, 1, 2, 2, 2, 1, 1, 1}, SOFT_[9] = {0, 0, 0, 0, 0, 0, 1, 1, 1}, LONG_[9] = {0, 0, 0, 0, 1, 1, 0, 0, 0};
static void event(const float *e)
{
	const int g = (int)e[2], wait = (int)(e[8] * (1.0f / 48.0f));
	if ((unsigned)g >= LG_N)
		return;
	const float ref = T[g].f[F_REF] > 0.0f ? T[g].f[F_REF] : 1.0f;
	switch ((int)e[1]) {
	case LE_ON:
		note_(g, e[3], 0.7f * e[4] / ref, wait, (int)(1000.0f * e[5]), (uint32_t)e[6]);
		break;
	case LE_OFF:
		for (int i = 0; i < NHELD; i++)
			if (H[i].on && H[i].id == (uint32_t)e[6] && H[i].g < LG_DRUMS)
				end_(&H[i]);
		break;
	case LE_CHORD:
		for (int i = 0; i < 5; i++)
			chord_[i] = e[3 + i];
		if (T[owner(LG_PAD)].inst >= 0 && T[owner(LG_PAD)].inst < I_KIT)
			chord_on(LG_PAD);
		break;
	case LE_DRUM: {
		const int d = (int)e[3] % 9;
		struck(LG_DRUMS, ROLE_[d], SOFT_[d], 0.75f * e[4] / ref * (d == 5 ? 0.7f : 1.0f), LONG_[d] ? 1.6f : 1.0f);
		break;
	}
	case LE_HAT:
		struck(LG_HATS, e[3] == 1.0f ? 1 : 2, e[3] != 0.0f, 0.6f * e[4] / ref, 1.0f);
		break;
	case LE_GON:
		note_(g, e[3], e[4], 0, 1 << 28, 0xE0000000u + (uint32_t)e[3]);
		break;
	case LE_GOFF:
		for (int i = 0; i < NHELD; i++)
			if (H[i].on && H[i].g == g && (e[3] == 0.0f || H[i].id == 0xE0000000u + (uint32_t)e[3]))
				end_(&H[i]);
		break;
	case LE_GDRUM: {
		static const uint8_t WHO[16] = {0, 1, 1, 1, 1, 0, 2, 0, 2, 1, 2, 0, 0, 2, 0, 2};       /* (GM 36 .. 51) */
		const int n = (int)e[3];
		struck(g, n >= 36 && n < 52 ? WHO[n - 36] : 2, n == 37, e[4], n == 46 ? 1.6f : 1.0f);
		break;
	}
	default: ;
	}
}

/* ---- v23's own noises, at half the rate ---- */
static struct {
	uint32_t rn;
	float lp[2], bp[2], g, a1, a2, a3, low, band;   /* the wind */
	float pk[2][2];
	uint32_t sph, si; float sg;                     /* the siren */
	float hph, henv, hlp, hvel, hf, h1, hg; int hn;     /* the hammer */
	float seen[3];
} X;
static inline float white_(void) { X.rn = X.rn * 1664525u + 1013904223u; return (float)(int32_t)X.rn * (1.0f / 2147483648.0f); }
static inline float sine_(float p)                      /* a turn is 1 */
{
	const float x = 2.0f * (p - (float)(int)p) - 1.0f, y = 4.0f * x * (1.0f - __builtin_fabsf(x));
	return -y * (0.775f + 0.225f * __builtin_fabsf(y));
}
static void copies_ms(const float *c)
{
	const part *w = &T[LG_WIND], *s = &T[LG_SIREN];
	float hz = c[LC_WIND_HZ] * exp2_(2.0f * w->f[F_TONE]);
	hz = hz < 30.0f ? 30.0f : hz > 9000.0f ? 9000.0f : hz;
	const float g = te_tan(hz * (3.14159265f / 24000.0f)), k = 1.2f;
	X.a1 = 1.0f / (1.0f + g * (g + k));
	X.a2 = g * X.a1;
	X.a3 = g * X.a2;
	X.low = c[LC_WIND_LOW];
	X.band = c[LC_WIND_BAND];
	X.si = (uint32_t)(c[LC_SIREN_HZ] * exp2_(s->f[F_OCT]) * (4294967296.0f / 24000.0f));
}
static void copies_mix(const float *c, float *hl, float *hr, float *e, float *v)
{
	const part *w = &T[LG_WIND], *s = &T[LG_SIREN], *h = &T[LG_HAMMER];
	const float wg = w->inst == I_COPY && w->f[F_MUTE] == 0.0f ? c[LC_WIND] * w->f[F_GAIN] : 0.0f, dw = (wg - X.g) * (1.0f / 24.0f);
	if (wg > 1e-5f || X.g > 1e-5f) {
		const float vs = 0.5f * clamp01(0.3f + w->f[F_VERB]) * 2.0f, es = clamp01(w->f[F_ECHO]);
		float g = X.g, top = 0.0f, sum[24];
		for (int i = 0; i < 24; i++) {
			g += dw;
			float o[2];
			for (int j = 0; j < 2; j++) {
				const float x = 0.8f * white_(), v3 = x - X.lp[j], v1 = X.a1 * X.bp[j] + X.a2 * v3, v2 = X.lp[j] + X.a2 * X.bp[j] + X.a3 * v3;
				X.bp[j] = 2.0f * v1 - X.bp[j];
				X.lp[j] = 2.0f * v2 - X.lp[j];
				o[j] = (X.low * v2 + X.band * v1) * g;
			}
			hl[i] += o[0];
			hr[i] += o[1];
			sum[i] = o[0] + o[1];
			v[i] += vs * sum[i];
			e[i] += es * sum[i];
			top = o[0] > top ? o[0] : top;
		}
		gl_tail_in(LG_WIND, 0, sum, 24, es, vs, w->f[F_GAIN], es, vs, 0);
		X.seen[0] = top > X.seen[0] ? top : X.seen[0];
	}
	X.g = wg;
	if (w->inst == I_COPY)
		gl_tail_dial(LG_WIND, level_(LG_WIND), clamp01(w->f[F_ECHO]), clamp01(0.3f + w->f[F_VERB]), 0.0f, 0.0f);
	const float sg = s->inst == I_COPY && s->f[F_MUTE] == 0.0f ? c[LC_SIREN] * s->f[F_GAIN] : 0.0f, ds = (sg - X.sg) * (1.0f / 24.0f);
	if (sg > 1e-6f || X.sg > 1e-6f) {
		float g = X.sg, sum[24];
		const float es = 1.2f * (1.0f + 2.0f * s->f[F_ECHO]), vs = 0.3f * (1.0f + 2.0f * s->f[F_VERB]);
		for (int i = 0; i < 24; i++) {
			g += ds;
			X.sph += X.si;
			const float p = (float)(X.sph >> 8) * (1.0f / 16777216.0f), y = (sine_(p) + 0.2f * sine_(2.0f * p)) * g;
			hl[i] += 0.6f * y;
			hr[i] += 0.4f * y;
			e[i] += es * y;
			v[i] += vs * y;
			sum[i] = y;
		}
		gl_tail_in(LG_SIREN, 0, sum, 24, es, vs, s->f[F_GAIN], es, vs, 0);
		X.seen[1] = sg > X.seen[1] ? sg : X.seen[1];
	}
	X.sg = sg;
	if (s->inst == I_COPY)
		gl_tail_dial(LG_SIREN, level_(LG_SIREN), 1.2f * (1.0f + 2.0f * s->f[F_ECHO]), 0.3f * (1.0f + 2.0f * s->f[F_VERB]), 0.0f, 0.0f);
	const float hes = 0.35f * (1.0f + 2.0f * h->f[F_ECHO]), hvs = 0.9f * (1.0f + h->f[F_VERB]);
	if (h->inst == I_COPY)
		gl_tail_dial(LG_HAMMER, level_(LG_HAMMER), hes, hvs, 0.0f, 0.0f);
	if (X.henv > 1e-4f) {
		const float to = h->f[F_GAIN] * (h->f[F_MUTE] != 0.0f ? 0.0f : 1.0f), dg = (to - X.hg) * (1.0f / 24.0f) * 0.2f;
		float top = 0.0f, sum[24];
		for (int i = 0; i < 24; i++) {
			X.hg += dg;
			const float g = X.hvel * X.hg;
			X.hph += X.hf * (1.0f + 0.8f * X.henv * X.henv) * (1.0f / 24000.0f);
			X.hph -= X.hph >= 1.0f ? 1.0f : 0.0f;
			X.hlp += (white_() - X.hlp) * 0.154f;
			const float y0 = (sine_(X.hph) * X.henv + 0.6f * X.hlp * (X.hn < 200 ? 1.0f : 0.0f)) * g;
			X.h1 += (y0 - X.h1) * 0.23f;
			const float y = X.h1;
			X.henv *= 0.99885f;
			X.hn++;
			hl[i] += 0.3f * y;
			hr[i] += 0.3f * y;
			sum[i] = y;
			v[i] += hvs * y;
			e[i] += hes * y;
			top = y > top ? y : top;
		}
		gl_tail_in(LG_HAMMER, 0, sum, 24, hes, hvs, X.hg, hes, hvs, 0);
		X.seen[2] = top > X.seen[2] ? top : X.seen[2];
	}
}

/* ---- into Glag's mix, before its echo and room ---- */
static int16_t pcm[96];
static const float *ctl_now;
static void through(int q, int src, float dial, void (*mix)(float *, float *, float *, float *), float *hl, float *hr, float *e, float *v, float *seen)
{
	tune_eq *t = &eq[q];
	float was[4][24], *to[4] = {hl, hr, e, v};
	const int on = te_tick(t);
	for (int j = 0; j < 4; j++)
		for (int i = 0; i < 24; i++)
			was[j][i] = to[j][i];
	mix(hl, hr, e, v);
	for (int j = 0; j < 4; j++) {
		tune_eq *u = j < 2 ? t : &eqs[q][j - 2];
		if (j > 1) {
			const float s1 = u->s1[0], s2 = u->s2[0], l = u->l[0];
			const unsigned char w = u->warm[0];
			*u = *t;
			u->warm[0] = t->lp_on ? w : 0;
			u->s1[0] = s1;
			u->s2[0] = s2;
			u->l[0] = l;
		}
		float d[24];
		for (int i = 0; i < 24; i++)
			d[i] = to[j][i] - was[j][i];
		if (on)
			te_run(u, j & 1 && j < 2, d, 24);
		if (j > 1 && src >= 0)
			gl_tail_in(src, j - 2, d, 24, j == 2 ? 1.0f : 0.0f, j == 3 ? 1.0f : 0.0f, dial, 1.0f, 1.0f, u);
		for (int i = 0; i < 24; i++) {
			to[j][i] = was[j][i] + d[i];
			if (j < 2) {
				const float a = d[i] < 0.0f ? -d[i] : d[i];
				*seen = a > *seen ? a : *seen;
			}
		}
	}
	if (on)
		te_done(t);
}
static int light_pad(void);
static int light_kit(int from);
#ifdef CX_DEVICE
extern int airs_one, drums_one;
extern float airs_ke, airs_kv;
int gl_out_is_mono(void);
/* for one speaker: one sum and two sends at 12 kHz, where through() has two sides and two sends at 24 */
static void send12(tune_eq *u, const tune_eq *t, float *x, float g, float gt)
{
	u->lp_on = t->lp_on && t->lp < 4400.0f; /* (above it these have next to nothing to lose) */
	u->hp_on = t->hp_on;
	if (u->wl != t->lp || u->wh != t->hp) {
		u->wl = t->lp, u->wh = t->hp;
		if (u->lp_on) {
			const float w = te_tan(t->lp * (3.14159265f / 12000.0f)), k = 1.41421356f;
			u->a1 = 1.0f / (1.0f + w * (w + k)), u->a2 = w * u->a1, u->a3 = w * u->a2;
		}
		if (u->hp_on) {
			const float w = te_tan(t->hp * (3.14159265f / 12000.0f));
			u->h = 2.0f * w / (1.0f + w);
		}
	}
	u->g = g, u->gt = gt;
	te_run(u, 0, x, 12);
}
static void once(int q, float *hl, float *e, float *v)
{
	tune_eq *const t = &eq[q];
	float d[24] = {0}, e12[12] = {0}, v12[12] = {0};
	const int on = te_tick(t);
	const float g0 = on ? t->g : 1.0f, gt = on ? t->gt : 1.0f;
	if (!q) {
		airs_one = 1;
		airs_mix(d, d, d, d);
		airs_one = 0;
	} else {
		drums_one = 1;
		drums_mix(d, d, e12, v12);
		drums_one = 0;
		if (on) {
			send12(&eqs[1][0], t, e12, g0, gt);
			send12(&eqs[1][1], t, v12, g0, gt);
		}
	}
	float no[12];
	if (on)
		te_done(t);
	const float g1 = on ? t->g : 1.0f;
	t->warm[1] = 0;
	if (!q)
		te_into(t, on, d, g0, (g1 - g0) * (1.0f / 24.0f), 1.0f, airs_ke, airs_kv, hl, e12, v12);
	else {
		for (int i = 0; i < 12; i++)
			no[i] = 0.0f;
		te_into(t, on, d, g0, (g1 - g0) * (1.0f / 24.0f), 1.0f, 0.0f, 0.0f, hl, no, no);
	}
	for (int i = 0; i < 12; i++) {
		e[2 * i] += e12[i], e[2 * i + 1] += e12[i];
		v[2 * i] += v12[i], v[2 * i + 1] += v12[i];
	}
}
#endif
float lq_drums[24]; int lq_drums_on;     /* (what the light kit added in this ms, for who asks: the composer) */
static void pre(float *hl, float *hr, float *e, float *v, int n)
{
	(void)n;
#ifdef CX_DEVICE
	const int one = gl_out_is_mono();
	if (one && airs_busy())
		once(0, hl, e, v);
	else
#endif
	if (airs_busy())
		through(0, light_pad(), light_pad() >= 0 && T[light_pad()].dyn > 0.01f ? eq[0].g / (T[light_pad()].dyn * mix_[light_pad()]) : 0.0f, airs_mix, hl, hr, e, v, &air_seen);
	else {
		airs_mix(hl, hr, e, v);         /* (its table is drawn) */
		te_there(&eq[0]);
	}
	if (lq_drums_on)
		for (int i = 0; i < 24; i++)
			lq_drums[i] = -hl[i] - hr[i];
#ifdef CX_DEVICE
	if (one && drums_busy())
		once(1, hl, e, v);
	else
#endif
	if (drums_busy())
		through(1, light_kit(0), light_kit(0) >= 0 && T[light_kit(0)].dyn > 0.01f ? eq[1].g / (T[light_kit(0)].dyn * mix_[light_kit(0)]) : 0.0f, drums_mix, hl, hr, e, v, &drum_seen);
	else
		te_there(&eq[1]);
	if (lq_drums_on)
		for (int i = 0; i < 24; i++)
			lq_drums[i] += hl[i] + hr[i];
	hx_mix(hl, hr, e, v);
	if (ctl_now)
		copies_mix(ctl_now, hl, hr, e, v);
}
const float *tune_ch(int q);
const float *tune_ch(int q) { (void)q; return air_ch; }

/* ---- the patch ---- */
#ifdef CX_DEVICE
static int lit_ = 1, lit_p, lit_k;      /* (looked for when something is given out) */
static void lit(void)
{
	lit_ = 0;
	lit_p = lit_k = -1;
	for (int g = LG_N - 1; g >= 0; g--)
		if (T[g].inst >= I_AIR && T[g].inst < I_KIT)
			lit_p = g;
		else if (T[g].inst >= I_KIT + 30 && T[g].inst < I_WITH)
			lit_k = g;
}
static int light_pad(void) { if (lit_) lit(); return lit_p; }
static int light_kit(int from) { (void)from; if (lit_) lit(); return lit_k; }
#else
static int light_pad(void) { for (int g = 0; g < LG_N; g++) if (T[g].inst >= I_AIR && T[g].inst < I_KIT) return g; return -1; }
static int light_kit(int from) { for (int g = from; g < LG_N; g++) if (T[g].inst >= I_KIT + 30 && T[g].inst < I_WITH) return g; return -1; }
#endif
static float base_(int g, int what)     /* 0 echo, 1 reverb, 2 pan, 3 length, 4 tone, 5 character */
{
	if (g >= LG_CH0) {
		static const uint8_t AT[6] = {CP_ECHO, CP_VERB, CP_PAN, CP_LENGTH, CP_TONE, CP_CHAR};
		return les[4 + 9 * (g - LG_CH0) + AT[what]];
	}
	return what < 4 ? BASE[g][what] : 0.5f;
}
static void patch(void)
{
	gl_patch *p = &now_;
	float d, r, bpm;
	int echo;
	if (here0) {
		bpm = les[40];
		d = les[41];
		r = les[42];
		echo = (int)les[44];
		p->g[GP_FILTER] = les[43];
		gl_dist((int)les[46], (int)les[47], 0);
	} else {
		/* (v23's own way of saying it to Glag: ll_synth.c, lg_space) */
		const float st = lt_space[2];
		bpm = lt_space[5];
		while (bpm > 120.0f)
			bpm *= 0.5f;
		while (bpm > 1.0f && bpm < 20.0f)
			bpm *= 2.0f;
		d = clamp01(0.15f + 0.9f * lt_space[0] + 0.4f * (lt_space[1] - 0.5f));
		r = clamp01(0.15f + 0.8f * lt_space[3]);
		echo = st < 2.5f ? 5 : st < 3.5f ? 6 : st < 5.0f ? 7 : st < 7.0f ? 0 : 1;
		p->g[GP_FILTER] = 0.5f;
		gl_dist(0, 0, 0);
	}
	p->g[GP_TEMPO] = clamp01((bpm - 20.0f) * 0.01f);
	p->g[GP_DELAY] = echo_kind == 9 ? 0.0f : clamp01(d + user_echo);
	const int small = room_kind == GR_COUNT;      /* (there the dial is its level: how long it rings has its own) */
	gl_rooms(room_size, room_tail, small ? 1.0f + user_verb * (1.0f / 0.6f) : 1.0f);
	p->g[GP_REVERB] = clamp01(small ? r : r + user_verb);
	p->space[GL_SP_REVERB] = (uint8_t)(room_kind >= 0 && room_kind <= GR_COUNT ? room_kind : GR_CHAMBER);
	p->space[GL_SP_ECHO] = (uint8_t)(echo_kind >= 0 && echo_kind < 9 ? echo_kind : echo);
	p->space[GL_SP_FLAGS] = GL_FLAG_PINGPONG;
	for (int c = 0; c < 4; c++)
		p->ch[c][CP_LEVEL] = 0.0f;
	for (int g = 0; g < LG_N; g++) {
		part *t = &T[g];
		const int v = voice_of(t);
		if (v < 0 || t->ch < 0)
			continue;
		float own_[GL_NCP], *c = t->ch < 4 ? p->ch[t->ch] : own_;
		if (t->ch < 4)
			p->voice[t->ch] = (uint8_t)v;
		c[CP_ACTIVITY] = c[CP_REGISTER] = 0.5f;
		c[CP_TONE] = is_kit(v) ? 0.5f : base_(g, 4);
		c[CP_LENGTH] = is_kit(v) ? 0.5f : clamp01(base_(g, 3) + t->f[F_LEN]);
		c[CP_ECHO] = base_(g, 0);
		c[CP_VERB] = base_(g, 1);
		c[CP_PAN] = lq_pan[g] != 0.0f ? clamp01(base_(g, 2) + lq_pan[g]) : base_(g, 2);
		c[CP_CHAR] = t->f[F_CHR] >= 0.0f ? t->f[F_CHR] : base_(g, 5);
		c[CP_LEVEL] = 0.7f;
		if (v == GV_KIT)
			p->space[GL_SP_KIT] = (uint8_t)(t->inst - I_KIT);
		if (t->ch >= 4) {
			const int x = t->ch - 4;
			const float l = t->f[F_LEN];
			hx_wear(x, v);
			hx_set(x, c, t->f[F_GAIN] * (1.0f + lq_near[g]), t->f[F_LP], t->f[F_HP], t->f[F_TONE] + t->tdyn - lq_far[g], t->f[F_ECHO] + lq_snd[g], t->f[F_VERB] + lq_wet[g], hushed(g));
			if (g == LG_PAD)
				hx_held(x, 0.35f, 2.0f, 0.85f, 1.4f);
			else
				hx_held(x, 0.02f + 0.2f * l * (l > 0.0f), 0.6f, 0.75f, 0.35f + 0.8f * clamp01(0.5f + l));
			continue;
		}
		gl_tune(t->ch, t->f[F_GAIN] * (1.0f + lq_near[g]), t->f[F_LP], t->f[F_HP], t->f[F_TONE] + t->tdyn - lq_far[g], t->f[F_ECHO] + lq_snd[g], t->f[F_VERB] + lq_wet[g], hushed(g));
		if (g == LG_PAD)
			gl_held(t->ch, 0.35f, 2.0f, 0.85f, 1.4f, 4);
		else
			gl_held(t->ch, 0.02f + 0.2f * t->f[F_LEN] * (t->f[F_LEN] > 0.0f), 0.6f, 0.75f, 0.35f + 0.8f * clamp01(0.5f + t->f[F_LEN]), 4);
	}
	int g = light_pad();
	if (g >= 0) {
		const part *t = &T[g];
		air_ch[CP_LEVEL] = 0.3f;
		air_ch[CP_TONE] = clamp01(base_(g, 4) + t->f[F_TONE] + t->tdyn);
		air_ch[CP_ECHO] = clamp01(base_(g, 0) + t->f[F_ECHO]);
		air_ch[CP_VERB] = clamp01(base_(g, 1) + t->f[F_VERB]);
		air_ch[CP_PAN] = 0.5f;
		const float l = t->f[F_LEN];
		air_shape(g == LG_PAD ? 0.5f : 0.06f, (g == LG_PAD ? 1.6f : 0.7f) * exp2_(2.0f * l));
	}
	g = light_kit(0);
	if (g >= 0) {
		const part *t = &T[g];
		te_set(&eq[1], level_(g) * t->dyn * mix_[g], t->f[F_LP], t->f[F_HP]);
	}
	int same_ = 1;
	const uint8_t *a = (const uint8_t *)&now_, *b = (const uint8_t *)&was_;
	for (unsigned i = 0; i < sizeof now_; i++)
		same_ &= a[i] == b[i];
	if (!same_ || !posted) {
		was_ = now_;
		posted = 1;
		gl_post_patch(&now_);
	}
}

/* ---- what it takes: hundredths of the SP-1's processor, on the model ---- */
#define EST_SPACE 36.0f                 /* Glag's clock, echo, room and last stage */
#define C_WIND 2.2f
#define C_SIREN 0.7f
#define C_HAMMER 0.7f
static const float C_AIR_[16] = {0, 9.4f, 6.8f, 8.4f, 6.9f, 7.8f, 6.6f, 8.3f, 8.4f, 8.4f, 8.3f, 8.6f};
static struct { float sum, top, hit[3][2]; uint32_t n; uint16_t ring[4][4]; float part[LG_N], now[LG_N + 1]; } C;
static void cost_hit(int kit, int role, float vel)
{
	const float top = K_TOP[kit][role] * (0.55f + 0.45f * vel), ms = (float)K_SUM[kit][role] / (K_TOP[kit][role] > 0.0f ? K_TOP[kit][role] : 1.0f);
	C.hit[role][0] = C.hit[role][0] > top ? C.hit[role][0] : top;
	C.hit[role][1] = ms > 2.1f ? 1.0f - 2.0f / ms : 0.05f;
}
static void cost(void)
{
	float all = EST_SPACE, drums = 0.0f;
	for (int c = 0; c < 4; c++)
		for (int i = 0; i < 4; i++)
			C.ring[c][i] -= C.ring[c][i] > 0;
	for (int i = 0; i < 3; i++) {
		drums += C.hit[i][0];
		C.hit[i][0] *= C.hit[i][1];
	}
	drums = drums > 15.0f ? 15.0f : drums;
	for (int g = 0; g < LG_N; g++) {
		const part *t = &T[g];
		float x = 0.0f;
		const int hc = t->f[F_LP] > 0.0f, lc = t->f[F_HP] > 0.0f;
		if (t->inst >= I_KIT && t->inst < I_WITH) {
			x = K_IDLE[t->inst - I_KIT] + (g == LG_HATS && T[LG_DRUMS].inst >= I_KIT && T[LG_DRUMS].inst < I_WITH ? 0.0f : drums) + (drums > 1.0f ? 2.9f * (float)hc + 2.0f * (float)lc : 0.0f);
			if (t->inst >= I_KIT + 30 && light_kit(0) != g)
				x = 0.0f;
		} else if (t->inst >= I_AIR && t->inst < I_KIT)
			x = airs_busy() ? C_AIR_[(t->inst - I_AIR) & 15] + 2.9f * (float)hc + 2.0f * (float)lc : 0.3f;
		else if (t->inst >= 0 && t->inst < I_AIR && t->ch >= 0) {
			const int v = t->inst;
			int n = t->ch < 4 ? gl_tune_units(t->ch) : hx_units(t->ch - 4);
			if (v == GV_GUITAR || v == GV_PROPHET) {
				int k = 0;
				for (int i = 0; i < 4; i++)
					k += C.ring[t->ch][i] > 0;
				n = k > n ? k : n;
			}
			x = n > 0 ? T_ON[v] + T_NOTE[v] * (float)n + (hc ? T_HC[v] : 0.0f) + (lc ? T_LC[v] : 0.0f) : T_IDLE[v];
		} else if (t->inst == I_COPY)
			x = g == LG_WIND ? (X.g > 1e-5f ? C_WIND : 0.0f) : g == LG_SIREN ? (X.sg > 1e-6f ? C_SIREN : 0.0f) : X.henv > 1e-4f ? C_HAMMER : 0.0f;
		C.part[g] += x;
		C.now[g] = x;
		all += x;
	}
	C.sum += all;
	const float peak = all - 0.45f * drums;
	C.top = C.top > peak ? C.top : peak;
	C.now[LG_N] = peak;
	C.n++;
}

/* each ms: who is how much of what a shared player sounds, and where the dials are, for what still rings (tune_glag2.h) */
static void shares_ms(void)
{
#ifdef CX_DEVICE
	return;
#endif
	for (int g = 0; g < LG_N; g++) {
		raw_[g] *= T[owner(g)].inst >= I_KIT ? 0.993f : 0.997f;
		got_[g] *= T[owner(g)].inst >= I_KIT ? 0.993f : 0.997f;
	}
	for (int o = 0; o < LG_N; o++) {
		const part *t = &T[o];
		if (t->inst < 0 || t->inst >= I_WITH)
			continue;
		if (t->ch >= 4)
			hx_who(t->ch - 4, o);
		else if (t->ch >= 0)
			gl_tail_who(t->ch, o);
		if (!shared_(o)) {
			mix_[o] = 1.0f;
			gl_tail_split(o, 0, 0, 0, 0);
		} else {
			int who[LG_N], n = 0;
			float at[LG_N], is[LG_N], sum = 0.0f, was = 0.0f;
			for (int g = 0; g < LG_N; g++) {
				if (owner(g) != o)
					continue;
				float r = raw_[g], v = got_[g];
				for (int i = 0; i < NHELD; i++)
					if (H[i].on == 2 && H[i].g == g) {
						r += H[i].raw * H[i].raw;
						v += H[i].vel * H[i].vel;
					}
				at[n] = own_g(g);
				is[n] = r * at[n] * at[n];
				sum += is[n];
				was += v;
				who[n++] = g;
			}
			float to = was > 1e-7f ? __builtin_sqrtf(sum / was) : 1.0f;
			to = to > 4.0f ? 4.0f : to;
			mix_[o] += (to - mix_[o]) * 0.12f;
			for (int k = 0; k < n; k++)
				is[k] = sum > 1e-9f ? is[k] / sum : 0.0f;
			gl_tail_split(o, n, who, is, at);
		}
		if (t->ch < 0)
			gl_tail_dial(o, level_(o), 1.0f, 1.0f, t->f[F_LP], t->f[F_HP]);
	}
}

/* ---- the page's side ---- */

#ifndef CX_DEVICE
static float out[960], heard[960];      /* (heard: v23's own sound, for the players that catch what they hear) */
EXPORT float *lq_heard(void) { return heard; }
EXPORT float *lq_out(void) { return out; }
#endif
EXPORT float *lq_ev(void) { return lt_ev; }
EXPORT float *lq_ctl(void) { return lt_ctl; }
EXPORT float *lq_space(void) { return lt_space; }
EXPORT float *lq_les(void) { return les; }
EXPORT void lq_init(uint32_t seed)
{
	static const gl_patch Z;
	seed_ = seed ? seed : 1u;
	gl_init(seed_);
	now_ = Z;
	for (int c = 0; c < 4; c++) {
		now_.voice[c] = GV_MARIMBA;
		for (int k = 0; k < GL_NCP; k++)
			now_.ch[c][k] = 0.5f;
		now_.ch[c][CP_LEVEL] = 0.0f;
	}
	now_.g[GP_ROOT] = now_.g[GP_MODE] = now_.g[GP_DRIFT] = now_.g[GP_MOTION] = 0.0f;
	was_ = Z;
	gl_midi_keep(0xF);
	gl_rv_fixed(1);
	gl_out_fixed(1);
	gl_ext_pre = pre;
	drama.dry = 1.0f;
	chr.a = 0.4f;
	chr.d = 2.5f;
	chr.s = 0.8f;
	chr.r = 1.5f;
	chr.f0 = 0.5f;
	chr.f1 = 0.85f;
	chr.ft = 1.2f;
	drums_init(seed_);
	airs_init(seed_);
	for (int c = 0; c < 4; c++)
		gl_ch_gain(c, 1.0f);
	for (int i = 0; i < NHELD; i++)
		H[i].on = 0;
	line_[0] = line_[1] = line_[2] = 0;
	for (int g = 0; g < LG_N; g++) {
		raw_[g] = got_[g] = 0.0f;
		mix_[g] = 1.0f;
	}
	for (int i = 0; i < 5; i++)
		chord_[i] = 0.0f;
	if (!begun)
		for (int g = 0; g < LG_N; g++) {
			T[g].inst = I_OWN;
			T[g].ch = -1;
			for (int k = 0; k < F_N; k++)
				T[g].f[k] = 0.0f;
			T[g].f[F_GAIN] = T[g].f[F_REF] = 1.0f;
			T[g].f[F_CHR] = -1.0f;
		}
	begun = 1;
	X.rn = seed_ ^ 0x5bd1e995u;
	X.g = X.sg = X.henv = X.hvel = 0.0f;
	eq[0].on = eq[1].on = 0;
	const int g = light_pad();
	if (g >= 0) {
		air_wear(T[g].inst - I_AIR);
		air_hold = 24;
	}
	posted = age = idle = 0;
	/* a tenth of a second unheard: every player there from the first note, and nothing left of what was before */
	gl_tune_wipe();
	patch();
	ctl_now = 0;
	for (int k = 0; k < 100; k++)
		gl_render(pcm, GL_SUB, 0.0f);
	air_hold = 0;
	for (int k = 0; k < LG_N; k++)
		T[k].fresh = 1;
}
static int uses(int inst) { return (inst >= 0 && inst < I_AIR) || (inst >= I_KIT && inst < I_KIT + 30); }
/* 1: done; 0: all four of Glag's channels are taken (or all the places, if it is a tiny one) */
EXPORT int lq_set(int g, int f, float v)
{
	if ((unsigned)g >= LG_N || (unsigned)f >= F_N)
		return 0;
	part *p = &T[g];
	if (f == F_INST) {
		const int to = (int)v;
		if (to == p->inst)
			return 1;
		int c = uses(to) ? p->ch : -1;
		if (uses(to) && (c < 0 || (c >= 4) != tiny(to))) {
			int used = 0;
			for (int k = 0; k < LG_N; k++)
				used |= T[k].ch >= 0 ? 1 << T[k].ch : 0;
			const int end = tiny(to) ? 4 + PLACES : 4;
			for (c = tiny(to) ? 4 : 0; c < end && used >> c & 1; c++)
				;
			if (c == end)
				return 0;
		}
		for (int k = 0; k < LG_N; k++)
			if (owner(k) == g)
				quiet(k);
		if (p->ch >= 4 && c != p->ch)
			hx_wear(p->ch - 4, 0);
		p->ch = (int8_t)c;
		if (c >= 4)
			hx_wear(c - 4, voice_of(&(part){.inst = (int16_t)to}));
		if (to >= I_AIR && to < I_KIT) {
			air_wear(to - I_AIR);
			air_hold = 24;
		}
		else if (p->inst >= I_AIR && p->inst < I_KIT && light_pad() == g)
			air_wear(0);
		p->inst = (int16_t)to;
#ifdef CX_DEVICE
		lit_ = 1;
#endif
		p->fresh = 1;
		return 1;
	}
	if (p->f[f] != v && f == F_POLY && g == LG_PAD)
		p->fresh = 1;
	if (p->f[f] != v && f == F_OCT)
		p->fresh = 1;
	if (p->f[f] != v && f == F_MUTE) {
		if (v != 0.0f)
			quiet(g);
		else
			p->fresh = 1;
	}
	turned |= p->f[f] != v;
	p->f[f] = v;
	return 1;
}
EXPORT void lq_world(int k, float v) { turned = 1; posted = 0; if (k == 0) user_echo = v; else if (k == 1) user_verb = v; else if (k == 3) room_kind = (int)v; else if (k == 4) echo_kind = (int)v; else if (k == 5) room_size = v; else if (k == 6) room_tail = v; else here0 = v != 0.0f; }
EXPORT void lq_wipe(void) { gl_tune_wipe(); }
EXPORT int lq_channel(int g) { return T[g % LG_N].ch; }
EXPORT int lq_busy(void)
{
	for (int g = 0; g < LG_N; g++)
		if (T[g].inst >= 0)
			return 1;
	return 0;
}
#ifdef CX_DEVICE
#define COST if (0)
#else
#define COST
#endif
/* one of 10 ms; evn: how many events the other engine left for the ten */
static int ev_at;
#ifdef CX_DEVICE                         /* (the composer's controls are the same for all ten) */
#define CTL_MS(ms) 0
#else
#define CTL_MS(ms) (ms)
#endif
void lq_ms(int ms, int evn, int16_t *pcm);
void lq_ms(int ms, int evn, int16_t *pcm)
{
	int e = ms ? ev_at : 0;
	{
		const float *c = ctl_now = &lt_ctl[LC_N * CTL_MS(ms)];
		for (; e < evn && lt_ev[LT_EVW * e] < 48.0f * (float)(ms + 1); e++) {
			const float *v = &lt_ev[LT_EVW * e];
			if ((int)v[1] == LE_HAMMER && T[LG_HAMMER].inst == I_COPY) {
				if (X.henv < 1e-3f)
					X.hg = T[LG_HAMMER].f[F_GAIN] * (T[LG_HAMMER].f[F_MUTE] != 0.0f ? 0.0f : 1.0f);
				X.henv = 1.0f;
				X.hph = 0.0f;
				X.hn = 0;
				X.hf = v[3] * exp2_(T[LG_HAMMER].f[F_OCT]);
				X.hvel = v[4];
			}
			event(v);
			if ((int)v[1] == LE_DRUM || (int)v[1] == LE_HAT || (int)v[1] == LE_GDRUM) {
				const int o = owner((int)v[2]);
				if (T[o].inst >= I_KIT && T[o].inst < I_WITH)
					COST cost_hit(T[o].inst - I_KIT, (int)v[1] == LE_DRUM ? ROLE_[(int)v[3] % 9] : (int)v[1] == LE_HAT ? 2 : (int)v[3] == 36 ? 0 : (int)v[3] == 42 ? 2 : 1, 0.7f);
			}
		}
		if (age++ % 20 == 0 || turned) {
			turned = 0;
			for (int g = 0; g < LG_N; g++)
				T[g].tdyn = g == LG_PAD ? 0.10f * (c[LC_PAD_OPEN] - 3.5f) : here0 ? 0.0f : 0.08f * c[LC_OPEN];
			for (int g = 0; g < LG_N; g++)
				T[g].tdyn = T[g].tdyn > 0.35f ? 0.35f : T[g].tdyn < -0.4f ? -0.4f : T[g].tdyn;
			patch();
		}
		copies_ms(c);
		lq_roomless(room_kind == 9);
		air_hold -= air_hold > 0;
		/* each part's level as v23 moves it */
		for (int g = 0; g < LG_N; g++) {
			part *t = &T[g];
#ifdef CX_DEVICE
			if (t->inst < 0)
				continue;
#endif
			const float ref = t->f[F_REF] > 0.0f ? t->f[F_REF] : 1.0f;
			float d = CTL[g] == LC_N ? 1.0f : g == LG_PAD ? c[LC_PAD] / ref : c[CTL[g]];
			d = d > 2.0f ? 2.0f : d;
			t->dyn += (d - t->dyn) * 0.12f;
		}
		shares_ms();
		for (int g = 0; g < LG_N; g++)
			if (T[g].ch >= 4)
				hx_gain(T[g].ch - 4, T[g].dyn * mix_[g]);
			else if (T[g].ch >= 0)
				gl_ch_gain(T[g].ch, T[g].dyn * mix_[g]);
		if (T[LG_PAD].inst >= 0 && T[LG_PAD].fresh && T[owner(LG_PAD)].inst < I_KIT) {
			T[LG_PAD].fresh = 0;
			chord_on(LG_PAD);
		}
		int g = light_pad();
		if (g >= 0)
			te_set(&eq[0], level_(g) * T[g].dyn * mix_[g], T[g].f[F_LP], T[g].f[F_HP]);
		else
			te_set(&eq[0], eq[0].gt, 0.0f, 0.0f);
		g = light_kit(0);
#ifdef CX_DEVICE
		if (g >= 0)
			te_set(&eq[1], level_(g) * T[g].dyn * mix_[g], T[g].f[F_LP], T[g].f[F_HP]);
		if (g >= 0 && (age & 3) == 0) {
#else
		if (g >= 0) {
#endif
			float ch[GL_NCP] = {0};
			ch[CP_LEVEL] = 0.7f;
			ch[CP_ECHO] = clamp01(0.25f + base_(g, 0) - 0.08f + T[g].f[F_ECHO]);
			ch[CP_VERB] = clamp01(0.30f + base_(g, 1) - 0.14f + T[g].f[F_VERB]);
			tune_light_levels(T[g].inst - I_KIT - 30, ch, 1.0f);
			te_set(&eq[1], level_(g) * T[g].dyn * mix_[g], T[g].f[F_LP], T[g].f[F_HP]);
		}
		while (top_ > 0 && !H[top_ - 1].on)
			top_--;
		for (int i = 0; i < top_; i++) {
			held_t *h = &H[i];
			if (!h->on)
				continue;
			const part *t = &T[owner(h->g)];
			if (t->inst < 0 || t->inst >= I_KIT) {
				h->on = 0;
				continue;
			}
			if (h->on == 1) {
				if (h->wait > 0)
					h->wait--;
				else if (t->ch < 0 ? air_hold <= 0 : t->ch >= 4 || lq_ready(t->ch, t->inst)) {
					begin_(h);
					if (t->ch >= 0 && (t->inst == GV_GUITAR || t->inst == GV_PROPHET)) {
						uint16_t *r = C.ring[t->ch];
						int k = 0;
						for (int j = 1; j < 4; j++)
							k = r[j] < r[k] ? j : k;
						r[k] = t->inst == GV_GUITAR ? 200 : 450;
					}
				} else if (h->left < 400 && --h->left <= 25)
					h->on = 0;
			} else if (--h->left <= 0)
				end_(h);
		}
#ifndef CX_DEVICE
		for (int i = 0; i < 12; i++) {
			const float *x = &heard[96 * ms + 8 * i];
			gl_heard_in[i] = 0.25f * (x[0] + x[1] + x[2] + x[3] + x[4] + x[5] + x[6] + x[7]);
		}
#endif
		gl_render(pcm, GL_SUB, 1.0f);
#ifndef CX_DEVICE
		if (ms & 1)
			cost();
#endif
	}
	ev_at = e;
}
#ifndef CX_DEVICE
/* 10 ms; ev: how many events the other engine left */
EXPORT float *lq_tick(int evn)
{
	for (int ms = 0; ms < 10; ms++) {
		lq_ms(ms, evn, pcm);
		for (int i = 0; i < 96; i++)
			out[96 * ms + i] = (float)pcm[i] * (1.0f / 32768.0f);
	}
	return out;
}
#endif
/* the peak of each part since the last look */
EXPORT float *lq_seen(void)
{
	static float s[LG_N];
	float c[4 + PLACES];
	for (int i = 0; i < 4 + PLACES; i++)
		c[i] = i < 4 ? gl_tune_seen(i) : hx_seen(i - 4);
	for (int g = 0; g < LG_N; g++) {
		const part *t = &T[owner(g)];
		s[g] = T[g].inst < 0 ? 0.0f : t->ch >= 0 ? c[t->ch] * t->dyn : T[g].inst == I_COPY ? X.seen[g == LG_WIND ? 0 : g == LG_SIREN ? 1 : 2] : t->inst < I_KIT ? air_seen : drum_seen;
	}
	air_seen = drum_seen = X.seen[0] = X.seen[1] = X.seen[2] = 0.0f;
	return s;
}
EXPORT void lq_cost_begin(void)
{
	static const uint16_t none[4][4];
	C.sum = C.top = 0.0f;
	C.n = 0;
	for (int g = 0; g < LG_N; g++)
		C.part[g] = 0.0f;
	(void)none;
}
/* 0 its average, 1 its dearest block, 2 what is there without any part; then from 3 each part's average */
float gl_rooms_rt(void);
EXPORT float lq_rt(void) { return gl_rooms_rt(); }
EXPORT float *lq_now(void) { return C.now; }      /* this tick's, each part's and then all of it, as lq_cost()'s */
EXPORT float lq_cost(int i) { const float n = C.n ? (float)C.n : 1.0f; return i == 0 ? C.sum / n : i == 1 ? C.top : i == 2 ? EST_SPACE : C.part[(i - 3) % LG_N] / n; }
