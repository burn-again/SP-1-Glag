/* SPDX-License-Identifier: MIT
 * More tricks: a waltz and its tune, an acid line, something for the pauses; clambering, tumbling, waltz drums, drums that leave the echo
 * its places; and what moves a whole piece: lines that circle the head, lines that come near and go far, and a hand on the echo. */
static long clamber_ = -9999;
static void own_chord(void) { ls_pc[0] = (int)tone(0, 33); ls_pc[1] = (int)tone(npc > 2 ? 2 : 1, 33); for (int k = 0; k < 3; k++) ls_pc[2 + k] = (int)tone(npc + k, 33); vc_pc[0] = (int)tone(0, 33); for (int k = 1; k < 4; k++) vc_pc[k] = (int)tone(k, 45); mu_n = npc + 2 > 6 ? 6 : npc + 2; for (int k = 0; k < mu_n; k++) mu_pc[k] = (int)tone(k, 45); wsh.root = fold((float)G.root, 33); }

/* a waltz: the low note on one, the chord on two and three. Whoever plays the bass has the one */
static void t_waltz(int l, int n, int st)
{
	const int i = n % 3, b = n / 3; if (l == L_BASS) { if (i) return; const int up_ = (b & 1) && h(l, b & 7, 1) < DL(2); play(l, fold((float)croot, LOW_(l)) + (up_ ? pc_[npc > 2 ? 2 : 1] : 0), 0.8f, st * 1.2f, 0); return; }
	if (!i || (i == 2 && R() < DL(0) * 0.7f)) return; if (i == 1 && (b & 3) == 0) M[l].x = R() * DL(3) * 3; const int k = 1 + (int)(DL(1) * 2.99f), inv = 1 + (int)M[l].x; for (int j = 0; j < k; j++) play(l, tone(j + inv, LOW_(l)), (i == 1 ? 0.56f : 0.46f) * (j ? 0.86f : 1), st * 0.62f, j * 150);
}
/* a tune for it, in fours: said, said again with another end, gone somewhere else, and home */
static void t_skate(int l, int n, int st)
{
	const int j = n % 12, b = j / 3, p = n / 12 & 3, was = M[l].lap; const int every = 1 + (int)((1 - DL(3)) * 3.4f);
	if (j == 0 && p == 0 && (was == 0 || n / 48 % every == 0)) { M[l].lap = 1; for (int q = 0; q < 2; q++) { int d = 2 * (int)(R() * 2.99f) + (q ? 2 : 0); for (int k = 0; k < 12; k++) { if (k % 3 == 0) { const int a = d & 1 ? (R() < 0.5f ? 1 : -1) : 0; d += a; } M[l].s[12 * q + k] = (int8_t)d; const float u = R(); d += k % 3 == 2 ? (u < 0.4f ? 1 : u < 0.75f ? -1 : u < 0.9f ? 2 : -2) : u < 0.45f ? 1 : u < 0.9f ? -1 : 2; if (d > 8) d -= 2; if (d < -1) d += 2; } for (int k = 0; k < 4; k++) { const float u = R(); M[l].g[4 * q + k] = (int8_t)(k == 3 ? 4 : u > 0.25f + DL(0) ? 4 : u > DL(0) * 0.7f ? 5 : u > DL(0) * 0.35f ? 6 : 7); } } }
	if (!was && j) return; const int q = p == 2, ry = M[l].g[4 * q + b], bit = 4 >> (j % 3); if (!(ry & bit)) return; if (p == 3 && b == 3 && DL(2) > 0.5f) return; if (b == 3 && R() < DL(2) * 0.35f) return;
	int len = 1; while (j % 3 + len < 3 && !(ry & (4 >> (j % 3 + len)))) len++; int d = M[l].s[12 * q + j]; if (b == 3) d = p == 3 ? 0 : p == 1 ? 1 : 4; const float m = degm(d, LOW_(l)); play(l, m, j % 3 ? 0.5f : 0.64f, st * (len - 0.12f), 0);
	if (h(l, j, 6) < DL(1) * 0.9f) play(l, degm(d - 2, LOW_(l) - 12) + 12 * (degm(d - 2, LOW_(l) - 12) < m - 11), 0.42f, st * (len - 0.12f), 0);
}
/* an acid line: a short loop that begins on the root, with notes that lean harder, notes that slide into the next, and one that changes every two bars at the latest */
#define ON_(k) ((k) % L_ == 0 || h(l, (k) % L_, 2) + ((((k) % L_) * 5 + M[l].dir) % 8 == 0 ? 0.35f : 0) < 0.18f + 0.80f * DL(0))
static void t_acid(int l, int n, int st)
{
	static const int8_t D[16] = {0, 0, 7, 0, 2, 0, -1, 4, 0, 6, 0, 3, 7, 0, 1, 0}; static const uint8_t LN_3[6] = {16, 12, 14, 10, 15, 9}; const int r = (int)X(K_ROLL), L_ = LN_3[r % 6], i = n % L_;
	if (M[l].len != 4000 + r) { M[l].len = 4000 + r; for (int k = 0; k < 16; k++) M[l].s[k] = k ? D[(int)(h(l, k, 1) * 15.99f)] : 0; } const long two = tk / 384; if (two != M[l].next) { M[l].next = two; const int c = DL(1) < 0.02f ? 0 : 1 + (int)(R() * DL(1) * 4.9f); if (c && R() < 0.15f + 0.5f * DL(1)) M[l].dir = (M[l].dir + 1) & 7;      /* (another step or two drops out or comes in) */
		for (int k = 0, tries = 0; k < c && tries < 40; tries++) { const int i_ = 1 + (int)(R() * (L_ - 1.01f)), to = D[(int)(R() * 15.99f)]; if (!ON_(i_) || to == M[l].s[i_]) continue; M[l].s[i_] = (signed char)to; k++; } }
	if (!ON_(i)) return; const int hard = i == 0 || h(l, i, 3) < 0.28f, slide = ON_(i + 1) && h(l, i, 4) < DL(2) * 0.7f; float m = degm(M[l].s[i], LOW_(l)); if (i && h(l, i, 5) < DL(3) * 0.55f) m += 12;
	play(l, m, hard ? 0.84f : 0.56f, st * (slide ? 1.3f : 0.58f), 0);
}
/* something for the pauses: it listens to the drums, and when they have stopped for a moment it says a few notes and lets them ring */
static void t_between(int l, int n, int st)
{
	const long last = struck_at[0] > struck_at[1] ? struck_at[0] : struck_at[1], since = tk - last; (void)n; if (since < 0 || M[l].next > tk) return; if (since < 18 + (int)(DL(1) * 126)) return; if (R() > 0.2f + 0.8f * DL(3)) { M[l].next = tk + 48; return; }
	const int k = 1 + (int)(DL(0) * 5.4f), up_ = R() < 0.6f, from = (int)(R() * 2.99f); const float gap = (0.02f + 0.5f * DL(2) * DL(2)) * 48000; for (int i = 0; i < k; i++) play(l, tone(from + (up_ ? i : k - 1 - i), LOW_(l)), 0.62f - 0.05f * i, st * 6.0f, (int)(gap * i * (0.9f + 0.2f * R()))); M[l].next = tk + 192 + (long)(k * gap / 48000 / tick_s());
}

/* stairs that never land: every step is the same way, and in octaves. The ones far up and far down are hardly there, so nobody hears where they come in */
static void t_stairs(int l, int n, int st)
{
	const int by = (int)(DL(1) * 2.99f), S_ = by == 1 ? npc : SC[cs_][0], most = DL(2) > 0.5f ? 3 : 2; (void)n; if (M[l].lap && R() < DL(3) * 0.7f) { M[l].lap = 0; return; } M[l].lap = 1;
	const int q = (M[l].at++ * (by == 2 ? 3 : 1)) % S_, d = DL(0) < 0.5f ? S_ - 1 - q : q; const float lo = LOW_(l) - 16, m0 = by == 1 ? fold(tone(d, lo), lo) : fold(deg2m(d), lo); float w[4]; for (int j = 0; j < 4; j++) { const float x = (m0 + 12 * j - lo) * (1.0f / 48); w[j] = sin_u(tu(x * 0.5f)); }
	for (int k = 0; k < most; k++) { int b = 0; for (int j = 1; j < 4; j++) if (w[j] > w[b]) b = j; if (w[b] > 0.15f) play(l, m0 + 12 * b, 0.72f * w[b] * w[b], st * 1.5f, k * 90); w[b] = 0; }
}
/* who plays a thing that several lines play together, one of them at a time; the first of them has the dials */
static int crew_(int t, int *who) { int n = 0; for (int l = L_BASS; l < L_PAD; l++) if ((int)X(K_TRICK) == t && is_in(l)) who[n++] = l; return n; }
/* one tune, handed on: everyone plays the next note of it, or the next few, each on a sound of their own. Eight bars of four phrases: said, said again, somewhere else, home */
static void t_relay(int l, int n, int st)
{
	int who[6]; const int nc = crew_(24, who); if (!nc || who[0] != l) return; const int i = n & 15, p = n >> 4 & 3;
	if (i == 0 && p == 0 && (!M[l].len || R() < 0.1f + DL(3) * 0.9f)) { M[l].len = 1; for (int q = 0; q < 2; q++) { static const int8_t AT_[9] = {0, 8, 4, 11, 6, 14, 3, 10, 12}; int8_t *s = &M[l].s[16 * q]; for (int k = 0; k < 16; k++) s[k] = -99; const int c = 3 + (int)(DL(0) * 5.4f); for (int k = 0; k < c; k++) s[AT_[k < 2 ? k : 2 + (k - 2 + (int)(R() * 3)) % 7]] = 0; int d = 2 * (int)(R() * 2.99f) + (q ? 3 : 0), last = 0; for (int k = 0; k < 16; k++) if (s[k] > -99) { s[k] = (int8_t)d; last = k; const float u = R(); d += u < 0.4f ? -1 : u < 0.72f ? 1 : u < 0.86f ? 2 : -3; if (d > 8) d -= 4; if (d < -2) d += 3; } s[last] = q ? 4 : 2; } }
	if (!M[l].len) return; const int8_t *s = &M[l].s[p == 2 ? 16 : 0]; if (s[i] == -99) return; int len = 1; while (i + len < 16 && s[i + len] == -99) len++; const int end = i + len == 16; const int d = end && p == 3 ? 0 : end && p == 1 ? 1 : s[i];
	static const uint8_t PER[4] = {1, 2, 4, 64}; const int e = (int)(DL(1) * 4.99f), c = M[l].at++; int a = e == 3 ? n >> 4 : e == 4 ? (int)((float)n / 64 + R()) : c / PER[e]; if (c == 0) M[l].lap = a; const int w = who[a % nc], nx = who[(a + 1) % nc]; if (len > 7) len = 7;
	const float m = degm(d, 57), held = DL(2); play(w, m, i == 0 ? 0.72f : 0.58f, st * len * (0.55f + 0.9f * held), 0); if (nc > 1 && held > 0.05f && len > 1 && R() < held * 1.4f) play(nx, m, 0.3f + 0.2f * held, st * len * (0.5f + 0.9f * held), (int)(st * len * 0.45f * tick_s() * 48000));
}
/* whatever the tune plays, later: an echo that somebody else plays. Runs every tick */
static void t_behind(int l)
{
	static const short BE_[7] = {36, 48, 72, 96, 144, 192, 288}; const long late = BE_[(int)(DL(0) * 6.99f)]; const int c = ear_.n < 16 ? ear_.n : 16; for (int i = 0; i < c; i++) if (ear_.at[i] + late == tk && R() < 0.1f + DL(1)) { float m = ear_.m[i]; if (DL(3) > 0.5f) m = nearest(m); play(l, m, ear_.v[i] * (1.05f - 0.65f * DL(2)), ear_.len[i], ear_.late[i]); }
}
/* as a tower rings: everybody has one note, they go from the top down, and every round neighbors change places */
static void t_tower(int l, int n, int st)
{
	int who[6]; const int nc = crew_(26, who); (void)n; if (!nc || who[0] != l) return; if (M[l].len != nc) { M[l].len = nc; for (int k = 0; k < nc; k++) M[l].g[k] = (int8_t)k; M[l].at = M[l].lap = 0; }
	if (M[l].at >= nc) { const int gap = M[l].lap & 1 ? 1 + (int)(DL(1) * 8.4f) : DL(1) > 0.6f ? 1 : 0; if (M[l].at < nc + gap) { M[l].at++; return; } M[l].at = 0; for (int k = M[l].lap & 1; k + 1 < nc; k += 2) { const int8_t x = M[l].g[k]; M[l].g[k] = M[l].g[k + 1]; M[l].g[k + 1] = x; } M[l].lap++; if (R() < DL(0) * 0.6f) { const int k = (int)(R() * (nc - 1.01f)); const int8_t x = M[l].g[k]; M[l].g[k] = M[l].g[k + 1]; M[l].g[k + 1] = x; } }
	const int i = M[l].at++, b = M[l].g[i]; play(who[b], tone((nc - 1 - b) * (DL(3) > 0.5f ? 2 : 1), 50), i == 0 ? 0.7f : 0.54f, st * (0.9f + 9 * DL(2) * DL(2)), 0);
}

/* up in the attic: feet on boards, something heavy pushed aside, a pile that comes down, hands in a box; and in between somebody stands still and listens */
static void d_clamber(int l, int n)
{
	clamber_ = tk; const float loose = DL(3); (void)n; if (M[l].at >= M[l].len) {
		if (M[l].dir > 0) { const int big = M[l].dir == 2 || M[l].dir == 3; M[l].dir = 0; M[l].at = 0; M[l].len = 2 + (int)((1 - DL(0)) * (6 + 22 * R()) * (big ? 1.4f : 1)); return; }
		const float w[4] = {1.4f, 0.5f + 2.6f * DL(1), 2.4f * DL(2), 0.4f + 1.8f * (1 - DL(1))}, u = R() * (w[0] + w[1] + w[2] + w[3]); int g = 1; float a = w[0]; while (g < 4 && u > a) a += w[g++]; if (g == M[l].lap && g != 1) g = 1; M[l].lap = g; M[l].dir = g; M[l].at = 0; M[l].x = g == 1 ? M[l].x : R() * 1.5f - 0.75f; M[l].f = 0.6f + 0.4f * R();
		M[l].len = g == 1 ? 4 * (2 + (int)(R() * 4)) : g == 2 ? 8 + (int)(R() * 9) : g == 3 ? 11 : 8 + (int)(R() * 12);
	}
	const int i = M[l].at++, g = M[l].dir, L_ = M[l].len, late = (int)(R() * loose * 5200); float x = M[l].x; const int st = STEPT[(int)X(K_STEP)];
	switch (g) {
	case 1: if (i % 4 == 0) { x = cl(x + (R() - 0.4f) * 0.35f * (M[l].f > 0.8f ? -1 : 1), -0.8f, 0.8f); M[l].x = x; okpan_[l] = x; strike(l, 2, 0.45f + 0.35f * R(), late); if (R() < 0.3f) strike(l, 5, 0.35f + 0.3f * R(), late + 2400); } break;
	case 2: { const int end = L_ * 3 / 4; okpan_[l] = x; if (i == 0) { shove_((end + 0.4f) * st * tick_s(), M[l].f, x); if (oair != 0) strike(l, 4, 0.5f + 0.3f * M[l].f, 0); } if (oair != 0 && i && i < end && i % 3 == 0) strike(l, 4, 0.3f + 0.3f * R(), late); if (i == end) { strike(l, 0, 0.72f + 0.24f * M[l].f, 0); strike(l, 5, 0.5f, 900); } if (i > end && R() < 0.4f) strike(l, 3, 0.2f + 0.25f * R(), late); break; }
	case 3: { static const signed char T_[11] = {3, -1, 1, -1, 1, 0, 1, 3, 2, 3, 3}; okpan_[l] = cl(x + 0.05f * i, -0.8f, 0.8f); if (T_[i] >= 0 && (i < 6 || R() < 0.7f)) strike(l, T_[i], (i == 5 ? 0.92f : i < 5 ? 0.4f + 0.08f * i : 0.5f - 0.05f * (i - 6)) * (0.85f + 0.15f * R()), late); break; }
	case 4: okpan_[l] = cl(x + 0.3f * (R() - 0.5f), -0.8f, 0.8f); if (R() < 0.5f) strike(l, R() < 0.16f ? 1 : 3, 0.18f + 0.34f * R() * M[l].f, late + (int)(R() * 1500)); break;
	}
}
/* a block of concrete in a washing machine: up one side and down again, a bounce or three, now and then it sticks and the turn is empty. One way, still, the other way, still;
 * then it spins until the block is only a throb, runs out, and nothing. The drum itself is in own.h, so that the water knows where it is */
static const struct { float bars, sp; signed char dir; } CYC_[9] = {{2, 0.5f, 1}, {0.75f, 0, 1}, {2, 0.5f, -1}, {0.75f, 0, -1}, {1.5f, 0.75f, 1}, {0.5f, 0, 1}, {3, 3.4f, 1}, {2, 0, 1}, {1, 0, 1}};
static void d_tumble(int l)
{
	const float bps = rate / 48; if (!M[l].lap || tk >= M[l].next) { int p = M[l].lap ? M[l].lap % 9 : 0; if (p == 6 && DL(1) < 0.03f) p = 8; M[l].lap = p + 1; float b = CYC_[p].bars * ex2(2 * (DL(3) - 0.5f)); if (p == 6) b *= 0.35f + 1.3f * DL(1); if (CYC_[p].sp == 0 && p != 7) b *= 0.4f + 1.6f * DL(2); M[l].next = tk + (long)(b * 4 + 0.5f) * 48; if (M[l].next <= tk) M[l].next = tk + 24; if (p != 7) wsh.dir = CYC_[p].dir; if (p == 0 || p == 6) strike(l, 5, 0.4f, 0); }
	const int p = M[l].lap - 1; const float to = CYC_[p].sp * bps * (p == 6 ? 0.55f + 0.6f * DL(1) : 1); wsh.sp += (to - wsh.sp) * (p == 6 ? 0.006f : p == 7 ? 0.009f : 0.05f); if (wsh.sp < 0.05f && to == 0) wsh.sp = 0; wsh.driven = 1; const float a = wsh.at; wsh.at += wsh.sp * tick_s(); okpan_[l] = 0.35f * wsh.dir * (wsh.sp > 2 ? 0 : 1);
	const float fall = M[l].f > 0 ? M[l].f : 0.42f; const int hit = a < fall && wsh.at >= fall, round_ = wsh.at >= 1; if (round_) { wsh.at -= 1; M[l].f = 0.36f + 0.16f * R(); } if (quiet_(l)) return;
	if (wsh.sp > 1.7f * (bps < 1.4f ? 1 : bps / 1.4f)) { if (hit) strike(l, wsh.sp < 3.2f ? 0 : 1, cl(0.85f - 0.11f * wsh.sp, 0.22f, 0.7f), 0); return; }      /* pinned to the wall: a throb */
	if (hit && wsh.sp > 0.15f) { if (p < 5 && R() < 0.05f + 0.25f * (1 - DL(0))) { if (R() < 0.5f) strike(l, 3, 0.3f, 0); return; } const float v = 0.76f + 0.2f * R(); strike(l, 0, v, 0); float t = 0, g = 0.13f + 0.07f * R(), w = v * 0.62f; const int k = (int)(R() * (1 + DL(0) * 3.2f)); for (int i = 0; i < k; i++) { t += g; strike(l, i ? 2 : 1, w, (int)(t * 48000)); g *= 0.64f; w *= 0.62f; } if (R() < 0.5f) strike(l, 4, 0.35f + 0.3f * R(), 1800); }
	else if (wsh.sp > 0.2f && tk % 12 == 0 && R() < 0.07f) strike(l, 3, 0.18f + 0.2f * R(), 0);
}
static void d_waltz(int l, int n)        /* one, and two soft ones after it */
{
	const int i = n % 3, b = n / 3, w = i + 3 * (b & 3), y = 7 * ((b >> 2) % 11); if (DL(3) > 0.02f && (b & 7) >= 8 - (int)(DL(3) * 4.4f)) return; if (i == 0) { strike(l, 0, b & 1 ? 0.62f : 0.76f, 0); return; } if (h(l, w, 1 + y) < 0.15f + DL(0)) strike(l, 3, i == 1 ? 0.36f : 0.28f, 0); if (h(l, w, 2 + y) < DL(1) * 0.8f) strike(l, 2, 0.24f + 0.1f * R(), 0); if ((b & 7) == 7 && R() < DL(2)) strike(l, i == 1 ? 2 : 1, 0.4f, 0);
}
/* a few drums, and the echo of them: more only where none of its repeats falls */
static void d_fill(int l, int n)
{
	const int s = n & 15, b = n >> 4, st = STEPT[(int)X(K_STEP)]; if (s == 0 && b % 2 == 0) { if (R() < DL(3)) M[l].lap = 1 + (int)(R() * 60); M[l].dir = DL(2) > 0.02f && (b & 3) == 2 && R() < 0.25f + 0.75f * DL(2); }
	const int salt = M[l].lap; const float et = echo_ticks() / st; static const uint8_t K2[4] = {10, 7, 6, 11}, S1[3] = {8, 12, 4}; int ro[16]; for (int i = 0; i < 16; i++) ro[i] = -1; ro[0] = 0; ro[S1[(int)(h(l, 1, 20 + salt) * 2.99f)]] = 1; if (h(l, 2, 20 + salt) < DL(0) * 1.3f) ro[K2[(int)(h(l, 3, 20 + salt) * 3.99f)]] = 0; if (h(l, 4, 20 + salt) < DL(0)) { const int a = 1 + 2 * (int)(h(l, 5, 20 + salt) * 6.99f); if (ro[a] < 0) ro[a] = 3; }
	if (M[l].dir && (b & 1)) { if (s == 0) strike(l, 0, 0.8f, 0); return; } if (ro[s] >= 0) { strike(l, ro[s], ro[s] == 0 ? (s ? 0.66f : 0.86f) : ro[s] == 1 ? 0.7f : 0.44f, 0); return; }
	for (int i = 0; i < 16; i++) if (ro[i] == 0 || ro[i] == 1) for (int k = 1; k < 4; k++) { float d = (float)s - (i + k * et); while (d < -8) d += 16; if (ab(d) < 0.7f) return; }
	if (h(l, s + 16 * (b & 1), 40 + salt) < DL(1) * 0.75f) { const float u = h(l, s, 60 + salt); strike(l, u < 0.45f ? 3 : u < 0.8f ? 2 : 5, 0.2f + 0.26f * h(l, s + 16 * (b & 3), 61), 0); }
}

/* a hand on the echo: a line thrown into it for a moment; its time moved, and back; its repeats ridden up until they fill the room, and cut */
static void hand_(void)
{
	static const uint8_t EV_[4] = {1, 2, 4, 8}; const int mode = (int)gp[G_HAND]; if (!mode || gp[G_LIVE] > 0.5f) { if (hd.what || hd.ek >= 0) { const int k = hd.ek; hd.what = 0; hd.who = hd.ek = -1; if (k >= 0) space_(); } return; }
	if (hd.what && tk >= hd.until) { if (hd.what == 3) { hd.what = 4; hd.until = tk + 60; } else { if (hd.what == 2) { hd.ek = -1; space_(); } hd.what = 0; hd.who = -1; } }
	if (tk < hd.next) return; const int first = tk < 96; const long ev = 192L * EV_[(int)cl(gp[G_HOFT], 0, 3)]; hd.next = (tk / ev + 1) * ev + 48 * ((int)(R() * 3.99f) - 2); if (hd.next <= tk) hd.next += ev; if (first || hd.what) return;
	const int w = mode == 4 ? 1 + (int)(R() * 2.99f) : mode; hd.what = w; if (w == 1) { int c[8], k = 0; for (int l = 0; l < 8; l++) if (l != L_BASS && !quiet_(l)) c[k++] = l; if (!k) { hd.what = 0; return; } hd.who = c[(int)(R() * (k - 0.01f))]; hd.until = tk + 24 + 24 * (int)(R() * 3.99f); }
	else if (w == 2) { static const int8_t TO[10][3] = {{7, 6, 1}, {0, 7, 6}, {1, 0, 7}, {1, 0, 2}, {3, 2, 1}, {6, 7, 0}, {5, 7, 0}, {6, 5, 0}, {8, 8, 8}, {9, 9, 9}}; hd.ek = TO[(int)cl(gp[G_ECHO], 0, 9)][(int)(R() * 2.99f)]; hd.until = tk + 96 + 48 * (int)(R() * 2.99f); space_(); }
	else hd.until = tk + 144 + 48 * (int)(R() * 3.99f);
}
/* ten milliseconds of all that: where each line is, and how long the echo goes on */
static int placed, handled; static float turn_all, turn_l[NL];
static void place_(void)
{
	shv.own = tk - clamber_ > 400; { static const float B_[5] = {8, 4, 2, 1, 0.5f}; const float t = rate / 192 / B_[(int)cl(gp[G_ASPEED], 0, 4)]; wl_turn = gp[G_AROUND] > 0.5f ? t : 0.2f; turn_all += t * 0.01f; turn_all -= (int)turn_all; static const float W[NL] = {1, -1.31f, 1, 0.77f, -1.13f, 0.61f, 0.89f, -1.27f, 0.7f, 1}; for (int l = 0; l < NL; l++) { turn_l[l] += t * W[l] * 0.01f + 1; turn_l[l] -= (int)turn_l[l]; } }
	const int a = (int)gp[G_AROUND], nf = gp[G_FORM] == 6; if (a || nf || hd.who >= 0 || placed) {
		placed = 0; static const uint8_t LN_4[NL] = {7, 9, 5, 6, 8, 11, 7, 9, 13, 10}, EV_[5] = {2, 4, 8, 16, 32}; const float wide = gp[G_AWIDE], bars = (float)tk / 192 / EV_[(int)cl(gp[G_FEVERY], 0, 4)] * 4;
		for (int l = 0; l < NL; l++) {
			float pan = 0, far = 0; const int b = slot_[l]; if (a && l != L_BASS && l != L_KIT && !(b == 7 && oair == 3)) { float p = a == 1 ? turn_all + 0.09f * l : turn_l[l]; p -= (int)p; const u32 u = tu(p); pan = sin_u(u) * wide; far = 0.42f * wide * (0.5f - 0.5f * sin_u(u + 0x40000000u)); }
			if (nf && !X(K_ALWAYS)) { float p = bars / LN_4[l] + 0.37f * l; p -= (int)p; float f = 0.5f - 0.5f * sin_u(tu(p) + 0x40000000u); f = f * f * (3 - 2 * f) * (0.25f + 0.75f * gp[G_FDEPTH]); if (f > far) far = f; }
			const float snd = hd.who == l ? 0.25f + 0.65f * gp[G_HFAR] : 0; if (pan || far || snd) placed = 1;
			if (b < 0) { const int g = l == windl ? LG_WIND : LG_OF[l]; lq_pan[g] = pan * 0.42f; lq_far[g] = far * 0.34f; lq_wet[g] = far * 0.3f; lq_near[g] = -0.55f * far; lq_snd[g] = snd; } else if (b < 4) { pl_[b].pan = pan * 0.85f; pl_[b].far = far; pl_[b].snd = snd; } else if (b > 4) { ol_[l].pan = pan * 0.85f; ol_[l].far = far; ol_[l].snd = snd; }
			if (b == 5) { int v = 0; while (v < NAC - 1 && acof[v] != l) v++; acf[v] = far; } if (b == 8) mefar[l] = far;
		}
	}
	/* (as Glag has it: 0.45 to 0.85 of it comes back) */
	const float d = cl(0.15f + 0.9f * gp[G_ELEV] + 0.4f * (gp[G_EFB] - 0.5f), 0, 1), f0 = 0.45f + 0.4f * d, to = gp[G_LIVE] > 0.5f ? 0.08f + 0.86f * gp[G_LREP] : hd.what == 3 ? f0 + (0.93f - f0) * (0.3f + 0.7f * gp[G_HFAR]) : hd.what == 4 ? 0.06f : f0; if (hd.rep <= 0) hd.rep = f0;
	hd.rep += (to - hd.rep) * (gp[G_LIVE] > 0.5f || hd.what == 4 ? 0.3f : 0.02f); if (ab(hd.rep - to) < 1e-3f) hd.rep = to; erep = hd.rep * 0.948f; const int touch = hd.rep != f0; if (touch || handled) { handled = touch; gl_echo_x(hd.rep / f0); const float x = (1 - hd.rep) / (1 - f0); ehand = x < 1 ? 0.45f + 0.55f * x : 1; }
}
