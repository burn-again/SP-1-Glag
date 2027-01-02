/* SPDX-License-Identifier: MIT
 * Drums that drive the rest, after the percussion part and the matrix of the owner's own synth. Each of the four lanes keeps the rhythm's time or a pattern of its own; is heard, silent, or takes another sound each time; moves two things, by
 * so much and in one of four shapes; and can play a line against the tune, or an arp. A silent lane costs next to nothing. */
enum { W_SRC, W_RATE, W_SHIFT, W_COMB, W_SEND, W_T1, W_A1, W_S1, W_D1, W_T2, W_A2, W_S2, W_D2, W_TURN, W_WHO, W_MOT, W_ARP, W_ASRC, W_RANGE, W_OCT, W_LEV, W_LEN, NW };
enum { M_ALL = 1, M_LEV = 2, M_BRI = 6, M_ECHO = 10, M_ROOM = 11, M_FB = 12, M_THIN = 13, M_PAR = 14, M_LIFE = 34, NM_ = 59 };
static struct { float amt, w[4][NW]; } Z;
static const float Z0[NW] = {0, 3, 0, 0, 0, 0, -0.6f, 0, 0.3f, 0, 0.5f, 0, 0.3f, 0, 0, 0, 0, 0, 1, 0, 0.55f, 0.35f};
static void sing_now(int w, float vel, float midi, float steps);
static int zon, own_;                                   /* own_: 1 a pattern of the lane's own, 2 a finger */
static struct { float y, peak, k, t, dur, amt; signed char ix, sh; } RG[4][2];           /* the envelope a hit sets off, for each of its two targets; ix is where that target stands in MF_ */
static struct { int last, astep, adir, prev, drift, rr, tt, wt, inv, base, since, was; float fl; } LN_[4];
static float MO[NM_], WT_[8], PA[8], DLV[4] = {1, 1, 1, 1}, TP[2]; static signed char MF_[8]; static int mfn, mlev, mlife;
static const signed char MSLOT[5] = {VOX, ANS, HIT, AIR, FX};

/* ---- the tune, as the lanes hear it: the step of the scale it is on, how far it just moved, and which steps had a note */
static int mdeg, mwas, mmove, sung_; static float tlast, sungv; static u32 thist;
static int m2deg(float m) { const signed char *s = SC[cs_]; const int n = s[0]; int o = 0; float r = m - G.root + 0.5f; while (r < 0) { r += 12; o--; } while (r >= 12) { r -= 12; o++; } r -= 0.5f; int b = 0; float bd = 99; for (int i = 0; i <= n; i++) { const float d = ab((i < n ? s[1 + i] : 12) - r); if (d < bd) { bd = d; b = i; } } return o * n + b; }
static void heard_(float m) { const float t = now_(); const int d = m2deg(m); if (t - tlast < 0.12f && t >= tlast) { if (d <= mdeg) return; } else mwas = mdeg; mdeg = d; mmove = d - mwas; tlast = t; thist |= 1u << ((int)(t + 0.5f) & 31); }
static int tune_on(int back)
{
	if (thist >> ((stepn - back) & 31) & 1) return 1; if (back) return 0;
	const float left = (1 - stepf) * stepms * 0.5f; for (int i = 0; i < 40; i++) if (EV[i].t && EV[i].t < left && (EV[i].lane == 9 ? !EV[i].who : EV[i].who != 30 && (G.nmask >> EV[i].lane & 1))) return 1; return 0;
}

/* ---- when: the owner's own fifteen patterns */
static const signed char RATE_[7] = {-4, -3, -2, 1, 2, 3, 4};
static int gold_(int i) { const uint64_t g = 2654435769u; return (u32)((i + 1) * g >> 32) > (u32)(i * g >> 32); }      /* the Fibonacci word: the step where i times 0.618 turns over */
static int fires(const float *z, int idx, int sh)
{
	static const struct { unsigned short on, n; } E[6] = {{0xA4, 8}, {0xDA, 8}, {0xA94, 12}, {0xD6A, 12}, {0xAA54, 16}, {0xD5AA, 16}};      /* 3 in 8, 5 in 8, 5 in 12, 7 in 12, 7 in 16, 9 in 16 */
	const int s = (int)z[W_SRC], c = (int)z[W_COMB]; int h = 0;
	if (s == 1) h = 1;
	else if (s <= 7) h = E[s - 2].on >> idx % E[s - 2].n & 1;
	else if (s <= 9) h = gold_(idx) == (s == 8);
	else if (s <= 11) { u32 x = idx; int b = 0; while (x) { b ^= x & 1; x >>= 1; } h = b == (s == 11); }
	else if (s == 12) h = !tune_on(sh);
	else if (s == 14) h = tune_on(10 + sh) && !tune_on(0);           /* the tune's own rhythm, a golden section of the bar later, and never on top of it */
	else if (s == 15) h = tune_on(sh);
	return c == 1 ? h && !tune_on(0) : c == 2 ? h && tune_on(0) : c == 3 ? !h : h;
}
static void lanes(void)
{
	if (newstep) thist &= ~(1u << ((stepn + 1) & 31));
	if (!G.mod[NOTE] && mdeg != cdeg) { mmove = cdeg - mdeg; mdeg = cdeg; }        /* (no tune: the chords lead) */
	const int s1 = sung_; const float v1 = sungv; sung_ = 0; static float was; const int half = stepf >= 0.5f && (was < 0.5f || newstep); was = stepf;
	if (!zon || (bypass & 4) || stepn < 0) return;
	for (int l = 0; l < 4; l++) {
		const float *z = Z.w[l]; const int s = (int)z[W_SRC]; if (!s) continue;
		const int sh = (int)z[W_SHIFT] + (rock > 0 && MIXED ? rock * 3 : 0), r = RATE_[(int)z[W_RATE]]; int go = 0; float v = 0.82f;
		if (s == 13) { if (half) { go = !tune_on(sh & 15) && tune_on((sh & 15) + 1); v = 0.66f; } }           /* off the grid: halfway into the rest after a note */
		else if (s == 15 && r == 1 && !sh && z[W_COMB] < 1) { go = s1; v = cl(v1 * 1.25f, 0.3f, 0.95f); }
		else if (r > 0) { const int sub = stepn * r + (int)(stepf * r); if (sub != LN_[l].last) { LN_[l].last = sub; if (sub % r) v = 0.62f; go = fires(z, sub + 4800 - sh, sh & 15); } }
		else if (newstep) { const int d = -r, si = stepn + 4800 - sh; if (si % d == 0) go = fires(z, si / d, sh & 15); }
		if (go && hush <= 0) { own_ = 1; hit(l, v, stepn & 7); own_ = 0; }
	}
}

/* ---- what a hit moves. The shapes: 0 pump, at once and slowly back; 1 blip, there and gone; 2 hold; 3 ramp, climbs and drops */
static void env_go(int l, int j, float vel)
{
	const float *q = Z.w[l] + W_T1 + 4 * j; const int sh = (int)q[2]; const float dur = cl(q[3], 0.02f, 4);
	if (sh < 2 && vel < RG[l][j].y) return; RG[l][j].t = 0; RG[l][j].dur = dur; RG[l][j].peak = vel; RG[l][j].sh = sh; RG[l][j].k = sh < 2 ? ex2(-DT * 1.4427f / (dur * (sh ? 0.25f : 0.35f))) : vel * DT / dur; RG[l][j].y = sh < 3 ? vel : 0;
}
static void env_run(int l, int j)
{
	const int sh = RG[l][j].sh; float y = RG[l][j].y; int over;
	if (sh < 2) { y *= RG[l][j].k; over = y < 0.002f; } else { over = (RG[l][j].t += DT) > RG[l][j].dur; if (sh == 3) y += RG[l][j].k; }
	if (over) y = RG[l][j].peak = 0; RG[l][j].y = y;
}
/* the drums read their faders when they are struck, so what a hit does to the drums is there before it sounds */
static void par_(int i, float mo) { const int d = MF_[i], s = d == M_FB ? ECHO : MSLOT[(d - M_PAR) >> 2], k = d == M_FB ? 1 : (d - M_PAR) & 3; const float b = P[s][k] - PA[i], x = cl(b + mo, 0, 1); PA[i] = x - b; P[s][k] = x; }
static void moves(int struck)
{
	if (!mfn) return; for (int i = 0; i < mfn; i++) WT_[i] = 0;
	for (int l = 0; l < 4; l++) for (int j = 0; j < 2; j++) if (RG[l][j].peak > 0) { if (!struck) env_run(l, j); WT_[RG[l][j].ix] += RG[l][j].y * RG[l][j].amt; }
	for (int i = 0; i < mfn; i++) {
		const int d = MF_[i]; float m = MO[d]; const float w = WT_[i]; if (w == 0 && m == 0) continue;
		const int now = d == M_THIN || (d >= M_PAR + 8 && d < M_PAR + 12); if (struck && !now) continue;
		m += (w - m) * (now ? 1 : ab(w) > ab(m) ? 0.28f : 0.5f); if (w == 0 && ab(m) < 0.0005f) m = 0; MO[d] = m;
		if ((d >= M_PAR && d < M_LIFE) || d == M_FB) par_(i, m); else if (d >= M_BRI && d < M_ECHO) { const int b = d - M_BRI; const float s = SS[b][K_BRI], x = cl(s + m * 0.48f, 0, 1); PA[i] = x - s; SS[b][K_BRI] = x; }
	}
}
static void moved(void) { for (int i = 0; i < mfn; i++) if (PA[i] != 0) { const int d = MF_[i]; if (d == M_FB) P[ECHO][1] -= PA[i]; else if (d >= M_PAR && d < M_LIFE) P[(int)MSLOT[(d - M_PAR) >> 2]][(d - M_PAR) & 3] -= PA[i]; else if (d >= M_BRI && d < M_ECHO) SS[d - M_BRI][K_BRI] -= PA[i]; PA[i] = 0; } }
static float duck_(int b) { float g = cl(1 + MO[M_LEV + b], 0.0005f, 3); if (b != 2) g *= cl(1 + MO[M_ALL], 0.0005f, 3); return g; }

/* ---- what a hit plays: a line made from the tune's, or an arp */
static float tone_up(float m, int i)            /* the i-th note of the chord that is sounding, from m upward */
{
	int mask = 0; for (int k = 0; k < 4; k++) { const int c = (int)(chs->t[2] ? G.root + chs->semi + chs->t[k] : deg2m(cdeg + (SC[cs_][0] == 7 ? 2 * k : k))) + 120; mask |= 1 << (c % 12); }
	int n = (int)(m + 0.5f); for (int go = 0; go < 60; go++, n++) if ((mask >> ((n + 120) % 12) & 1) && i-- <= 0) break; return n;
}
static float lane_note(int l)
{
	const float *z = Z.w[l]; const int n = SC[cs_][0], oc = (int)z[W_OCT]; int d;
	switch ((int)z[W_MOT]) {
	case 1: d = mdeg + 2; break; case 2: d = mdeg + 4; break; case 3: d = mdeg + n; break; case 4: d = -mdeg; break;
	case 5: d = LN_[l].prev - mmove; while (d > mdeg + n) d -= n; while (d < mdeg - 2 * n) d += n; break;     /* against the tune's last step, from its own last note */
	case 6: d = 0; break; case 7: LN_[l].drift = (int)cl(LN_[l].drift + (lrnd() >> 9 & 1 ? 1 : -1) * (1 + (lrnd() >> 11 & 1)), -7, 7); d = mdeg + LN_[l].drift; break;
	case 8: d = mdeg + 6; break; case 9: d = mdeg + 8; break; default: d = mdeg;
	}
	LN_[l].prev = d; d += oc * n; const int a = (int)z[W_ARP], ra = (int)cl(z[W_RANGE], 1, 3); if (!a) return deg2m(d);
	if (z[W_ASRC] == 2) while (deg2m(d) < 31 + 12 * ra) d += n; else while (deg2m(d) > 86 - 12 * ra) d -= n;
	const int sc = (int)z[W_ASRC], len = sc ? 5 : 4, span = len * ra; int i, *q = &LN_[l].astep;
	/* the same chord on the same note for two bars: it starts one note further on */
	if (d != LN_[l].base || LN_[l].was != chn) { LN_[l].base = d; LN_[l].was = chn; LN_[l].since = stepn; LN_[l].inv = 0; } else if (stepn - LN_[l].since >= 32) { LN_[l].since = stepn; LN_[l].inv++; }
	if (a == 1) i = (*q)++ % span; else if (a == 2) i = span - 1 - (*q)++ % span;
	else if (a == 3) { i = *q; if (!LN_[l].adir) LN_[l].adir = 1; *q += LN_[l].adir; if (*q >= span - 1) { *q = span - 1; LN_[l].adir = -1; } else if (*q <= 0) { *q = 0; LN_[l].adir = 1; } if (i > span - 1) i = span - 1; }
	else if (a == 4) { i = (lrnd() >> 8) % span; if (i == *q) i = (i + 1) % span; *q = i; }
	else { const int h = (span - 1) / 2, k = (*q)++ % span; i = k == 0 ? h : k & 1 ? (h - (k + 1) / 2 >= 0 ? h - (k + 1) / 2 : k) : (h + k / 2 < span ? h + k / 2 : k); }      /* from the middle outward */
	i += LN_[l].inv % 3;
	if (!sc) return tone_up(deg2m(d), i);
	return deg2m(d + (sc == 2 ? -1 : 1) * (2 * (i % 5) + n * (i / 5)));
}
/* returns 0 if the drum itself stays quiet, -1 if this hit isn't one of the lane's at all, 1 its drum, 2 to 5 another lane's, 6 its drum in tune, 7 the next of its kind */
static float tuned_, kinv_; static int kin_;
static const unsigned char QU[38] = {15, 12, 10, 15, 12, 4, 11, 11, 18, 19, 21, 30, 19, 21, 19, 29, 17, 22, 20, 22, 28, 18, 20, 21, 32, 25, 25, 35, 41, 26, 28, 27, 28, 25, 26, 30, 28, 25};      /* how far under full each drum is, in dB: the next of its kind is played as loud as the lane's own */
static int lane_hit(int l, float vel, int who)
{
	const float *z = Z.w[l]; const int send = (int)z[W_SEND]; if (who == 30) return send != 1; if (z[W_SRC] > 0 && !own_) return -1;
	LN_[l].fl = vel; if (z[W_TURN] > 0 && z[W_T1] > 0 && z[W_T2] > 0) env_go(l, LN_[l].tt++ & 1, vel); else for (int j = 0; j < 2; j++) if (z[W_T1 + 4 * j] > 0) env_go(l, j, vel); if (mfn) moves(1);
	int w = (int)z[W_WHO]; if (w == 4) w = G.mod[ANS] && G.mod[VOX] ? 1 + (LN_[l].wt++ & 1) : 1; if (rock <= -3 && MIXED) w = 0;
	if (w) { float m = lane_note(l); if (w < 3) { while (m < 31) m += 12; while (m > 91) m -= 12; own_ |= 4; sing_now(w - 1, cl(vel * z[W_LEV] * 1.15f, 0.05f, 1), m, 0.5f * ex2(z[W_LEN] * 4.5f)); own_ &= 3; } else tuned_ = m; }
	if (send == 1 || (MO[M_THIN] > 0.01f && lrf() < MO[M_THIN])) return 0;
	if (w == 3 && G.mod[HIT] == 5) return 6;
	if (send == 3 || (send == 2 && G.mod[HIT] != 5)) { for (int go = 0; go < 4; go++) { const int k = LN_[l].rr++ & 3; if (G.mod[HIT] != 5 || G.dl[k]) return 2 + k; } }
	if (send == 2) { static const unsigned char F0[5] = {1, 10, 15, 25, 34}, F1[5] = {9, 14, 23, 33, 38}; const int s = G.dl[l]; for (int f = 0; f < 5; f++) if (s >= F0[f] && s <= F1[f]) { kin_ = F0[f] + (s - F0[f] + (LN_[l].rr++ & 3)) % (F1[f] - F0[f] + 1); kinv_ = cl(ex2((QU[kin_ - 1] - QU[s - 1]) * 0.1661f), 0.3f, 1.5f); return 7; } }
	return 1;
}
static void drive_mark(void)
{
	zon = mfn = mlev = mlife = 0; for (int b = 0; b < 4; b++) bri_[b] = 0; for (int i = 0; i < NM_; i++) MO[i] = 0;
	for (int l = 0; l < 4; l++) { const float *z = Z.w[l]; if (z[W_SRC] > 0 || z[W_SEND] > 0 || z[W_T1] > 0 || z[W_T2] > 0 || z[W_WHO] > 0) zon = 1; for (int j = 0; j < 2; j++) { const int d = (int)z[W_T1 + 4 * j]; int k = 0; if (!d) { RG[l][j].y = RG[l][j].peak = 0; continue; } while (k < mfn && MF_[k] != d) k++; if (k == mfn) { PA[mfn] = 0; MF_[mfn++] = d; } RG[l][j].ix = k; RG[l][j].amt = Z.w[l][W_A1 + 4 * j] * Z.amt; mlev |= d < M_BRI; if (d >= M_BRI && d < M_ECHO) bri_[d - M_BRI] = 1; mlife |= d >= M_LIFE; } }
}
static void drive_off(void) { Z.amt = 1; for (int l = 0; l < 4; l++) for (int k = 0; k < NW; k++) Z.w[l][k] = Z0[k]; drive_mark(); }
static void drive_clear(void) { ZERO(RG); ZERO(LN_); ZERO(TP); for (int b = 0; b < 4; b++) DLV[b] = 1; for (int l = 0; l < 4; l++) LN_[l].last = -1; mdeg = mwas = mmove = sung_ = own_ = 0; tlast = -9; thist = 0; drive_mark(); }
static void dset(int i, float v)
{
	static const float HI[NW] = {15, 6, 15, 3, 3, NM_ - 1, 1, 3, 4, NM_ - 1, 1, 3, 4, 1, 4, 9, 5, 2, 3, 2, 1, 1}, LO[NW] = {0, 0, 0, 0, 0, 0, -1, 0, 0.02f, 0, -1, 0, 0.02f, 0, 0, 0, 0, 0, 1, -2, 0, 0};
	if (!i) { Z.amt = cl(v, 0, 1.5f); for (int l = 0; l < 4; l++) for (int j = 0; j < 2; j++) RG[l][j].amt = Z.w[l][W_A1 + 4 * j] * Z.amt; return; } const int l = (i - 1) / NW, k = (i - 1) % NW; v = cl(v, LO[k], HI[k]); if (!(k == W_A1 || k == W_A2 || k == W_D1 || k == W_D2 || k == W_LEV || k == W_LEN)) v = (float)(int)(v + (v < 0 ? -0.5f : 0.5f));
	const float was = Z.w[l][k]; Z.w[l][k] = v; if (was != v && (k == W_T1 || k == W_T2 || k == W_SRC || k == W_SEND || k == W_WHO)) drive_mark(); if (k == W_ARP || k == W_RANGE || k == W_ASRC) { LN_[l].astep = 0; LN_[l].adir = 1; } if (k == W_A1 || k == W_A2) RG[l][k == W_A2].amt = v * Z.amt;
}
static float dget(int i) { return i ? Z.w[(i - 1) / NW][(i - 1) % NW] : Z.amt; }
