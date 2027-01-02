/* SPDX-License-Identifier: MIT
 * More rhythm makers. */
/* a rungler's rhythm: a shift register, and whatever bits come out strike the drums */
static struct { u32 r; float a, b; } rr;
static void rr_on(void) { rr.r = hs(var[RHY], 5, 9) | 3; rr.a = rr.b = 0; }
static void rr_run(const float *p)
{
	static const float RT2[7] = {0.31f, 0.44f, 0.57f, 0.63f, 0.71f, 0.83f, 0.94f};
	if (!newstep) return; const int L = 4 + (int)(p[1] * 12.4f); rr.b += RT2[var[RHY]]; if (rr.b >= 1) rr.b -= 1;
	const int old = rr.r >> (L - 1) & 1, bit = rf() < p[0] * p[0] ? (rr.b > 0.5f) ^ old : old; rr.r = (rr.r << 1 | bit) & 0xFFFFu;
	const int d = rr.r & 7, s = stepn & 3; const float dens = p[2]; const float thr = 7.4f - 6.6f * dens;
	if (d > thr - (s == 0 ? 1.2f : 0)) { const int lane = d >= 6 ? 0 : d >= 4 ? 1 : 2; hit(lane, cl(0.35f + 0.085f * d + (s == 0 ? 0.12f : -0.08f), 0.2f, 0.95f), d + (rr.r >> 3 & 3)); }
	if (p[3] > 0.03f && (rr.r >> 4 & 7) < p[3] * 5 && d <= thr) hit(2, 0.18f + 0.03f * (rr.r >> 4 & 7), rr.r >> 4 & 7);
	if ((rr.r & 0xFF) == 0xFF || (rr.r & 0x3F) == 0 || (stepn & 127) == 0) hit(3, 0.7f, 0);
}
/* the owner's own drums at 102, five bars of them (used with their leave). Dealt up: the sounds change places, then the bars run last to
 * first. Dealt down: they thin out */
#define TN_(l) ((l) < 3 ? ((l) + tn) % 3 : (l))
static void od_run(const float *p)
{
	static const unsigned char KI[] = {2, 5, 11, 13, 19, 21, 26, 29, 34, 37, 43, 45, 50, 53, 58, 61, 66, 71, 75, 77}, SN[] = {1, 9, 16, 25, 33, 41, 49, 57, 64, 72}, HH[] = {0, 1, 3, 4, 5, 7, 8, 9, 11, 12, 13, 15, 16, 17, 23, 24, 25, 27, 28, 30, 31, 32, 35, 36, 37, 39, 40, 41, 44, 46, 48, 49, 51, 52, 53, 55, 56, 57, 59, 61, 62, 66, 67, 68, 69, 71, 72, 73, 75, 76, 77, 79}, OH[] = {19, 65, 68}, TM[][2] = {{18, 0}, {43, 0}, {61, 0}, {67, 0}, {47, 1}, {63, 1}, {68, 1}, {74, 1}, {45, 2}, {62, 2}, {66, 2}, {65, 3}};
	static int out; if (!newstep) return; const int v = var[RHY] - 3, s = v == 3 ? (4 - stepn / 16 % 5) * 16 + (stepn & 15) : stepn % 80, tn = v == 1 || v == 2 ? v : 0;  if (s % 16 == 0) out = rf() < p[2] * 0.55f; const float late = (stepn & 1) ? p[3] * 0.40f * stepms : 0;
	if (out) { if (s % 16 == 0) hit(0, 0.6f, 0); return; }
	for (unsigned i = 0; i < sizeof KI; i++) if (KI[i] == s) later(late, TN_(0), i % 3 ? 0.72f : 0.88f, 0, -1);
	for (unsigned i = 0; i < sizeof SN; i++) if (SN[i] == s && v > -3) later(late, TN_(1), 0.82f, 5, -1);
	if (s == 60) later(late, 1, 0.45f, 6, -1);
	for (unsigned i = 0; i < sizeof HH; i++) if (HH[i] == s && v > -1 - (s % 4 == 0) && hf(s, 3, 3) < 0.05f + p[1]) later(late, TN_(2), s & 1 ? 0.34f : 0.52f, s % 5, -1);
	for (int i = 0; i < 3; i++) if (OH[i] == s) later(late, 3, 0.45f, 0, -1);
	for (int i = 0; i < 12; i++) if (TM[i][0] == s && hf(s, 8, 8) < p[0] * 1.02f) later(late, 1, 0.55f, 21 + TM[i][1], -1);
}
