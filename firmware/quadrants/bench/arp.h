/* SPDX-License-Identifier: MIT
 * Key, scale, octave and tuning for everything that has a pitch, and one arpeggiator that any of it can play or be played by.
 * (LAB_TIGHT. About 80 bytes, and a few hundred cycles for each note it makes.) */
static void heard_(float m); static int m2deg(float m); static void sing_now(int w, float vel, float midi, float steps);
enum { Q_SCALE, Q_OCT, Q_TUNE, Q_CENT, Q_ON, Q_ORD, Q_RANGE, Q_DOWN, Q_LEAP, Q_RATE, Q_THRU, Q_OVER, Q_LEN, Q_GAP, Q_PAT, NQ };
enum { A_UP, A_DOWN, A_BOTH, A_OUT, A_IN, A_PAT };
static const float Q0[NQ] = {-1, 0, 0, 0, 0, 0, 2, 0, 0, 4, 1, 0, 0.45f, 0, 0};
/* ---- tuning: how far each of the twelve notes stands from equal steps, in cents, counted from the key note */
static const signed char TUN[9][12] = {
	{0}, {0, 12, 4, 16, -14, -2, -10, 2, 14, -16, 18, -12},             /* equal; just: whole-number fifths and thirds */
	{0, -10, 4, -6, 8, -2, 12, 2, -8, 6, -4, 10},                       /* Pythagoras: nothing but pure fifths */
	{0, 17, -7, 10, -14, 3, -20, -3, 14, -10, 7, -17},                  /* mean tone: pure thirds, narrow fifths */
	{0, 5, 4, -2, -14, -29, -49, 2, 41, 6, -31, -12},                   /* the overtones of the key note, 8 to 16 and 17, 19, 21, 27 */
	{0, -37, 4, -33, 35, -2, -18, 2, -35, 33, -31, 37},                 /* sevens: low minor thirds, high major ones */
	{0, 71, -29, 43, -57, 14, 86, -14, 57, -43, 29, -71},               /* seven equal steps */
	{0, 127, 31, -69, 74, -26, 117, 17, -83, 55, -45, 100},             /* slendro: five wide steps */
	{0, 20, 58, -42, -128, 39, -61, -25, -15, 43, -57, 100}};           /* pelog: small steps and wide ones */
static float tune_(float m)
{
	const int t = (int)qq[Q_TUNE]; if (t) { const float r = m - G.root + 240; const int i = (int)r, k = i % 12, n = k == 11 ? 0 : k + 1; m += mix(TUN[t][k], TUN[t][n], r - i) * 0.01f; } return m + qq[Q_CENT] * 0.01f;
}
static float snap_(float m) { return qq[Q_SCALE] < 0 ? m : deg2m(m2deg(m)); }                    /* a scale somebody picked holds for every note */
#define OCT_ (12 * (int)qq[Q_OCT])
static float tilt_(float m) { return m > 70 ? ex2((70 - m) * 0.036f) : 1; }                         /* higher is quieter, two octaves by 5 dB */
#define WIDE_ (qq[Q_ON] > 0 || qq[Q_OCT] > 0)                                                   /* voices may go above where they would fold down */

/* ---- the arpeggiator. A step is a number; its place in the order is worked out from the number, and so is its note */
static struct { short i, last; unsigned char r, cyc; signed char inv, fresh; float hold, base; } ar;
static void ar_clear(void) { ZERO(ar); ar.r = 0x2d; ar.last = -1; ar.fresh = 1; }
#define AR_VOICE (qq[Q_ON] == 1)
#define AR_AIR (qq[Q_ON] == 2)
static int ar_tones(float *t)                                                                   /* one octave of what it runs through, low to high, from the note that is held */
{
	static const signed char SEV[4] = {0, 2, 1, 3}, PEN[4] = {0, 2, 3, 4}; const int thru = (int)qq[Q_THRU], big = SC[cs_][0]; int n = 0; float a = ar.base;
	const int m = thru == 0 ? 3 : thru == 1 ? 4 : thru == 2 ? 2 : big; for (int j = 0; j < m; j++) { float x = thru == 3 ? deg2m(j) : thru == 2 ? (j ? deg2m(cdeg + (big == 7 ? 4 : big / 2 + (big == 5))) : chord(0)) : chord(big > 5 ? SEV[j] : PEN[j]); while (x < a - 0.5f) x += 12; while (x >= a + 11.5f) x -= 12; int k = n; for (int q = 0; q < n; q++) if (ab(t[q] - x) < 0.5f) k = -1; if (k < 0) continue; while (k > 0 && t[k - 1] > x) { t[k] = t[k - 1]; k--; } t[k] = x; n++; }
	return n ? n : (t[0] = a, 1);
}
/* the next note, or -1 for a gap */
static float ar_next(int *first)
{
	static const signed char LOW[5] = {52, 52, 48, 43, 38}; const int O = (int)cl(qq[Q_RANGE], 1, 4), ord = (int)qq[Q_ORD], down = qq[Q_DOWN] > 0.5f; float t[8];
	if (ar.fresh || ar.i == 0) { float b = ar.hold > 0 ? ar.hold : chord(0); static const signed char INV[4] = {0, 1, 2, 1}; const float lo = LOW[O]; while (b >= lo + 12) b -= 12; while (b < lo) b += 12; ar.base = b; const int v = INV[(stepn >> 5) & 3]; if (v) { const int n = ar_tones(t); ar.base = t[v < n ? v : n - 1]; if (ar.base >= lo + 12) ar.base -= 12; } ar.i = 0; ar.fresh = 0; }
	const int n = ar_tones(t), K = n * O, i = ar.i; int p = 0, len = K, tone, oct; *first = i == 0;
	if (ord <= A_DOWN) { const int s = i % K; tone = qq[Q_LEAP] ? s / O : s % n; oct = qq[Q_LEAP] ? s % O : s / n; if (ord == A_DOWN) tone = n - 1 - tone; if (down) oct = O - 1 - oct; }
	else {
		int b2 = 1; while (b2 < K) b2 *= 2;
		if (ord == A_BOTH) { len = K > 1 ? 2 * K - 2 : 1; const int s = i % len; p = s < K ? s : len - s; }
		else if (ord == A_OUT || ord == A_IN) { const int s = ord == A_OUT ? i % K : K - 1 - i % K, c = (K - 1) / 2, d = (s + 1) / 2; p = s & 1 ? c + d : c - d; }
		else switch ((int)qq[Q_PAT]) {
		case 0: len = K > 2 ? 2 * (K - 2) : K; { const int s = i % len; p = K > 2 ? s / 2 + (s & 1) * 2 : s; } break;                 /* two up, one back */
		case 1: len = K > 1 ? 2 * (K - 1) : 1; { const int s = i % len; p = s & 1 ? 1 + s / 2 : 0; } break;                                               /* the low note in between */
		case 2: len = b2; { int s = i % b2; for (int q = b2 / 2; q; q /= 2) { if (s & 1) p += q; s >>= 1; } p %= K; } break;                              /* the count with its bits read backwards */
		case 3: len = b2; { const int s = i % b2; p = (s ^ s >> 1) % K; } break;                                                                          /* Gray's code */
		case 4: len = 16; p = ((K - 1) / 2 + inf_s(i % 16)) % K; if (p < 0) p += K; break;                                                                /* Norgard's infinity series: it folds in on itself */
		case 5: len = 16; { const int o = ar.r >> 7, x = ar.r >> 4 & 1; ar.r = (unsigned char)(ar.r << 1 | (o ^ x ^ (rf() < 0.15f))); if (!ar.r) ar.r = 0x2d; p = (ar.r & 7) * K / 8; } break;      /* a rungler */
		case 6: { const int s = K % 3 ? 3 : K % 5 ? 5 : 7; p = i % K * s % K; } break;                                                                    /* every third note */
		default: len = 16; p = K > 1 ? (ar.last + 1 + (int)(rnd() >> 8) % (K - 1)) % K : 0; if (p < 0) p += K; ar.last = p;                               /* at random, but never the same twice */
		}
		if (down) p = K - 1 - p; tone = qq[Q_LEAP] ? p / O : p % n; oct = qq[Q_LEAP] ? p % O : p / n;
	}
	const int over = (int)qq[Q_OVER]; if (++ar.i >= (over ? over : len)) { ar.i = 0; ar.cyc++; }
	if (i && hf(i, ar.cyc >> 1, 11) < qq[Q_GAP] * 0.75f) return -1; return t[tone] + 12 * oct;
}
static const float RATE_AR[8] = {0, 4, 2, 4 / 3.0f, 1, 2 / 3.0f, 0.5f, 0};                         /* 0 as the part itself plays, 7 at every hit of the rhythm */
static float ar_len(float r) { return r * (0.25f + 0.9f * qq[Q_LEN] + 2.0f * qq[Q_LEN] * qq[Q_LEN] * qq[Q_LEN]); }
static void ar_play(float ms, float vel, float r)
{
	int first; const float m = ar_next(&first); if (m < 0) return; TELL(15, (u32)(m * 4) | (u32)first << 16); vel = (vel + (first ? 0.12f : 0)) * tilt_(m) * (r < 1 ? 0.72f : r < 2 ? 0.86f : 1); heard_(m);
	if (ms > 1.9f) later_n(ms, 8, vel, m, ar_len(r)); else sing_now(0, vel, m, ar_len(r));
}
static void an_hear_(float midi, float vel, float steps) { if (G.ak) { an_hear(midi); if (G.ak == 4) later_n(stepms * 2, 1, vel * 0.62f, midi - 12, steps * 1.2f); } }
static void ar_take(float vel, float midi, float steps) { ar.hold = midi; an_hear_(midi, vel, steps); if (qq[Q_RATE] == 0) ar_play(0, vel, steps > 0 ? steps : 2); }      /* the tune sings: a held key, or a step */
/* how many of its notes begin in this step, and when */
static int ar_ticks(float *ms) { const float r = RATE_AR[(int)qq[Q_RATE]]; if (r <= 0 || !newstep || hush > 0) return 0; int n = 0; for (int k = (int)(stepn / r); n < 3; k++) { const float at = k * r - stepn; if (at < -0.01f) continue; if (at > 0.99f) break; ms[n++] = at * stepms; } return n; }
static void ar_run(void) { if (!AR_VOICE) return; float ms[3]; const int n = ar_ticks(ms); const float r = RATE_AR[(int)qq[Q_RATE]]; for (int q = 0; q < n; q++) ar_play(ms[q], 0.38f + 0.07f * ((stepn & 3) == 0 && !q) + 0.06f * rf(), r); }
static void ar_struck(int lane, float vel) { if (AR_VOICE && qq[Q_RATE] == 7 && lane < 3) ar_play(0, 0.30f + 0.32f * vel, lane == 2 ? 1.5f : 3); }
/* for the air parts: 1 when a note begins now. Between ticks inside a step it waits */
static struct { float at[3]; signed char n; } aw;
static int ar_tick(void) { if (hush > 0) { aw.n = 0; return 0; } float ms[3]; const int n = ar_ticks(ms); for (int q = 0; q < n && aw.n < 3; q++) aw.at[(int)aw.n++] = ms[q]; int hit_ = 0, k = 0; for (int q = 0; q < aw.n; q++) { if (aw.at[q] < 1) hit_ = 1; else aw.at[k++] = aw.at[q] - 2; } aw.n = k; return hit_; }
static float ar_air(int *first) { const float m = ar_next(first); if (m >= 0) TELL(15, (u32)(m * 4) | (u32)*first << 16); return m; }

static void qset(int k, float v) { static const float LO[NQ] = {-1, -2, 0, -120, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}, HI[NQ] = {17, 2, 8, 120, 2, 5, 4, 1, 1, 7, 3, 16, 1, 1, 7}; v = cl(v, LO[k], HI[k]); if (k != Q_CENT && k != Q_LEN && k != Q_GAP) v = (float)(int)(v + (v < 0 ? -0.5f : 0.5f)); if (k >= Q_ON && k != Q_LEN && k != Q_GAP && qq[k] != v) ar.fresh = 1; qq[k] = v; if (k == Q_SCALE) cs_ = v >= 0 ? (int)v : chs->sc >= 0 ? chs->sc : G.scale; }
static void q_clear(void) { for (int k = 0; k < NQ; k++) qq[k] = Q0[k]; ar_clear(); aw.n = 0; }
