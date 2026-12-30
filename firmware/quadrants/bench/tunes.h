/* SPDX-License-Identifier: MIT
 * More note makers. These keep their own time: a phrase, its answer, its pauses. */
static int bars_(void) { return stepn >> 4; }
static float bend1(float a, float k) { return a + (1 - a) * k; }
/* the last few notes, so that somebody can answer them */
static struct { float m[4]; float at[4]; int n; int due, held; } tl;
/* a line of notes to come, in sixteenths */
typedef struct { float at, len, m, v; signed char w; } lnote;
static struct { lnote q[24]; int n, i; float t0; } ln;
static float now_(void) { return stepn + stepf; }
static void ln_go(void) { while (ln.i < ln.n && now_() - ln.t0 >= ln.q[ln.i].at) { const lnote *q = &ln.q[ln.i++]; sing(q->w, q->v, q->m, q->len); } }
static void ln_put(float at, float len, float m, float v, int w) { if (ln.n < 24) { int i = ln.n++; while (i > 0 && ln.q[i - 1].at > at) { ln.q[i] = ln.q[i - 1]; i--; } ln.q[i] = (lnote){at, len, m, v, (signed char)w}; } }
/* a chord tone near m */
static float near_(float m) { float b = m, bd = 99; for (int i = 0; i < 4; i++) for (int o = -2; o < 4; o++) { const float c = chord(i) + 12 * o, d = ab(c - m); if (d < bd) { bd = d; b = c; } } return b; }
static int top_(void) { return SC[cs_][0]; }
/* an answer is an octave or two lower, and never under what a small speaker can say */
static float down_(float m) { m -= 12; while (m > 57) m -= 12; return m; }
static int hush;                                              /* steps of silence left: a pause */
static int renew;                                             /* somebody moved a fader of the tune: say something new at once */
static float bass_(float m) { while (m > 47) m -= 12; while (m < 33) m += 12; return m; }

/* call and answer: two to five notes and a long one; a bar later the other voice says the end of it again, lower and softer; then nobody */
static struct { float end; int deg, k; } cq;
static void cq_on(void) { cq.end = -1; cq.deg = top_(); cq.k = 0; ln.n = ln.i = 0; }
static void cq_run(const float *p)
{
	ln_go(); if (!newstep || hush > 0 || (stepn & 7) || (now_() < cq.end && !renew)) return; renew = 0;
	static const unsigned char GAP[7][5] = {{2, 2, 4, 3, 4}, {3, 3, 2, 4, 4}, {4, 2, 2, 4, 2}, {2, 4, 2, 6, 4}, {6, 2, 4, 2, 4}, {1, 1, 4, 2, 6}, {3, 5, 2, 2, 4}};
	const unsigned char *g = GAP[(var[NOTE] + cq.k) % 7]; const int n = 2 + (int)(p[0] * 3 + rf() * 0.99f), sv = top_(); ln.n = ln.i = 0; ln.t0 = stepn;
	float t = (rf() < 0.3f) ? 4 : 0; int d = cq.deg; float m = 0, M[8], A[8];
	for (int i = 0; i < n; i++) { m = i == 0 || rf() < 0.45f ? near_(deg2m(d + cdeg)) : deg2m(d + cdeg); M[i] = m; A[i] = t; ln_put(t, g[i] * 0.95f, m, 0.50f + 0.09f * i, 0); t += g[i]; d += rf() < 0.72f ? (rf() < (d > sv ? 0.68f : 0.40f) ? -1 : 1) : (rf() < 0.6f ? -2 : 3); if (d > 2 * sv) d -= 3; if (d < 1) d += 3; }
	const float u = rf(); const int home = rf() < p[3]; m = home ? (u < 0.25f ? near_(deg2m(sv)) : chord(2) + 12) : near_(deg2m(d + cdeg)) + (u < 0.35f ? 2 : 0); if (home && ab(m - M[n - 1]) > 9) m += m > M[n - 1] ? -12 : 12; if (!home && u < 0.35f) m = deg2m(d + cdeg);
	M[n] = m; A[n] = t; const float hold = 7 + (int)(rf() * 3) * 2; ln_put(t, hold, m, 0.72f, 0); t += hold;
	const float ansat = (float)(((int)t + 15) & ~15);
	if (rf() < p[2]) { const int from = n > 2 ? n - 2 : 0; const float st = rf() < 0.35f ? 2 : rf() < 0.5f ? 1.5f : 1; const int turn = rf() < 0.35f; float e = 0; for (int i = from; i <= n; i++) { const float q = turn && i > from ? near_(2 * M[from] - M[i]) : M[i]; e = (A[i] - A[from]) * st; ln_put(ansat + e, i == n ? 11 : (A[i + 1] - A[i]) * st * 0.95f, down_(q), 0.52f - 0.03f * (n - i), 1); } t = ansat + e + 11; }
	cq.end = stepn + (((int)t + 15) & ~15) + 16 * (int)(p[1] * p[1] * 4.6f * (0.4f + rf())); cq.deg = d; cq.k++;
}
/* a slipping pair (Reich): one figure in two voices, one of them a step further on every bar or two, and never two bars the same */
static struct { signed char c[12]; int k, turns; } rp_;
static void rp_on(void) { for (int i = 0; i < 12; i++) { const float u = hf(i, var[NOTE], 31); rp_.c[i] = (signed char)(i * 5 % 12 < 5 ? (int)(u * 5) : 5 + (int)(u * 5)); } rp_.k = rp_.turns = 0; }
static void rp_run(const float *p)
{
	if (!newstep) return; const int L = 12, i = stepn % L, every = p[0] < 0.33f ? 2 : 1;                      /* in rounds of twelve sixteenths: under two bars, always */
	if (i == 0 && (stepn / L) % every == 0) { rp_.k = (rp_.k + 1) % L; if (rf() < 0.25f + p[2] * 0.75f) for (int q = 0; q < 1 + (int)(p[2] * 2.5f); q++) { const int j = (rnd() >> 8) % L; rp_.c[j] = (signed char)((rp_.c[j] + (rf() < 0.5f ? 1 : 9)) % 10); } }
	const int few = 3 + (int)(p[1] * 9.5f), sp_ = 1 + (p[3] > 0.6f);
	for (int w = 0; w < 2; w++) { const int j = (i + (w ? rp_.k : 0)) % L; if ((j * 7 + var[NOTE]) % 12 >= few) continue; const int c = rp_.c[j]; const float m = chord(c % 4) + 12 * (1 + (c > 6 && sp_ > 1)) - (w && p[3] < 0.35f ? 0 : w ? 12 : 0); sing(w, (j % 3 == 0 ? 0.62f : 0.40f) * (w ? 0.85f : 1), m, 1.6f); }
}
/* the sinking line: the chord stays where it is and the bass goes down under it, step by step */
static struct { int i; } dn_;
static void dn_on(void) { dn_.i = -1; }
static void dn_run(const float *p)
{
	if (!newstep) return; const int per = p[2] < 0.33f ? 32 : p[2] < 0.7f ? 16 : 8, deep = 4 + (int)(p[3] * 4.4f), s = stepn % per;
	if (s == 0) dn_.i = (dn_.i + 1) % deep;
	const int byscale = p[0] > 0.5f, held = !byscale || G.prog == 0; float b = byscale ? deg2m(-dn_.i) : G.root - dn_.i; if (!held) b += chord(0) - G.root; while (b > G.root + 2) b -= 12;
	if (s == 0) sing(1, 0.86f, b, per * 0.86f); if (per >= 16 && s == per - 6 && hf(stepn / per, var[NOTE], 5) < 0.55f) sing(1, 0.50f, b + (hf(stepn / per, var[NOTE], 6) < 0.5f ? 12 : 7), 3);
	const int q = stepn & 15; static const unsigned short FIG[7] = {0x4544, 0x1448, 0x2512, 0x4444, 0x9122, 0x5214, 0x1111}; const int up = ((stepn >> 1) + (stepn >> 4) * 3 + var[NOTE]) % 5;
	if ((FIG[var[NOTE]] >> q & 1) && hf(stepn & 63, 3, var[NOTE]) < 0.12f + p[1] * 0.95f) sing(0, 0.36f + 0.16f * hf(q, 2, 2), chord(1 + up % 4) + 12 + (up == 4 ? 12 : 0), 5);
	if (q == 0 && (bars_() & 1) == 0 && p[1] > 0.15f) sing(0, 0.52f, chord(bars_() & 2 ? 2 : 4) + 12, 12);
}
/* one hook that comes back changed: whole; cut short and held; a beat late; landing on another colour; leaning in from next door */
static struct { signed char d[6], g[6]; int n, turn; float end; } hk;
static void hk_make(int v) { static const signed char D[7][6] = {{4, 5, 4, 2, 0, 0}, {7, 6, 4, 6, 2, 0}, {2, 4, 8, 7, 4, 0}, {4, 2, 4, 7, 6, 4}, {9, 7, 8, 4, 0, 0}, {0, 4, 6, 4, 5, 2}, {8, 7, 4, 2, 4, 0}}, GG[7][6] = {{3, 3, 2, 4, 9, 0}, {2, 2, 4, 4, 9, 0}, {4, 2, 6, 2, 9, 0}, {3, 1, 4, 2, 2, 9}, {6, 2, 4, 9, 0, 0}, {2, 3, 3, 2, 4, 9}, {4, 4, 2, 3, 3, 9}}; int n = 0; for (int i = 0; i < 6; i++) { hk.d[i] = D[v][i]; hk.g[i] = GG[v][i]; if (GG[v][i]) n = i + 1; } hk.n = n; }
static void hk_on(void) { hk_make(var[NOTE]); hk.turn = 0; hk.end = -1; ln.n = ln.i = 0; }
static void hk_run(const float *p)
{
	ln_go(); if (!newstep || hush > 0 || (stepn & (renew ? 7 : 15)) || (now_() < hk.end && !renew)) return; renew = 0;
	const int plain = hk.turn == 0 || rf() < 1 - p[0] * 0.85f; const float u = rf(); const int cut = !plain && u < 0.30f, late = !plain && u >= 0.30f && u < 0.52f, colour = !plain && u >= 0.52f; const int lean = rf() < p[2], n = cut ? hk.n - 1 - (hk.n > 4 && rf() < 0.5f) : hk.n;
	ln.n = ln.i = 0; ln.t0 = stepn; float t = late ? 4 : 0, last = 0, M[8], A[8]; const int o = SC[cs_][0] == 7 ? 0 : 0;
	for (int i = 0; i < n; i++) { const int end = i == n - 1; int d = hk.d[i] + o; if (SC[cs_][0] == 5) d = d * 5 / 7; float m = deg2m(d) + 12; if (end) m = colour ? near_(m + (rf() < 0.5f ? 3 : -4)) : near_(m); if (lean && end) { ln_put(t, 1.2f, m + (rf() < 0.6f ? 1 : -1) * (ab(near_(m + 1) - m) < 0.5f ? 1 : 2), 0.46f, 0); t += 1.2f; } M[i] = m; A[i] = t; ln_put(t, end ? 13 : hk.g[i] * 0.95f, m, (end ? 0.74f : 0.52f + 0.06f * i), 0); last = m; t += end ? 13 : hk.g[i]; }
	if (rf() < p[3]) { const float a = (float)(((int)t + 7) & ~7); const int from = n > 3 ? n - 3 : 0; float e = 0; for (int i = from; i < n; i++) { e = (A[i] - A[from]) * 1.5f; ln_put(a + e, i == n - 1 ? 12 : 4, down_(near_(M[i])), 0.46f, 1); } t = a + e + 8; }
	hk.end = stepn + (((int)t + 15) & ~15) + 16 * (int)(p[1] * p[1] * 4.6f * (0.4f + rf())); hk.turn++;
}
/* the long landing: a run, then nothing for a moment, then the note it was going to */
static struct { float end; int up; } ld;
static void ld_on(void) { ld.end = -1; ld.up = var[NOTE] & 1; ln.n = ln.i = 0; }
static void ld_run(const float *p)
{
	ln_go(); if (!newstep || hush > 0 || (stepn & 7) || (now_() < ld.end && !renew)) return; renew = 0;
	const int n = 2 + (int)(p[0] * 6.4f + rf()), up = (ld.up += 1 + (rf() < 0.3f)) & 1; const float g = ex2(1.2f - 2.0f * p[1]), hold = 14 + 8 * rf(); const int goal = up ? 9 + (rnd() >> 9) % 4 : 3 + (rnd() >> 9) % 3; const float land = near_(deg2m(goal + cdeg));
	ln.n = ln.i = 0; ln.t0 = stepn; float t = 0; static const unsigned char SK_[7] = {3, 2, 1, 1, 2, 1, 3}; const int skip = SK_[var[NOTE]];
	for (int i = n; i > 0; i--) { ln_put(t, g * 1.1f, deg2m(goal + cdeg + (up ? -i : i) * skip), 0.34f + 0.05f * (n - i), 0); t += g * (1 + 0.10f * (n - i) / n); }
	if (rf() < p[2]) t += 2 + 2 * (int)(rf() * 3.4f); ln_put(t, hold, land, 0.72f, 0); ln_put(t + 0.12f, hold, bass_(chord(0)), 0.55f, 1); t += hold;
	ld.end = stepn + (((int)t + 15) & ~15) + 16 * (int)(p[3] * p[3] * 4.6f * (0.4f + rf()));
}
/* three loops of five, seven and sixteen notes. They only line up again after five hundred and sixty steps, and a chord changes one step of one */
static struct { signed char a[5], b[7], c[16]; int seen_; } tr3;
static void t3_on(void) { for (int i = 0; i < 5; i++) tr3.a[i] = (signed char)(hf(i, var[NOTE], 41) * 4); for (int i = 0; i < 7; i++) tr3.b[i] = (signed char)(hf(i, var[NOTE], 42) * 5); for (int i = 0; i < 16; i++) tr3.c[i] = (signed char)(hf(i, var[NOTE], 43) * 7); tr3.a[0] = 0; tr3.seen_ = chn; }
static void t3_run(const float *p)
{
	if (!newstep) return;
	if ((tr3.seen_ != chn && !(stepn & 1)) || ((stepn & 31) == 0 && rf() < p[3])) { tr3.seen_ = chn; const u32 r = rnd() >> 8; if (r % 3 == 0) tr3.a[r / 3 % 5] = (signed char)(rf() * 4); else if (r % 3 == 1) tr3.b[r / 3 % 7] = (signed char)(rf() * 5); else tr3.c[r / 3 % 16] = (signed char)(rf() * 7); }
	float hi;
	const int e = stepn >> 1, i5 = e % 5, i7 = (stepn / 1) % 7, i16 = stepn & 15;
	if (!(stepn & 1) && hf(i5, 1, var[NOTE]) < 0.02f + p[0] * 1.1f - (i5 ? 0.12f : 0)) { static const signed char L_[4] = {0, 1, 0, 2}; sing(1, i5 ? 0.55f : 0.78f, chord(L_[(int)tr3.a[i5]]) - (tr3.a[i5] == 2 ? 12 : 0), 2.6f); }
	if (hf(i7, 2, var[NOTE]) < p[1] * 0.95f) sing(0, i7 == 0 ? 0.62f : 0.42f, chord(tr3.b[i7]) + 12, 1.8f);
	if (hf(i16, 3, var[NOTE]) < p[2] * 0.72f) { hi = chord(tr3.c[i16] % 4) + 24; while (hi > 79) hi -= 12; sing(0, 0.26f + 0.10f * ((i16 & 3) == 2), hi, 1.2f); }
}
/* the owner's own loops at 102 beats a minute (used with their leave), as they were played: a bass of 129.3 sixteenths, a flute of 160 that
 * comes in at 77.7. They drift past each other; that's the point. Start and length in tenths of a sixteenth, note, how hard */
static const struct { short at; unsigned char len, m, v; } OB[] = {{0, 27, 33, 84}, {24, 15, 35, 73}, {41, 19, 36, 35}, {60, 41, 38, 32}, {91, 80, 29, 54}, {175, 10, 35, 50}, {185, 28, 36, 62}, {214, 44, 40, 50}, {244, 58, 38, 39}, {298, 60, 31, 127}, {359, 28, 38, 58}, {391, 47, 40, 62}, {445, 9, 41, 100}, {455, 116, 29, 127}, {545, 17, 33, 69}, {564, 8, 43, 27}, {580, 35, 40, 96}, {613, 92, 38, 111}, {654, 13, 33, 100}, {671, 12, 40, 54}, {685, 13, 31, 77}, {704, 39, 33, 127}, {734, 29, 36, 69}, {760, 23, 38, 23}, {781, 52, 40, 47}, {795, 17, 38, 20}, {814, 19, 41, 73}, {826, 86, 29, 127}, {906, 27, 41, 111}, {948, 44, 40, 127}, {987, 67, 33, 93}, {1055, 59, 29, 100}, {1119, 28, 38, 69}, {1155, 35, 40, 104}, {1194, 100, 36, 73}},
	OF[] = {{0, 77, 57, 116}, {51, 110, 52, 55}, {91, 62, 55, 74}, {154, 95, 50, 44}, {238, 62, 60, 36}, {333, 51, 55, 13}, {373, 37, 67, 46}, {384, 33, 65, 63}, {410, 51, 64, 82}, {450, 29, 69, 25}, {461, 33, 67, 68}, {479, 26, 65, 55}, {494, 33, 64, 36}, {519, 51, 62, 48}, {607, 26, 81, 51}, {629, 26, 79, 105}, {640, 26, 77, 105}, {655, 26, 76, 40}, {666, 59, 74, 40}, {691, 51, 76, 52}, {742, 18, 65, 17}, {742, 95, 67, 17}, {801, 37, 69, 101}, {889, 22, 77, 47}, {889, 22, 79, 47}, {889, 33, 76, 47}, {922, 18, 81, 44}, {933, 29, 79, 44}, {947, 26, 77, 44}, {958, 48, 76, 44}, {998, 110, 74, 82}, {1093, 51, 76, 59}, {1134, 33, 79, 59}, {1145, 33, 77, 17}, {1170, 40, 76, 44}, {1196, 40, 79, 32}, {1211, 44, 77, 47}, {1254, 59, 76, 40}, {1291, 80, 72, 55}, {1342, 29, 69, 127}, {1346, 139, 67, 127}, {1401, 59, 72, 101}, {1441, 51, 76, 17}, {1492, 51, 77, 36}, {1536, 62, 76, 71}, {1547, 51, 74, 40}};
#define NOB ((int)(sizeof OB / sizeof OB[0]))
#define NOF ((int)(sizeof OF / sizeof OF[0]))
static struct { float b, f; int bi, fi, on; } ow;
static void ow_on(void)
{
	static const short FL[7] = {-1100, -1000, -880, -777, -560, -330, -60}, BS[7] = {22, 15, 8, 0, 4, 12, 26};      /* another place to start is another way for them to line up */
	ow.bi = BS[var[NOTE]]; ow.b = OB[ow.bi].at; ow.f = FL[var[NOTE]]; ow.fi = 0; ow.on = 1;
}
static void ow_run(const float *p)
{
	const float d = 10 * 1000 / stepms * DT, tr = G.root - 45; ow.b += d; ow.f += d;
	while (ow.bi < NOB && ow.b >= OB[ow.bi].at) { const float v = mix(OB[ow.bi].v / 127.0f, 0.66f, 1 - p[2]); if (hf(ow.bi, var[NOTE], 51) >= p[3] * 0.8f || OB[ow.bi].v > 110) sing(0, 0.30f + 0.62f * v, OB[ow.bi].m + tr, OB[ow.bi].len * 0.1f); ow.bi++; }
	if (ow.b >= 1293) { ow.b -= 1293; ow.bi = 0; }
	while (ow.fi < NOF && ow.f >= OF[ow.fi].at) { const float v = mix(OF[ow.fi].v / 127.0f, 0.55f, 1 - p[2]); if (ow.on && hf(ow.fi, var[NOTE], 52) >= p[3] * 0.8f) sing(1, 0.28f + 0.55f * v, OF[ow.fi].m + tr, OF[ow.fi].len * 0.1f); ow.fi++; }
	if (ow.f >= 1600) { ow.f = -160.0f * (int)(p[1] * 4.9f); ow.fi = 0; ow.on = rf() < p[0] * 1.15f; }
	if (p[0] < 0.02f) ow.on = 0; else if (p[0] > 0.9f) ow.on = 1;
}
/* a shift register's tune: bits go round, and now and then one of them turns over as it passes */
static struct { u32 r; } sr;
static void sr_on(void) { sr.r = hs(var[NOTE], 77, 3) | 1; }
static float sr_next(int who)
{
	const float *p = P[NOTE]; (void)who; const int L = 3 + (int)(p[1] * 13.4f), b = (sr.r >> (L - 1) & 1) ^ (rf() < p[0] * p[0] * 0.6f); sr.r = (sr.r << 1 | b) & 0xFFFFu; nidx++; { const u32 k = (1u << L) - 1; if ((sr.r & k) == k || !(sr.r & k)) sr.r ^= 5; }      /* (never all the same) */
	const int x = (sr.r & 1) * 5 + (sr.r >> 2 & 1) * 2 + (sr.r >> 4 & 1) * 7 + (sr.r >> 7 & 1), y = sr.r >> 3 & 7; if (y * (1.0f / 7) < p[3] * 0.9f - 0.05f) return -1; const float m = deg2m((int)(x * (0.25f + 0.62f * p[2])) + cdeg); return (nidx & 3) == 1 ? near_(m) : m;
}

/* ---------------------------------------------------------------- somebody to answer */
static void an_hear(float m) { for (int i = 3; i; i--) { tl.m[i] = tl.m[i - 1]; tl.at[i] = tl.at[i - 1]; } tl.m[0] = m; tl.at[0] = now_(); if (tl.n < 4) tl.n++; tl.held = 0; }
static void an_run(void)
{
	if (!newstep || !G.ak) return;
	if (G.ak == 3) { static int was = -1; const int s = stepn & 31; if (s == 0 || was != chn) { was = chn; float m = chord((stepn >> 5 & 3) == 3 ? 2 : 0); while (m > 52) m -= 12; while (m < 28) m += 12; later_n(4, 1, 0.55f, m, 24); } return; }
	if (G.ak > 2) return;
	/* once the tune has been quiet for a beat: its last three notes, lower, softer, and a little slower */
	if (tl.n && !tl.held && (now_() - tl.at[0] > 3.5f || (stepn & 63) == 48) && (stepn & 3) == 0) {
		tl.held = 1; int n = tl.n < 3 ? tl.n : 3; while (n > 1 && tl.at[0] - tl.at[n - 1] > 14) n--; const float z = tl.at[n - 1]; float bar = 16 - (stepn & 15); if (bar > 8) bar -= 8;
		for (int i = n - 1; i >= 0; i--) { float m = tl.m[i]; if (G.ak == 2 && i < n - 1) m = near_(2 * tl.m[n - 1] - m); m -= 12; later_n((bar + (tl.at[i] - z) * 1.25f) * stepms, 1, 0.46f - 0.03f * i, m, i ? 3 : 10); } tl.n = 0;
	}
}
