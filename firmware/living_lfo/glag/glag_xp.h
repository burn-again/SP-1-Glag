/*
 * glag_xp.h: the outer album (audition), fourteen pieces past the edge of the others, 191 to 204.
 * Included once, by glag_engine.c, after glag_wm.h (GL_DEMO_PIECES only).
 *
 * Side A, the mind: Endless Stair (Shepard tones, Risset's glissando and accelerando, the tritone
 * paradox), Two Ears (Deutsch's octave and scale illusions, binaural beats, streaming, the missing
 * fundamental, the continuity illusion, Huggins pitch), Phase (two marimbas drifting apart a
 * sixteenth at a time), Glissandi (a sound mass: a unison spreading to a cluster, clouds of
 * pizzicato, ruled surfaces of glissandi), Closed Groove (musique concrete on the echo's tape: loops,
 * reversal, the tape stopped), Ferrite (a tape loop worn away pass by pass), Just Drone (harmonics in
 * just intonation, then tempered against themselves).
 * Side B, the body: Liquid (174 bpm), Break Mosaic (breakcore), No Memory (free improvisation),
 * Short Fuse (powerviolence), Pressure Room (power electronics), Scrap (harsh noise cut up), Wall
 * (harsh noise wall).
 *
 * Each piece keeps its own clock (seconds, the control tick's): its sections are timed, its notes and
 * hits placed by its own sequencer (the engine's step is skipped on every channel). What no voice
 * plays is a device: a channel on the Haze voice (stereo, its two sides hard left and right at the
 * centre pan) rendered here instead: the Shepard tones, the two-ear tones, the glissando mass, the
 * just drone, the noise, the throb, the voice. The effects are the engine's own, set from here: the
 * echo's read heads and its held loop (worn, for Ferrite), the reverb's odd tails, the distortion and
 * where it goes, the DJ filter, the slowdown.
 */

#define XP_N 14
#define XP_NS 24                  /* sections at most */
#define XP_NO 20                  /* a device's oscillators */
enum { XD_NONE, XD_SHEP, XD_EAR, XD_GLISS, XD_JI, XD_NOISE, XD_THROB, XD_VOX };

typedef struct {
	float g, gt, gk;              /* level now, its target, its glide a block */
	float p[16], pt[16], pk[16];  /* parameters, their targets and glides */
	uint32_t ph[XP_NO], inc[XP_NO], vp[XP_NO];
	float a[XP_NO], at[XP_NO], pa[XP_NO], q[XP_NO];
	float f0[XP_NO], f1[XP_NO], ft[XP_NO], fd[XP_NO];
	float s[24];
	uint32_t nz, ph2[6];
	int32_t oct, oct2;
	float clk, ak;
	uint8_t mode;
} xp_dev;
static xp_dev XD[GL_NCH];

/* ---- small things ---- */
static inline float xp_nz(uint32_t *s)
{
	uint32_t x = *s;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	*s = x;
	return (float)(int32_t)x * (1.0f / 2147483648.0f);
}
static inline float xp_sat(float x)
{
	x = x > 3.0f ? 3.0f : x < -3.0f ? -3.0f : x;
	return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
static inline float xp_floor(float x)
{
	const int i = (int)x;
	return (float)(i - (x < (float)i));
}
static inline uint32_t xp_u32(float x) { return (uint32_t)((x - xp_floor(x)) * 4294967040.0f); }   /* a turn's fraction as a phase */
static inline float xp_sin(float x) { return sin_u(xp_u32(x)); }                                   /* sin(2 pi x) */
static inline float xp_hann(float x) { return x <= 0.0f || x >= 1.0f ? 0.0f : 0.5f - 0.5f * sin_u(xp_u32(x + 0.25f)); }
static float xp_tan(float hz)                    /* tan(pi f / fs): the TPT filters' g */
{
	float x = hz * (1.0f / VSR);
	x = x < 0.0005f ? 0.0005f : x > 0.45f ? 0.45f : x;
	const uint32_t u = (uint32_t)(x * 0.5f * 4294967040.0f);
	return sin_u(u) / sin_u(u + 0x40000000u);
}
static float xp_gauss(void) { return (rnd() + rnd() + rnd() - 1.5f) * 2.0f; }   /* about one standard deviation */
static float xp_k(float t) { return t <= 0.0005f ? 1.0f : 1.0f - dcoef(t, (float)VSUB / VSR); }   /* t: to within 60 dB */
static void xp_p(int ch, int k, float v, float t)
{
	xp_dev *d = &XD[ch];
	d->pt[k] = v;
	d->pk[k] = xp_k(t);
	if (t <= 0.0f)
		d->p[k] = v;
}
static void xp_lv(int ch, float v, float t)
{
	XD[ch].gt = v;
	XD[ch].gk = xp_k(t);
	if (t <= 0.0f)
		XD[ch].g = v;
}
static void xp_glide(xp_dev *d)
{
	for (int k = 0; k < 16; k++)
		d->p[k] += (d->pt[k] - d->p[k]) * d->pk[k];
}
/* the TPT state-variable filter: g = tan(pi f/fs), R the damping (1/2Q), h = 1/(1 + 2Rg + g^2) */
#define XP_SVF(x, s1, s2, g, R, h, hp, bp, lp)                    \
	{                                                             \
		hp = ((x) - (2.0f * (R) + (g)) * s1 - s2) * (h);          \
		bp = (g) * hp + s1;                                       \
		s1 = (g) * hp + bp;                                       \
		lp = (g) * bp + s2;                                       \
		s2 = (g) * bp + lp;                                       \
	}

/* ================================================================ the devices */

/* ---- the Shepard tones: nine octaves of one pitch class under a raised cosine, 20 Hz to 10 kHz;
 * and Risset's rhythm, five layers of one beat an octave of tempo apart, the same way ---- */
#define SH_POS 0                  /* the pitch, octaves (its fraction the pitch class) */
#define SH_RATE 1                 /* octaves a second */
#define SH_BQ 2                   /* the beat's tempo, octaves */
#define SH_BRATE 3
#define SH_BLV 4                  /* the beat's level */
#define SH_BASE 5                 /* its slowest layer, Hz */
static int xr_shep(xp_dev *d, float *A, float *B)
{
	const float bs = (float)VSUB / VSR;
	d->p[SH_POS] += d->p[SH_RATE] * bs;
	d->pt[SH_POS] = d->p[SH_POS];
	d->p[SH_BQ] += d->p[SH_BRATE] * bs;
	d->pt[SH_BQ] = d->p[SH_BQ];
	xp_glide(d);
	const int32_t o = (int32_t)xp_floor(d->p[SH_POS]);
	while (d->oct < o) {                         /* an octave up: each tone takes the next one down's place */
		for (int k = 8; k > 0; k--) {
			d->ph[k] = d->ph[k - 1];
			d->a[k] = d->a[k - 1];
		}
		d->ph[0] = 0;
		d->a[0] = 0.0f;
		d->oct++;
	}
	while (d->oct > o) {
		for (int k = 0; k < 8; k++) {
			d->ph[k] = d->ph[k + 1];
			d->a[k] = d->a[k + 1];
		}
		d->ph[8] = 0;
		d->a[8] = 0.0f;
		d->oct--;
	}
	const float fr = d->p[SH_POS] - (float)o;
	const float g0 = d->g;
	d->g += (d->gt - d->g) * d->gk;
	const float g1 = d->g;
	int any = 0;
	if (g0 > 1e-5f || g1 > 1e-5f) {
		float an[9], da[9];
		uint32_t in[9], ph[9];
		for (int k = 0; k < 9; k++) {
			const float t = xp_hann(((float)k + fr) * (1.0f / 9.0f)) * 0.1f;
			an[k] = d->a[k] * g0;
			da[k] = (t * g1 - an[k]) * (1.0f / VSUB);
			d->a[k] = t;
			in[k] = hz_inc(20.0f * fexp2((float)k + fr));
			ph[k] = d->ph[k];
		}
		for (uint32_t i = 0; i < VSUB; i++) {
			float s = 0.0f;
			for (int k = 0; k < 9; k++) {
				s += an[k] * sin_u(ph[k]);
				ph[k] += in[k];
				an[k] += da[k];
			}
			if (d->mode != 2)
				A[i] += s;
			if (d->mode != 1)
				B[i] += s;
		}
		for (int k = 0; k < 9; k++)
			d->ph[k] = ph[k];
		any = 1;
	}
	if (d->p[SH_BLV] > 1e-4f || d->s[1] > 1e-4f || d->s[0] > 1e-4f) {
		const int32_t qo = (int32_t)xp_floor(d->p[SH_BQ]);
		while (d->oct2 < qo) {                   /* a tempo octave up: the layers move down one (the beat's phase halved) */
			d->ph2[0] >>= 1;
			d->oct2++;
		}
		while (d->oct2 > qo) {
			d->ph2[0] <<= 1;
			d->oct2--;
		}
		const float fq = d->p[SH_BQ] - (float)qo;
		float w[5];
		for (int j = 0; j < 5; j++)
			w[j] = xp_hann(((float)j + fq) * 0.2f) * d->p[SH_BLV];
		const uint32_t bi = hz_inc(d->p[SH_BASE] * fexp2(fq)), c0 = hz_inc(150.0f);
		const float c1 = (float)hz_inc(500.0f), ke = d->s[3], kn = d->s[4];
		uint32_t P0 = d->ph2[0], cp = d->ph2[1];
		float e = d->s[0], et = d->s[1], en = d->s[2];
		for (uint32_t i = 0; i < VSUB; i++) {
			const uint32_t old = P0;
			P0 += bi;
			for (int j = 0; j < 5; j++)
				if ((P0 << j) < (old << j)) {
					et += w[j];
					en += w[j];
				}
			e += (et - e) * 0.3f;
			et *= ke;
			en *= kn;
			const float y = (e * sin_u(cp) + en * xp_nz(&d->nz) * 0.4f) * 0.3f;
			cp += c0 + (uint32_t)(en * c1);
			A[i] += y;
			B[i] += y;
		}
		d->ph2[0] = P0;
		d->ph2[1] = cp;
		d->s[0] = e;
		d->s[1] = et;
		d->s[2] = en;
		any = 1;
	}
	return any;
}

/* ---- the two-ear tones: six tones, each to one ear or both, with short ramps; a noise to both
 * (its band around Huggins' frequency turned over in the right ear); two steady tones, one an ear,
 * for the binaural beat ---- */
#define EA_NL 0                   /* the noise: level, left, right, Huggins' frequency (0 none) */
#define EA_NLL 1
#define EA_NLR 2
#define EA_HUG 3
#define EA_BL 4                   /* the binaural pair: level, left Hz, right Hz */
#define EA_BLF 5
#define EA_BRF 6
static void xe_tone(int k, float hz, float side, float lv, float hold, int harm, float ramp)
{
	xp_dev *d = &XD[0];
	d->inc[k] = hz_inc(hz);
	d->at[k] = lv;
	d->pa[k] = side;
	d->f0[k] = hold;
	d->f1[k] = (float)harm;
	d->fd[k] = 1.0f / (ramp * VSR);
}
static int xr_ear(xp_dev *d, float *A, float *B)
{
	const float bs = (float)VSUB / VSR;
	int any = 0;
	xp_glide(d);
	for (int k = 0; k < 6; k++) {
		const float a0 = d->a[k], tg = d->f0[k] > 0.0f ? d->at[k] : 0.0f;
		d->f0[k] -= bs;
		if (a0 <= 0.0f && tg <= 0.0f)
			continue;
		const float st = (d->at[k] > 0.05f ? d->at[k] : 0.05f) * d->fd[k] * (float)VSUB;
		float a1 = a0 < tg ? (a0 + st > tg ? tg : a0 + st) : (a0 - st < tg ? tg : a0 - st);
		if (a1 < 1e-6f)
			a1 = 0.0f;
		const float gl = clampf(2.0f * (1.0f - d->pa[k]), 0.0f, 1.0f), gr = clampf(2.0f * d->pa[k], 0.0f, 1.0f);
		const float da = (a1 - a0) * (1.0f / VSUB);
		const int harm = (int)d->f1[k];
		uint32_t p = d->ph[k];
		const uint32_t in = d->inc[k];
		float a = a0;
		for (uint32_t i = 0; i < VSUB; i++) {
			float v;
			if (harm == 1)               /* the missing fundamental: its 4th to 8th harmonics only */
				v = (sin_u(4u * p) + sin_u(5u * p) + sin_u(6u * p) + sin_u(7u * p) + sin_u(8u * p)) * 0.3f;
			else if (harm == 2)          /* a complex tone */
				v = (sin_u(p) + 0.5f * sin_u(2u * p) + 0.33f * sin_u(3u * p) + 0.25f * sin_u(4u * p)) * 0.55f;
			else
				v = sin_u(p);
			const float y = v * a;
			A[i] += y * gl;
			B[i] += y * gr;
			a += da;
			p += in;
		}
		d->ph[k] = p;
		d->a[k] = a1;
		any = 1;
	}
	if (d->p[EA_NL] > 1e-5f) {
		const float nl = d->p[EA_NL], ll = d->p[EA_NLL], lr = d->p[EA_NLR];
		const float hf = d->p[EA_HUG];
		const float R = 0.05f, g = xp_tan(hf > 20.0f ? hf : 20.0f), h = 1.0f / (1.0f + 2.0f * R * g + g * g);
		float s1 = d->s[0], s2 = d->s[1];
		for (uint32_t i = 0; i < VSUB; i++) {
			const float n = xp_nz(&d->nz) * nl;
			float hp, bp, lp;
			XP_SVF(n, s1, s2, g, R, h, hp, bp, lp)
			(void)hp;
			(void)lp;
			A[i] += n * ll;
			B[i] += (hf > 20.0f ? n - 4.0f * R * bp : n) * lr;   /* (the all-pass 1 - 2 BP: the band turned over) */
		}
		d->s[0] = s1;
		d->s[1] = s2;
		any = 1;
	}
	if (d->p[EA_BL] > 1e-5f) {
		const float bl = d->p[EA_BL] * 0.5f;
		const uint32_t il = hz_inc(d->p[EA_BLF]), ir = hz_inc(d->p[EA_BRF]);
		uint32_t pl = d->ph2[0], pr = d->ph2[1];
		for (uint32_t i = 0; i < VSUB; i++) {
			A[i] += sin_u(pl) * bl;
			B[i] += sin_u(pr) * bl;
			pl += il;
			pr += ir;
		}
		d->ph2[0] = pl;
		d->ph2[1] = pr;
		any = 1;
	}
	return any;
}

/* ---- the glissando mass: sixteen string-like tones, each gliding in a straight line from where it
 * is to where it is sent; a slow vibrato each; panned; one low-pass over them ---- */
#define GL_TONE 0
static float xg_now(const xp_dev *d, int k)
{
	float x = d->fd[k] > 0.0f ? (d->clk - d->ft[k]) / d->fd[k] : 1.0f;
	x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x;
	return d->f0[k] + (d->f1[k] - d->f0[k]) * x;
}
static void xg(int k, float to, float dur, float amp, float pan)
{
	xp_dev *d = &XD[0];
	d->f0[k] = xg_now(d, k);
	d->f1[k] = to;
	d->ft[k] = d->clk;
	d->fd[k] = dur > 0.01f ? dur : 0.01f;
	if (amp >= 0.0f)
		d->at[k] = amp;
	if (pan >= 0.0f)
		d->q[k] = clampf(pan, 0.0f, 1.0f);
}
#ifndef GL_NO_XP_RAM
static float XG_W[TBL];                /* (one turn of the tone: 1, 0.45, 0.22 of its first three harmonics) */
static uint8_t xg_wok;
#define XG_WV(q) XG_W[q]
#else
/* (GL_NO_XP_RAM: the tone summed at each read, three table reads for one, the same values) */
#define XG_WV(q) (SIN[q] + 0.45f * SIN[(2u * (q)) & (TBL - 1u)] + 0.22f * SIN[(3u * (q)) & (TBL - 1u)])
#endif
static int xr_gliss(xp_dev *d, float *A, float *B)
{
	const float bs = (float)VSUB / VSR;
#ifndef GL_NO_XP_RAM
	if (!xg_wok) {
		for (uint32_t j = 0; j < TBL; j++)
			XG_W[j] = SIN[j] + 0.45f * SIN[(2u * j) & (TBL - 1u)] + 0.22f * SIN[(3u * j) & (TBL - 1u)];
		xg_wok = 1;
	}
#endif
	d->clk += bs;
	xp_glide(d);
	const float g0 = d->g;
	d->g += (d->gt - d->g) * d->gk;
	if (g0 < 1e-5f && d->g < 1e-5f)
		return 0;
	/* at half the voices' rate (the top harmonic stays under 4 kHz), then drawn out between the points */
	float L[VSUB / 2], R[VSUB / 2];
	for (uint32_t i = 0; i < VSUB / 2; i++)
		L[i] = R[i] = 0.0f;
	int any = 0;
	for (int k = 0; k < 16; k++) {
		d->a[k] += (d->at[k] - d->a[k]) * d->ak;
		d->pa[k] += (d->q[k] - d->pa[k]) * 0.002f;
		if (d->a[k] < 1e-5f && d->at[k] < 1e-5f) {
			d->a[k] = 0.0f;
			continue;
		}
		d->vp[k] += hz_inc(4.3f + 0.37f * (float)k) * VSUB;
		const float note = xg_now(d, k) + 0.1f * sin_u(d->vp[k]);
		const uint32_t in = 2u * hz_inc(mtof(note));
		const float a = d->a[k] * 0.07f, al = a * (1.0f - d->pa[k]), ar = a * d->pa[k];
		uint32_t p = d->ph[k];
		for (uint32_t i = 0; i < VSUB / 2; i++) {
			const float v = XG_WV(p >> TBL_SHIFT);
			L[i] += v * al;
			R[i] += v * ar;
			p += in;
		}
		d->ph[k] = p;
		any = 1;
	}
	if (!any)
		return 0;
	const float c = d->p[GL_TONE] > 0.02f ? d->p[GL_TONE] : 0.02f, g1 = d->g, dg = (g1 - g0) * (1.0f / VSUB);
	float yl = d->s[0], yr = d->s[1], gg = g0, pl = d->s[2], pr = d->s[3];
	for (uint32_t i = 0; i < VSUB; i++) {
		const uint32_t j = i >> 1;
		const float xl = i & 1u ? L[j] : 0.5f * (pl + L[j]), xr = i & 1u ? R[j] : 0.5f * (pr + R[j]);
		if (i & 1u)
			pl = L[j], pr = R[j];
		yl += c * (xl - yl);
		yr += c * (xr - yr);
		A[i] += yl * gg;
		B[i] += yr * gg;
		gg += dg;
	}
	d->s[0] = yl;
	d->s[1] = yr;
	d->s[2] = pl;
	d->s[3] = pr;
	return 1;
}

/* ---- the just drone: twenty partials of one fundamental (their ratios in f0: harmonics, or the
 * tempered copies), each fading to its level in its own time, each wandering across ---- */
#define JI_F 0
static void xj(int k, float amp, float t)
{
	XD[0].at[k] = amp;
	XD[0].fd[k] = xp_k(t);
}
static int xr_ji(xp_dev *d, float *A, float *B)
{
	xp_glide(d);
	const float g0 = d->g;
	d->g += (d->gt - d->g) * d->gk;
	if (g0 < 1e-5f && d->g < 1e-5f)
		return 0;
	const float F = d->p[JI_F];
	int any = 0;
	for (int k = 0; k < XP_NO; k++) {
		d->a[k] += (d->at[k] - d->a[k]) * d->fd[k];
		d->pa[k] += (d->q[k] - d->pa[k]) * 0.0003f;
		if (d->a[k] < 1e-5f && d->at[k] < 1e-5f) {
			d->a[k] = 0.0f;
			continue;
		}
		const uint32_t in = hz_inc(F * d->f0[k]);
		const float a = d->a[k] * d->g * 0.07f, al = a * (1.0f - 0.8f * d->pa[k]), ar = a * (0.2f + 0.8f * d->pa[k]);
		uint32_t p = d->ph[k];
		for (uint32_t i = 0; i < VSUB; i++) {
			const float v = sin_u(p);
			A[i] += v * al;
			B[i] += v * ar;
			p += in;
		}
		d->ph[k] = p;
		any = 1;
	}
	return any;
}

/* ---- the noise: white, brown, crackle, a ring-modulated screech, a chaotic feedback oscillator;
 * a resonant filter (it screams near the top of its resonance); drive; sample-and-hold and bits; a
 * stutter gate. Two sides of their own noise ---- */
#define N_WH 0
#define N_BR 1
#define N_CD 2                    /* crackles a second */
#define N_CL 3
#define N_MT 4                    /* the screech: level, its two frequencies */
#define N_M1 5
#define N_M2 6
#define N_CH 7                    /* the chaos: level, Hz, its feedback */
#define N_CF 8
#define N_FB 9
#define N_FC 10                   /* the filter: cutoff, resonance (0..1); mode: 0 low, 1 band, 2 high, 3 none */
#define N_RS 11
#define N_DR 12                   /* drive */
#define N_CR 13                   /* samples held */
#define N_BT 14                   /* bits (0 all) */
#define N_GR 15                   /* the stutter, Hz (0 none) */
static int xr_noise(xp_dev *d, float *A, float *B)
{
	xp_glide(d);
	const float g0 = d->g;
	d->g += (d->gt - d->g) * d->gk;
	if (g0 < 1e-5f && d->g < 1e-5f)
		return 0;
	const float wh = d->p[N_WH], br = d->p[N_BR] * 3.0f, cl = d->p[N_CL], mt = d->p[N_MT], chl = d->p[N_CH];
	const float cdp = d->p[N_CD] * (1.0f / VSR), fb = d->p[N_FB] * 7.0e8f;
	const float R = 1.0f - 0.995f * clampf(d->p[N_RS], 0.0f, 1.0f), g = xp_tan(d->p[N_FC]), h = 1.0f / (1.0f + 2.0f * R * g + g * g);
	const float dr = d->p[N_DR] > 0.1f ? d->p[N_DR] : 0.1f, mk = 1.0f / (1.0f + 0.25f * dr);
	const int hold = (int)(d->p[N_CR] + 0.5f), mode = d->mode;
	const float q = d->p[N_BT] >= 1.0f ? fexp2(-d->p[N_BT]) : 0.0f, iq = q > 0.0f ? 1.0f / q : 0.0f;
	const uint32_t m1 = hz_inc(d->p[N_M1]), m2 = hz_inc(d->p[N_M2]), cfi = hz_inc(d->p[N_CF]), gri = hz_inc(d->p[N_GR]);
	const int gate = d->p[N_GR] > 0.5f;
	float l1 = d->s[0], l2 = d->s[1], r1 = d->s[2], r2 = d->s[3], bl = d->s[4], brr = d->s[5];
	float hl = d->s[6], hr = d->s[7], cy = d->s[9], gs = d->s[11];
	int cnt = (int)d->s[8];
	uint32_t pm1 = d->ph[0], pm2 = d->ph[1], pc = d->ph[2], pg = d->ph[3];
	const float dg = (d->g - g0) * (1.0f / VSUB);
	float gg = g0;
	for (uint32_t i = 0; i < VSUB; i++) {
		const float wl = xp_nz(&d->nz), wr = xp_nz(&d->nz);
		bl = bl * 0.996f + 0.04f * wl;
		brr = brr * 0.996f + 0.04f * wr;
		float xl = wh * wl + br * bl, xr = wh * wr + br * brr;
		if (cdp > 0.0f) {
			const float u = xp_nz(&d->nz);
			if (u * u < cdp)
				xl += cl * (u > 0.0f ? 1.0f : -1.0f) * (0.4f + 0.6f * (u * u / cdp));
			const float v = xp_nz(&d->nz);
			if (v * v < cdp)
				xr += cl * (v > 0.0f ? 1.0f : -1.0f) * (0.4f + 0.6f * (v * v / cdp));
		}
		if (mt > 0.0f) {
			const float m = sin_u(pm1) * sin_u(pm2) * mt;
			xl += m;
			xr += m;
			pm1 += m1;
			pm2 += m2;
		}
		if (chl > 0.0f) {
			cy = sin_u(pc + (uint32_t)(int32_t)(fb * cy));
			pc += cfi;
			xl += cy * chl;
			xr += cy * chl;
		}
		if (mode < 3) {
			float hp, bp, lp;
			XP_SVF(xl, l1, l2, g, R, h, hp, bp, lp)
			xl = mode == 0 ? lp : mode == 1 ? bp * 2.0f * R * 2.0f : hp;
			l1 = clampf(l1, -6.0f, 6.0f);
			XP_SVF(xr, r1, r2, g, R, h, hp, bp, lp)
			xr = mode == 0 ? lp : mode == 1 ? bp * 2.0f * R * 2.0f : hp;
			r1 = clampf(r1, -6.0f, 6.0f);
		}
		xl = xp_sat(xl * dr) * mk * (1.0f + 0.2f * dr) * 0.8f;
		xr = xp_sat(xr * dr) * mk * (1.0f + 0.2f * dr) * 0.8f;
		if (hold > 1) {
			if (++cnt >= hold) {
				cnt = 0;
				hl = xl;
				hr = xr;
			}
			xl = hl;
			xr = hr;
		}
		if (q > 0.0f) {
			xl = (float)(int)(xl * iq) * q;
			xr = (float)(int)(xr * iq) * q;
		}
		if (gate) {
			pg += gri;
			gs += ((pg < 0x80000000u ? 1.0f : 0.0f) - gs) * 0.06f;
		} else
			gs += (1.0f - gs) * 0.06f;
		A[i] += xl * gg * gs;
		B[i] += xr * gg * gs;
		gg += dg;
	}
	d->s[0] = l1; d->s[1] = l2; d->s[2] = r1; d->s[3] = r2; d->s[4] = bl; d->s[5] = brr;
	d->s[6] = hl; d->s[7] = hr; d->s[8] = (float)cnt; d->s[9] = cy; d->s[11] = gs;
	d->ph[0] = pm1; d->ph[1] = pm2; d->ph[2] = pc; d->ph[3] = pg;
	return 1;
}

/* ---- the throb: two saws a little apart under the sub, driven, chopped by a slow square, through a
 * low-pass; and a feedback squeal (a sine clipped soft), its two sides a beat apart ---- */
#define T_F 0
#define T_DT 1                    /* the second saw's ratio */
#define T_DR 2
#define T_RT 3                    /* the throb: Hz, depth */
#define T_DP 4
#define T_FC 5
#define T_SQ 6                    /* the squeal: level, Hz */
#define T_SF 7
#define T_SUB 8
static int xr_throb(xp_dev *d, float *A, float *B)
{
	xp_glide(d);
	const float g0 = d->g;
	d->g += (d->gt - d->g) * d->gk;
	if (g0 < 1e-5f && d->g < 1e-5f)
		return 0;
	const uint32_t i1 = hz_inc(d->p[T_F]), i2 = hz_inc(d->p[T_F] * d->p[T_DT]), il = hz_inc(d->p[T_RT]);
	const uint32_t sl = hz_inc(d->p[T_SF]), sr = hz_inc(d->p[T_SF] * 1.004f);
	const float dr = d->p[T_DR], dp = d->p[T_DP], sq = d->p[T_SQ] * 0.5f, sub = d->p[T_SUB];
	const float c = 1.0f - fexp2(-6.2832f * 1.4427f * d->p[T_FC] * (1.0f / VSR)), mk = 0.9f / (1.0f + 0.15f * dr);
	uint32_t p1 = d->ph[0], p2 = d->ph[1], pl = d->ph[2], q1 = d->ph[3], q2 = d->ph[4];
	float a1 = d->s[0], a2 = d->s[1];
	const float dg = (d->g - g0) * (1.0f / VSUB);
	float gg = g0;
	for (uint32_t i = 0; i < VSUB; i++) {
		float x = ((float)(int32_t)p1 + (float)(int32_t)p2) * (0.5f / 2147483648.0f);
		x = xp_sat(x * dr) * mk;
		const float m = 1.0f - dp * (0.5f - 0.5f * xp_sat(3.0f * sin_u(pl)));
		x *= m;
		a1 += c * (x - a1);
		a2 += c * (a1 - a2);
		const float y = a2 * sub;
		float zl = 0.0f, zr = 0.0f;
		if (sq > 0.0f) {
			zl = xp_sat(2.5f * sin_u(q1)) * sq;
			zr = xp_sat(2.5f * sin_u(q2)) * sq;
			q1 += sl;
			q2 += sr;
		}
		A[i] += (y + zl) * gg;
		B[i] += (y + zr) * gg;
		gg += dg;
		p1 += i1;
		p2 += i2;
		pl += il;
	}
	d->ph[0] = p1; d->ph[1] = p2; d->ph[2] = pl; d->ph[3] = q1; d->ph[4] = q2;
	d->s[0] = a1; d->s[1] = a2;
	return 1;
}

/* ---- the voice: a saw at the pitch (wavering) and a breath of noise, through three formants of a
 * vowel (a e i o u, slid between), driven; a growl (the pitch's subharmonic); a squeal ---- */
#define V_F0 0
#define V_NZ 1
#define V_VW 2
#define V_DR 3
#define V_FS 4                    /* the formants' shift (a scream's higher) */
#define V_GR 5
#define V_SQ 6
#define V_SF 7
static const float XV_F[5][3] = {{800, 1150, 2900}, {480, 1700, 2500}, {300, 2200, 3000}, {450, 800, 2830}, {325, 700, 2530}};
static int xr_vox(xp_dev *d, float *A, float *B)
{
	xp_glide(d);
	const float g0 = d->g;
	d->g += (d->gt - d->g) * d->gk;
	if (g0 < 1e-5f && d->g < 1e-5f && d->p[V_SQ] < 1e-4f)
		return 0;
	const float vw = clampf(d->p[V_VW], 0.0f, 3.999f);
	const int v0 = (int)vw;
	const float vf = vw - (float)v0, fs = d->p[V_FS];
	float g[3], h[3];
	static const float RR[3] = {0.08f, 0.06f, 0.05f}, WW[3] = {1.0f, 0.7f, 0.35f};
	for (int k = 0; k < 3; k++) {
		const float f = (XV_F[v0][k] + (XV_F[v0 + 1][k] - XV_F[v0][k]) * vf) * fs;
		g[k] = xp_tan(f);
		h[k] = 1.0f / (1.0f + 2.0f * RR[k] * g[k] + g[k] * g[k]);
	}
	d->s[9] += 0.05f * (xp_nz(&d->nz) - d->s[9]);       /* the pitch's waver */
	const float f0 = d->p[V_F0] * (1.0f + 0.05f * d->s[9]);
	const uint32_t in = hz_inc(f0), ig = in >> 1, isq = hz_inc(d->p[V_SF]);
	const float nz = d->p[V_NZ], dr = d->p[V_DR], gr = d->p[V_GR], sq = d->p[V_SQ] * 0.45f, mk = 1.2f / (1.0f + 0.3f * dr);
	uint32_t p = d->ph[0], pg = d->ph[1], ps = d->ph[2];
	float *S = d->s;
	const float dg = (d->g - g0) * (1.0f / VSUB);
	float gg = g0;
	for (uint32_t i = 0; i < VSUB; i++) {
		const float src = (float)(int32_t)p * (1.0f / 2147483648.0f) * (1.0f - nz) + xp_nz(&d->nz) * nz * 1.6f;
		float y = 0.0f;
		for (int k = 0; k < 3; k++) {
			float hp, bp, lp;
			XP_SVF(src, S[2 * k], S[2 * k + 1], g[k], RR[k], h[k], hp, bp, lp)
			(void)hp;
			(void)lp;
			y += bp * 2.0f * RR[k] * WW[k];
		}
		if (gr > 0.0f)
			y *= 1.0f - gr * (0.5f + 0.5f * sin_u(pg));
		y = xp_sat(y * dr * 2.0f) * mk * gg;
		if (sq > 0.0f) {
			y += xp_sat(2.0f * sin_u(ps)) * sq;
			ps += isq;
		}
		A[i] += y;
		B[i] += y;
		gg += dg;
		p += in;
		pg += ig;
	}
	d->ph[0] = p;
	d->ph[1] = pg;
	d->ph[2] = ps;
	return 1;
}

static int xp_render(int ch, float *A, float *B)
{
	xp_dev *d = &XD[ch];
	switch (xp_dv[ch]) {
	case XD_SHEP: return xr_shep(d, A, B);
	case XD_EAR: return xr_ear(d, A, B);
	case XD_GLISS: return xr_gliss(d, A, B);
	case XD_JI: return xr_ji(d, A, B);
	case XD_NOISE: return xr_noise(d, A, B);
	case XD_THROB: return xr_throb(d, A, B);
	case XD_VOX: return xr_vox(d, A, B);
	default: return 0;
	}
}

/* ================================================================ the sequencer's tools */

static float xp_u, xp_t, xp_ot;               /* seconds into the section, the piece; since it ended */
static uint8_t xp_s, xp_ns, xp_new, xp_done, xp_over, xp_kc = 255, xp_rvfx;
static float xp_dur[XP_NS];
typedef struct { float t, vel, gate; int8_t note; uint8_t ch, how; } xp_ev;
static xp_ev xp_q[48];
static void xp_secs(const float *d, int n)
{
	xp_ns = (uint8_t)(n < XP_NS ? n : XP_NS);
	for (int k = 0; k < xp_ns; k++)
		xp_dur[k] = d[k];
}
/* a note on a channel, t seconds from now (to the control tick: within 2 ms) */
static void xp_n(int ch, int note, float vel, float gate, int how, float t)
{
	if (note < 0 || note > 127)
		return;
	if (t <= 0.001f) {
		wm_note(&CH[ch], ch, note, clampf(vel, 0.03f, 1.0f), gate, how);
		return;
	}
	for (int i = 0; i < 48; i++)
		if (xp_q[i].t <= 0.0f) {
			xp_q[i].t = t;
			xp_q[i].vel = vel;
			xp_q[i].gate = gate;
			xp_q[i].note = (int8_t)note;
			xp_q[i].ch = (uint8_t)ch;
			xp_q[i].how = (uint8_t)how;
			return;
		}
}
/* a drum hit t seconds from now (to the sample block) */
static void xp_h(int lane, float vel, float t)
{
	if (xp_kc < GL_NCH)
		kit_later(&CH[xp_kc], xp_kc, lane, clampf(vel, 0.03f, 0.98f), t > 0.0f ? t : 0.0f);
}
#define XP_AT(x) (xp_u >= (x) && xp_u - dt < (x))           /* the moment x of this section passes this tick */
/* a clock of fixed steps: the steps due this tick (k, and its offset in seconds) */
typedef struct { float nx, sd; uint32_t k; } xp_clk;
static void xp_run(xp_clk *C, float dt, void (*f)(uint32_t k, float off))
{
	const float sp = speed > 0.05f ? speed : 0.05f;
	while (C->nx < dt) {
		const float off = C->nx > 0.0f ? C->nx / sp : 0.0f;
		f(C->k++, off);
		C->nx += C->sd;
	}
	C->nx -= dt;
}
static void xp_tape(float len_s, float fb, float mix)
{
	tp.len_want = clampf(len_s, 0.05f, 3.9f) * TAPE_SR;
	tp.fb = fb;
	tp.mix = mix;
}

/* ---- the echo's held loop worn each pass (Ferrite): its flakes (cells of the loop, hashed, those
 * under the wear losing a little each pass in a sine bump, their edges kept), a low-pass each pass,
 * a little lost each pass ---- */
static float xp_wd, xp_wdk = 0.1f, xp_wlc = 1.0f, xp_wg = 1.0f, xw_lp;
static uint32_t xp_wl = 31200u;
static float xp_wear_f(float y, uint32_t w)
{
	xw_lp += xp_wlc * (y - xw_lp);
	y = xw_lp;
	const uint32_t pos = w % xp_wl;
	for (int sc = 0; sc < 2; sc++) {
		const uint32_t N = sc ? 2000u : 160u;
		const uint32_t cell = pos / N, in = pos - cell * N;
		uint32_t hh = (cell + (uint32_t)sc * 7919u) * 2654435761u;
		hh ^= hh >> 15;
		hh *= 2246822519u;
		hh ^= hh >> 13;
		const float hv = (float)(hh >> 8) * (1.0f / 16777216.0f);
		if (hv < xp_wd * (sc ? 0.6f : 1.0f)) {
			const float b = sin_u((uint32_t)((float)in * (2147483648.0f / (float)N)));
			y *= 1.0f - xp_wdk * (sc ? 0.4f : 1.0f) * b * b;
		}
	}
	return y * xp_wg;
}

/* every effect the album sets, put back as it was */
static void xp_fx_clear(void)
{
	pf.head = pf.hold_echo = pf.hold_verb = 0;
	gl_dist(0, 0, 0);
	if (xp_rvfx) {
		gl_rv_fx(0);
		xp_rvfx = 0;
	}
	cmd_slow = 0;
	filt_tgt = 0.5f;
	xp_wear = 0;
	for (int c = 0; c < GL_NCH; c++) {
		cp2_g[c] = cp2_gt[c] = 1.0f;
		wm_fz[c] = 0.0f;
	}
}
static void xp_rv(int mode)
{
	gl_rv_fx(mode);
	xp_rvfx = (uint8_t)(mode != 0);
}

/* ================================================================ side A */

/* ---------------- 1 Endless Stair ---------------- */
static const float S1[] = {28, 44, 26, 30, 30, 40, 30};
static int e1_k;
static void x1_init(void)
{
	xp_secs(S1, 7);
	e1_k = -1;
	for (int c = 0; c < 2; c++) {
		XD[c].s[3] = dcoef(0.09f, 1.0f / VSR);
		XD[c].s[4] = dcoef(0.02f, 1.0f / VSR);
		xp_p(c, SH_BASE, 0.75f, 0.0f);
	}
	cp2_g[2] = cp2_gt[2] = cp2_g[3] = cp2_gt[3] = 0.45f;   /* (the piano stair under the others' level) */
}
static void x1_tick(float dt)
{
	const float u = xp_u;
	(void)dt;
	switch (xp_s) {
	case 0: {                                 /* the Shepard scale: a semitone up every 0.42 s, for ever */
		const int k = (int)(u / 0.42f);
		const float ph = u - (float)k * 0.42f;
		if (k != e1_k) {
			e1_k = k;
			xp_p(0, SH_POS, (float)k / 12.0f, 0.0f);
		}
		xp_lv(0, ph < 0.34f && u < 27.5f ? 1.0f : 0.0f, ph < 0.34f ? 0.012f : 0.03f);
		break;
	}
	case 1:                                   /* the glissando: an octave each ten seconds, rising for ever */
		if (xp_new) {
			xp_p(0, SH_RATE, 0.1f, 0.0f);
			xp_lv(0, 1.0f, 2.5f);
		}
		if (u > 43.0f)
			xp_lv(0, 0.0f, 0.6f);
		break;
	case 2: {                                 /* the tritone paradox: half an octave apart, up or down? */
		static const uint8_t PC[11] = {0, 2, 4, 6, 8, 10, 1, 3, 5, 7, 9};
		if (xp_new)
			xp_p(0, SH_RATE, 0.0f, 0.0f);
		const float v = u - 0.6f;
		const int k = v < 0.0f ? -1 : (int)(v / 2.2f);
		if (k >= 0 && k < 11) {
			const float ph = v - (float)k * 2.2f;
			const int on = ph < 0.5f || (ph >= 0.62f && ph < 1.12f);
			if (ph < 0.5f)
				xp_p(0, SH_POS, (float)PC[k] / 12.0f, 0.0f);
			else if (ph >= 0.56f)
				xp_p(0, SH_POS, (float)PC[k] / 12.0f + 0.5f, 0.0f);
			xp_lv(0, on ? 0.9f : 0.0f, on ? 0.01f : 0.02f);
		} else
			xp_lv(0, 0.0f, 0.05f);
		break;
	}
	case 3: {                                 /* the piano's stair: a scale up, in every octave at once, under a bell */
		static const uint8_t SC[7] = {0, 2, 4, 5, 7, 9, 11};
		if (xp_new) {
			xp_p(0, SH_RATE, 0.1f, 0.0f);
			xp_lv(0, 0.28f, 4.0f);
			e1_k = -1;
		}
		const int k = (int)(u / 0.26f);
		if (k != e1_k && u < 28.0f) {
			e1_k = k;
			const int pc = SC[k % 7];
			for (int n = 24 + pc; n <= 108; n += 12) {
				const float v = 0.05f + 0.75f * xp_hann((float)(n - 24) / 84.0f);
				if (v > 0.18f)
					xp_n(n < 66 ? 2 : 3, n, v, 0.35f, 0, 0.0f);
			}
		}
		if (u > 28.5f)
			xp_lv(0, 0.0f, 1.0f);
		break;
	}
	case 4:                                   /* two stairs: up in the left ear, down in the right */
		if (xp_new) {
			XD[0].mode = 1;
			XD[1].mode = 2;
			xp_p(0, SH_RATE, 0.08f, 0.0f);
			xp_p(1, SH_POS, XD[0].p[SH_POS] + 0.5f, 0.0f);
			xp_p(1, SH_RATE, -0.08f, 0.0f);
			xp_lv(0, 0.9f, 3.0f);
			xp_lv(1, 0.9f, 3.0f);
		}
		if (u > 28.8f) {
			xp_lv(0, 0.0f, 1.0f);
			xp_lv(1, 0.0f, 1.0f);
		}
		break;
	case 5:                                   /* the eternal accelerando: the beat always speeding up */
		if (xp_new) {
			XD[0].mode = 0;
			xp_p(0, SH_RATE, 0.06f, 0.0f);
			xp_lv(0, 0.4f, 4.0f);
			xp_p(0, SH_BLV, 1.0f, 5.0f);
			xp_p(0, SH_BRATE, 0.07f, 0.0f);
		}
		break;
	case 6:                                   /* the endless room: the reverb's tail rising too */
		if (xp_new) {
			xp_rv(3);
			P.ch[0][CP_VERB] = 0.9f;
		}
		{                                     /* the stair and its beat thinning in a line, the room still rising */
			const float f = clampf(1.0f - (u - 4.0f) / 25.0f, 0.0f, 1.0f);
			xp_lv(0, 0.4f * f, 0.1f);
			xp_p(0, SH_BLV, f, 0.1f);
		}
		break;
	}
}

/* ---------------- 2 Two Ears ---------------- */
static const float S2[] = {24, 26, 30, 30, 26, 28, 27};
static int e2_k;
static float e2_nx;
static const uint8_t E2_TUNE[12] = {67, 69, 71, 74, 71, 69, 67, 64, 67, 69, 67, 62};
static const uint8_t E2_HUG[16] = {72, 74, 76, 79, 76, 74, 72, 67, 72, 74, 76, 79, 81, 79, 76, 72};
static void x2_init(void)
{
	xp_secs(S2, 7);
	e2_k = -1;
	xp_lv(0, 1.0f, 0.0f);
}
static void x2_tick(float dt)
{
	const float u = xp_u;
	xp_dev *d = &XD[0];
	if (xp_new)
		e2_k = -1;
	switch (xp_s) {
	case 0: {                                 /* the octave illusion: 400 and 800 Hz, each ear the other */
		const int k = (int)(u / 0.25f);
		if (k != e2_k && u < 23.5f) {
			e2_k = k;
			xe_tone(0, k & 1 ? 800.0f : 400.0f, 0.0f, 0.4f, 0.244f, 0, 0.004f);
			xe_tone(1, k & 1 ? 400.0f : 800.0f, 1.0f, 0.4f, 0.244f, 0, 0.004f);
		}
		break;
	}
	case 1: {                                 /* the scale illusion: up and down at once, each note to the other ear */
		static const uint8_t ASC[8] = {60, 62, 64, 65, 67, 69, 71, 72};
		const int k = (int)(u / 0.25f);
		if (k != e2_k && k < 96) {
			e2_k = k;
			const int i = k & 7;
			const float a = mtof((float)ASC[i]), b = mtof((float)ASC[7 - i]);
			xe_tone(0, k & 1 ? b : a, 0.0f, 0.36f, 0.225f, 2, 0.008f);
			xe_tone(1, k & 1 ? a : b, 1.0f, 0.36f, 0.225f, 2, 0.008f);
		}
		break;
	}
	case 2: {                                 /* binaural beats: 220 Hz left, a few more right */
		if (xp_new) {
			xp_p(0, EA_BLF, 220.0f, 0.0f);
			xp_p(0, EA_BRF, 223.0f, 0.0f);
			xp_p(0, EA_BL, 0.32f, 3.0f);
		}
		float df = u < 12.0f ? 3.0f + 5.0f * u / 12.0f : 8.0f - 6.5f * (u - 12.0f) / 15.0f;
		df = df < 1.5f ? 1.5f : df;
		xp_p(0, EA_BRF, 220.0f + df, 0.0f);
		if (u > 27.0f)
			xp_p(0, EA_BL, 0.0f, 2.5f);
		break;
	}
	case 3: {                                 /* streaming: A B A, the B rising away until it splits off */
		if (xp_new)
			e2_nx = 0.3f;
		e2_nx -= dt;
		if (e2_nx <= 0.0f && u < 29.0f) {
			const float x = clampf(u / 24.0f, 0.0f, 1.0f), ioi = 0.15f - 0.065f * x;
			const int pos = ++e2_k & 3;
			if (pos != 3) {
				const float hz = pos == 1 ? 500.0f * fexp2((1.0f + 10.0f * x) / 12.0f) : 500.0f;
				xe_tone(pos == 1 ? 1 : 0, hz, 0.5f, 0.32f, 0.55f * ioi, 0, 0.006f);
			}
			e2_nx += ioi;
		}
		break;
	}
	case 4: {                                 /* the missing fundamental: a tune in its 4th to 8th harmonics, then plain */
		const int p = (int)(u / 6.5f), j = (int)((u - (float)p * 6.5f) / 0.4f), k = p * 12 + j;
		if (p < 4 && j < 12 && k != e2_k) {
			e2_k = k;
			const float f = mtof((float)E2_TUNE[j] - 12.0f) * (p == 2 ? 0.5f : 1.0f);
			xe_tone(j & 1, f, 0.5f, p == 1 ? 0.45f : 0.38f, 0.36f, p == 1 ? 0 : p == 3 ? 2 : 1, 0.01f);
		}
		break;
	}
	case 5: {                                 /* continuity: a tone broken by gaps, then the gaps filled with noise */
		const float f = 900.0f * fexp2(0.6f * xp_sin(0.25f * u));
		const float cy = u - 0.5f * (float)(int)(u / 0.5f);
		const int on = cy < 0.3f && u < 27.8f, noisy = ((u >= 8.0f && u < 16.0f) || (u >= 22.0f && u < 27.8f)) && !on && cy > 0.302f;
		d->inc[0] = hz_inc(f);
		d->at[0] = 0.3f;
		d->pa[0] = 0.5f;
		d->f1[0] = 0.0f;
		d->fd[0] = 1.0f / (0.004f * VSR);
		d->f0[0] = on ? 0.01f : 0.0f;
		xp_p(0, EA_NL, noisy ? 0.5f : 0.0f, 0.003f);
		xp_p(0, EA_NLL, 1.0f, 0.0f);
		xp_p(0, EA_NLR, 1.0f, 0.0f);
		xp_p(0, EA_HUG, 0.0f, 0.0f);
		break;
	}
	case 6: {                                 /* Huggins pitch: a tune in noise, there only in headphones */
		if (xp_new) {
			xp_p(0, EA_NL, 0.26f, 1.0f);
			xp_p(0, EA_NLL, 1.0f, 0.0f);
			xp_p(0, EA_NLR, 1.0f, 0.0f);
		}
		if (u < 14.4f)
			xp_p(0, EA_HUG, mtof((float)E2_HUG[(int)(u / 0.45f) & 15]), 0.0f);
		else if (u < 16.4f)
			xp_p(0, EA_HUG, 0.0f, 0.0f);
		else if (u < 23.6f) {
			const int j = (int)((u - 16.4f) / 0.45f) & 15;
			xp_p(0, EA_HUG, mtof((float)E2_HUG[j]), 0.0f);
			if (j != e2_k) {
				e2_k = j;
				xe_tone(j & 1, mtof((float)E2_HUG[j]), 0.5f, 0.12f, 0.4f, 0, 0.01f);
			}
		} else {
			xp_p(0, EA_HUG, 0.0f, 0.0f);
			xp_p(0, EA_NL, 0.0f, 3.0f);
		}
		break;
	}
	}
}

/* ---------------- 3 Phase ---------------- */
static const uint8_t E3_PAT[12] = {65, 72, 67, 72, 70, 74, 67, 72, 77, 74, 70, 67};
#define E3_SD 0.105f
#define E3_DRIFT (72.0f * E3_SD * (1.0f - 1.0f / 72.0f))
static float e3_na, e3_nb;
static uint32_t e3_ka, e3_kb;
static uint8_t e3_bon, e3_lock, e3_aoff, e3_boff;
static void x3_init(void)
{
	float d[14];
	d[0] = 120.0f * E3_SD;
	for (int k = 1; k <= 12; k++)
		d[k] = E3_DRIFT + 60.0f * E3_SD;
	d[13] = 36.0f * E3_SD + 4.0f;
	xp_secs(d, 14);
	e3_na = 0.3f;
	e3_ka = e3_kb = 0;
	e3_bon = e3_lock = e3_aoff = e3_boff = 0;
}
static void e3_play(int ch, uint32_t k, float off)
{
	const int i = (int)(k % 12u);
	xp_n(ch, E3_PAT[i], 0.58f + (i == 0 ? 0.12f : 0.0f) + 0.07f * (rnd() - 0.5f), 0.15f, 0, off);
}
static void x3_tick(float dt)
{
	if (xp_s >= 1 && xp_s <= 12) {
		if (xp_new)
			e3_lock = 0;
		if (!e3_lock && xp_u >= E3_DRIFT) {      /* a sixteenth ahead: locked there (B on A's beat, exactly) */
			e3_lock = 1;
			e3_nb = e3_na;
			e3_kb = e3_ka + xp_s;
		}
	}
	if (xp_s == 13 && xp_new) {
		e3_nb = e3_na;                        /* (back in unison) */
		e3_kb = e3_ka;
	}
	if (xp_s == 13 && xp_u > 24.0f * E3_SD)
		e3_aoff = 1;
	if (xp_s == 13 && xp_u > 36.0f * E3_SD)
		e3_boff = 1;
	while (e3_na < dt) {
		if (!e3_aoff)
			e3_play(0, e3_ka, e3_na);
		e3_ka++;
		if (!e3_bon && xp_s == 0 && e3_ka == 48u) {
			e3_bon = 1;
			e3_nb = e3_na + E3_SD;
			e3_kb = 48u;
		}
		e3_na += E3_SD;
	}
	e3_na -= dt;
	if (e3_bon) {
		const float sd = xp_s >= 1 && xp_s <= 12 && !e3_lock ? E3_SD * (1.0f - 1.0f / 72.0f) : E3_SD;
		while (e3_nb < dt) {
			if (!e3_boff)
				e3_play(1, e3_kb, e3_nb);
			e3_kb++;
			e3_nb += sd;
		}
		e3_nb -= dt;
	}
}

/* ---------------- 4 Glissandi ---------------- */
static const float S4[] = {34, 40, 36, 32, 30};
static float e4_nt;
static void e4_pizz(float lam, float mu, float sg, float dt)
{
	if (rnd() < lam * dt) {
		const int n = (int)(mu + sg * xp_gauss() + 0.5f);
		xp_n(1 + (rnd() < 0.5f), n < 28 ? 28 : n > 96 ? 96 : n, 0.3f + 0.55f * rnd(), 0.3f, 0, rnd() * dt);
	}
}
static void x4_init(void)
{
	xp_secs(S4, 5);
	xp_dev *d = &XD[0];
	for (int k = 0; k < 16; k++) {
		d->f0[k] = d->f1[k] = 55.0f;
		d->fd[k] = 1.0f;
		d->pa[k] = d->q[k] = 0.5f;
		d->vp[k] = rnd32();
	}
	d->ak = xp_k(8.0f);
	xp_p(0, GL_TONE, 0.35f, 0.0f);
	xp_lv(0, 1.0f, 0.0f);
	e4_nt = 0.0f;
}
static void x4_tick(float dt)
{
	const float u = xp_u;
	xp_dev *d = &XD[0];
	switch (xp_s) {
	case 0:                                   /* one G, sixteen strings: spreading to a cluster */
		if (xp_new)
			for (int k = 0; k < 16; k++)
				d->at[k] = 1.0f;
		if (XP_AT(6.0f))
			for (int k = 0; k < 16; k++)
				xg(k, 55.0f + 6.0f * xp_gauss(), 14.0f + 12.0f * rnd(), 1.0f, 0.15f + 0.7f * rnd());
		break;
	case 1: {                                 /* clouds: pizzicato as rain, ever thicker, its centre climbing */
		if (xp_new) {
			for (int k = 0; k < 16; k++)
				d->at[k] = 0.32f;
			d->ak = xp_k(6.0f);
		}
		if (XP_AT(8.0f) || XP_AT(20.0f) || XP_AT(31.0f)) {
			const int k = rndi(16);
			xg(k, xg_now(d, k) + 3.0f * xp_gauss(), 8.0f, -1.0f, -1.0f);
		}
		const float x = u / 40.0f;
		e4_pizz(2.0f + 28.0f * x * x, u < 30.0f ? 52.0f + 32.0f * u / 30.0f : 84.0f - 2.5f * (u - 30.0f), 2.0f + 8.0f * x, dt);
		break;
	}
	case 2:                                   /* a ruled surface: straight lines crossing */
		if (xp_new) {
			d->ak = xp_k(4.0f);
			for (int k = 0; k < 16; k++)
				xg(k, 36.0f + 3.2f * (float)k, 3.0f, 0.9f, (float)k / 15.0f);
		}
		if (XP_AT(3.2f))
			for (int k = 0; k < 16; k++)
				xg(k, 86.0f - 3.2f * (float)k, 28.0f, 1.0f, 1.0f - (float)k / 15.0f);
		e4_pizz(1.5f, 70.0f, 10.0f, dt);
		break;
	case 3:                                   /* masses: one falling through another */
		if (xp_new)
			for (int k = 0; k < 16; k++)
				xg(k, (k < 8 ? 40.0f : 82.0f) + 2.0f * xp_gauss(), 4.0f, 0.9f, (k < 8 ? 0.3f : 0.7f) + 0.08f * xp_gauss());
		if (XP_AT(4.2f))
			for (int k = 0; k < 16; k++)
				xg(k, (k < 8 ? 80.0f : 42.0f) + 2.0f * xp_gauss(), 22.0f, 1.0f, (k < 8 ? 0.75f : 0.25f) + 0.08f * xp_gauss());
		if (u > 14.0f && u < 30.5f) {         /* the timpani rolling, harder and faster */
			e4_nt -= dt;
			if (e4_nt <= 0.0f) {
				const float x = (u - 14.0f) / 16.5f;
				xp_n(3, (rnd() < 0.5f) ? 38 : 45, 0.2f + 0.72f * x, 0.4f, 0, 0.0f);
				e4_nt = 0.25f - 0.19f * x;
			}
		}
		e4_pizz(3.0f, 64.0f, 14.0f, dt);
		break;
	case 4:                                   /* convergence: every line to one D, then cut */
		if (xp_new)
			for (int k = 0; k < 16; k++)
				xg(k, 62.0f, 17.0f + 2.0f * rnd(), 1.0f, 0.5f + (d->pa[k] - 0.5f) * 0.3f);
		if (XP_AT(18.5f)) {
			d->ak = xp_k(4.0f);
			for (int k = 0; k < 16; k++)
				d->at[k] = 1.25f;
		}
		if (XP_AT(24.0f)) {
			xp_n(3, 38, 0.7f, 1.0f, 0, 0.0f);
			for (int n = 38; n <= 74; n += 12)
				xp_n(1 + ((n / 12) & 1), n, 0.65f, 0.4f, 0, 0.0f);
			d->ak = xp_k(0.25f);
			for (int k = 0; k < 16; k++)
				d->at[k] = 0.0f;
		}
		break;
	}
}

/* ---------------- 5 Closed Groove ---------------- */
static const float S5[] = {40, 36, 30, 24, 36, 20};
static float e5_len = 2.5f, e5_fb = 0.35f, e5_mix = 0.5f, e5_nt, e5_gt;
static xp_clk e5_c;
static void e5_obj(int w, float t)          /* the sound objects */
{
	switch (w) {
	case 0: xp_n(1, 36, 0.85f, 4.0f, 0, t); break;                         /* a low gong */
	case 1: xp_n(1, 60, 0.7f, 3.0f, 0, t); break;                          /* a high one */
	case 2: xp_n(2, 29, 0.75f, 2.5f, 0, t); xp_n(2, 30, 0.7f, 2.5f, 0, t); xp_n(2, 35, 0.7f, 2.5f, 0, t); break;
	case 3: xp_n(2, 96, 0.5f, 1.5f, 0, t); xp_n(2, 97, 0.45f, 1.5f, 0, t); xp_n(2, 99, 0.45f, 1.5f, 0, t); break;
	case 4: xp_h(9, 0.95f, t); xp_h(0, 0.6f, t); break;                    /* squashed snare, a kick */
	case 5: xp_h(4, 0.85f, t); break;                                      /* tissue */
	case 6: for (int k = 0; k < 4; k++) xp_h(13 - k, 0.8f, t + 0.09f * (float)k); break;
	case 7: for (int k = 0; k < 3; k++) xp_h(3, 0.75f, t + 0.13f * (float)k); break;
	case 8: xp_n(2, 21, 0.95f, 4.0f, 0, t); break;                         /* the piano's lowest A */
	case 9: xp_n(2, 52, 0.6f, 1.5f, 0, t); xp_n(2, 53, 0.6f, 1.5f, 0, t); xp_n(2, 59, 0.6f, 1.5f, 0, t); break;
	case 10: xp_h(1, 0.9f, t); xp_h(6, 0.8f, t); break;
	case 11: xp_h(5, 0.8f, t); break;
	}
}
static void e5_found(uint32_t k, float off)   /* a found rhythm, 100 bpm (Tape stop) */
{
	static const char KK[] = "X..x..X...x.X...", SS[] = "....X.......X...";
	const int i = (int)(k % 16u);
	if (xp_u - 6.0f * (float)(int)(xp_u / 6.0f) >= 4.8f)
		return;                               /* (silent while the tape stops) */
	if (KK[i] != '.')
		xp_h(0, KK[i] == 'X' ? 0.85f : 0.6f, off);
	if (SS[i] != '.')
		xp_h(9, 0.8f, off);
	if (!(i & 1))
		xp_h(2, 0.45f, off);
	if (!(i & 1))
		xp_n(2, (i & 2) ? 47 : 40, 0.55f, 0.12f, 0, off);
}
static void x5_init(void)
{
	xp_secs(S5, 6);
	e5_len = 2.5f;
	e5_fb = 0.35f;
	e5_mix = 0.5f;
	e5_nt = 0.0f;
	e5_c.nx = 0.0f;
	e5_c.sd = 0.15f;
	e5_c.k = 0;
}
static void x5_tick(float dt)
{
	const float u = xp_u;
	switch (xp_s) {
	case 0: {                                 /* objects, one at a time, the tape keeping each a moment */
		static const float T[14] = {0.5f, 3.5f, 6.5f, 7.0f, 9.5f, 12.0f, 14.5f, 16.0f, 19.0f, 23.0f, 26.0f, 29.0f, 33.0f, 36.0f};
		static const uint8_t W[14] = {0, 2, 4, 5, 6, 1, 3, 10, 8, 0, 6, 9, 7, 1};
		for (int k = 0; k < 14; k++)
			if (XP_AT(T[k]))
				e5_obj(W[k], 0.0f);
		break;
	}
	case 1:                                   /* the closed groove: the last slice of tape, round and round */
		if (xp_new) {
			e5_len = 0.75f;
			e5_fb = 0.3f;
		}
		if (XP_AT(1.6f)) { xp_h(0, 0.85f, 0.0f); xp_h(9, 0.9f, 0.25f); xp_h(4, 0.8f, 0.375f); xp_n(2, 49, 0.7f, 0.6f, 0, 0.5f); xp_n(2, 55, 0.7f, 0.6f, 0, 0.5f); }
		if (XP_AT(2.3f)) pf.head = 1;     /* (the tape's length settled first: a loop caught mid-glide plays fast) */
		if (XP_AT(8.4f)) { pf.head = 0; e5_len = 0.5f; }
		if (XP_AT(9.4f)) { xp_n(2, 38, 0.85f, 0.5f, 0, 0.0f); xp_h(10, 0.8f, 0.12f); xp_h(12, 0.8f, 0.24f); xp_h(0, 0.7f, 0.36f); }
		if (XP_AT(9.85f)) pf.head = 1;
		if (XP_AT(16.0f)) { pf.head = 0; e5_len = 1.2f; }
		if (XP_AT(17.0f)) { e5_obj(0, 0.0f); xp_h(9, 0.9f, 0.4f); xp_h(3, 0.8f, 0.8f); }
		if (XP_AT(18.0f)) pf.head = 1;
		if (XP_AT(26.0f)) { pf.head = 0; e5_len = 2.0f; }
		if (XP_AT(4.0f)) e5_obj(8, 0.0f);
		if (XP_AT(6.0f)) e5_obj(7, 0.0f);
		if (XP_AT(12.5f)) e5_obj(3, 0.0f);
		if (XP_AT(20.0f)) e5_obj(9, 0.0f);
		if (XP_AT(23.0f)) e5_obj(5, 0.0f);
		if (u > 27.0f && u < 34.0f) {
			e5_nt -= dt;
			if (e5_nt <= 0.0f) {
				e5_obj(rndi(12), 0.0f);
				e5_nt = 0.8f + 1.4f * rnd();
			}
		}
		break;
	case 2:                                   /* backwards: the tape read back the other way */
		if (xp_new) {
			e5_len = 1.0f;
			e5_fb = 0.25f;
		}
		if (XP_AT(0.5f)) e5_obj(0, 0.0f);
		if (XP_AT(1.5f)) { xp_n(2, 48, 0.75f, 1.2f, 0, 0.0f); xp_n(2, 55, 0.7f, 1.2f, 0, 0.0f); xp_n(2, 63, 0.7f, 1.2f, 0, 0.0f); }
		if (XP_AT(3.3f)) pf.head = 3;
		if (XP_AT(6.6f)) pf.head = 0;
		if (XP_AT(8.5f)) { static const uint8_t AR[6] = {60, 64, 67, 71, 74, 77}; for (int k = 0; k < 6; k++) xp_n(2, AR[k], 0.6f, 0.5f, 0, 0.15f * (float)k); }
		if (XP_AT(10.8f)) pf.head = 3;
		if (XP_AT(14.0f)) pf.head = 0;
		if (XP_AT(15.5f)) for (int k = 0; k < 12; k++) xp_h(1, 0.35f + 0.05f * (float)k, 0.09f * (float)k);
		if (XP_AT(17.4f)) pf.head = 3;
		if (XP_AT(20.6f)) pf.head = 0;
		if (XP_AT(23.0f)) { e5_obj(1, 0.0f); e5_obj(8, 0.3f); }
		if (XP_AT(25.5f)) pf.head = 3;
		if (XP_AT(28.8f)) pf.head = 0;
		break;
	case 3:                                   /* the tape stopped: a found rhythm, its echo braking to nothing */
		if (xp_new) {
			e5_len = 0.6f;
			e5_fb = 0.45f;
			e5_c.nx = 0.0f;
			e5_c.k = 0;
		}
		xp_run(&e5_c, dt, e5_found);
		{
			const float c = u - 6.0f * (float)(int)(u / 6.0f);
			pf.head = c >= 4.8f ? 2 : 0;
		}
		break;
	case 4:                                   /* montage: grains of the tape, and objects cut fast */
		if (xp_new) {
			pf.head = 0;
			e5_len = 1.6f;
			e5_fb = 0.45f;
			for (int c = 0; c < 4; c++)        /* (the objects cut fast, and the grains, a little under) */
				cp2_g[c] = cp2_gt[c] = 0.75f;
		}
		e5_nt -= dt;
		if (e5_nt <= 0.0f && u < 35.0f) {
			static const uint8_t SH[7] = {4, 5, 7, 10, 11, 9, 3};
			e5_obj(SH[rndi(7)], 0.0f);
			e5_nt = 0.08f + 0.32f * rnd();
		}
		e5_gt -= dt;
		if (e5_gt <= 0.0f && u < 35.0f) {
			grains_note(&CH[3], 3, 48 + rndi(25), 0.5f + 0.4f * rnd());
			e5_gt = 0.04f + 0.11f * rnd();
		}
		break;
	case 5:                                   /* frozen: the last of the tape held, fading */
		if (xp_new)
			pf.hold_echo = 1;
		if (XP_AT(6.0f))
			e5_obj(0, 0.0f);
		e5_mix = 0.8f * (1.0f - u / 20.0f);
		break;
	}
	xp_tape(e5_len, e5_fb, e5_mix > 0.0f ? e5_mix : 0.0f);
}

/* ---------------- 6 Ferrite ---------------- */
static const float S6[] = {15.6f, 7.8f, 40, 40, 40, 40, 40, 24};
static int e6_l;
static float e6_mix;
static void x6_init(void)
{
	xp_secs(S6, 8);
	e6_l = -1;
	e6_mix = 0.55f;
	xp_wl = 31200u;
	tp.len_want = tp.len = 31200.0f;
	xp_wd = 0.0f;
	xp_wdk = 0.1f;
	xp_wlc = 1.0f;
	xp_wg = 1.0f;
	xw_lp = 0.0f;
}
static void x6_tick(float dt)
{
	const float u = xp_u;
	(void)dt;
	tp.len_want = 31200.0f;
	if (tp.len > 31199.0f && tp.len < 31201.0f)
		tp.len = 31200.0f;
	if (xp_s == 0) {                          /* the loop: two chords and a horn's sigh, four times onto the tape */
		const int l = (int)(u / 3.9f);
		if (l != e6_l && l < 4) {
			e6_l = l;
			static const uint8_t C1[3] = {56, 61, 65}, C2[3] = {53, 58, 61};
			for (int k = 0; k < 3; k++) {
				xp_n(0, C1[k], 0.55f, 1.8f, 0, 0.0f);
				xp_n(0, C2[k], 0.52f, 1.8f, 0, 1.95f);
			}
			xp_n(1, 77, 0.42f, 0.85f, 2, 0.0f);
			xp_n(1, 75, 0.4f, 0.9f, 2, 0.95f);
			xp_n(1, 73, 0.42f, 1.0f, 2, 1.95f);
			xp_n(1, 72, 0.38f, 0.8f, 2, 3.0f);
		}
		xp_tape(3.9f, 0.25f, 0.55f);
		return;
	}
	if (xp_s == 1 && xp_new)
		pf.hold_echo = 1;                     /* held: the loop goes round alone */
	if (xp_s >= 2 && xp_s <= 6) {             /* worn: more flakes each minute, each pass a little darker */
		xp_wear = 1;
		const float x = ((float)(xp_s - 2) * 40.0f + u) / 200.0f;
		xp_wd = 0.03f + 0.72f * x * x;
		xp_wdk = 0.06f + 0.08f * x;
		xp_wlc = 0.97f - 0.27f * x;
		xp_wg = 0.9995f;
	}
	e6_mix = xp_s == 7 ? 0.95f * (1.0f - u / 24.0f) * (1.0f - u / 24.0f) : xp_s == 1 ? 0.55f + 0.4f * u / 7.8f : 0.95f;
	xp_tape(3.9f, 0.25f, e6_mix);
}

/* ---------------- 7 Just Drone ---------------- */
static const float S7[] = {30, 45, 50, 45, 40};
static const float E7_R[XP_NO] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 14, 16, 18, 21, 24, 2.9966f, 5.0397f, 7.1272f, 8.9797f};
static float e7_nt;
static void x7_init(void)
{
	xp_secs(S7, 5);
	xp_dev *d = &XD[0];
	for (int k = 0; k < XP_NO; k++) {
		d->f0[k] = E7_R[k];
		d->fd[k] = xp_k(10.0f);
		d->pa[k] = d->q[k] = 0.5f + 0.3f * (rnd() - 0.5f);
	}
	xp_p(0, JI_F, 49.0f, 0.0f);
	xp_lv(0, 1.0f, 0.0f);
	e7_nt = 0.0f;
}
static void x7_tick(float dt)
{
	xp_dev *d = &XD[0];
	switch (xp_s) {
	case 0:                                   /* the root: 1 2 3 4 */
		if (xp_new) { xj(0, 1.0f, 12.0f); xj(1, 0.7f, 14.0f); xj(2, 0.5f, 18.0f); xj(3, 0.45f, 20.0f); }
		break;
	case 1:                                   /* the seventh: 6 7 8 9, then 12 and 14 */
		if (xp_new) xj(5, 0.4f, 14.0f);
		if (XP_AT(6.0f)) xj(6, 0.45f, 14.0f);
		if (XP_AT(12.0f)) xj(7, 0.3f, 12.0f);
		if (XP_AT(18.0f)) xj(8, 0.3f, 14.0f);
		if (XP_AT(30.0f)) { xj(10, 0.25f, 16.0f); xj(11, 0.28f, 16.0f); }
		break;
	case 2:                                   /* constellations: the high partials coming and going, wandering */
		e7_nt -= dt;
		if (e7_nt <= 0.0f) {
			const int k = 4 + rndi(12);
			xj(k, rnd() < 0.35f ? 0.0f : 0.08f + 0.32f * rnd(), 8.0f + 8.0f * rnd());
			d->q[k] = rnd();
			e7_nt = 2.5f + 2.0f * rnd();
		}
		break;
	case 3:                                   /* tempered: the equal-tempered 3rd, 5th, 9th, 7th harmonics against the just */
		if (xp_new) { xj(2, 0.5f, 6.0f); xj(16, 0.4f, 8.0f); xj(4, 0.35f, 6.0f); }
		if (XP_AT(8.0f)) xj(17, 0.3f, 8.0f);
		if (XP_AT(16.0f)) { xj(8, 0.3f, 6.0f); xj(19, 0.26f, 8.0f); }
		if (XP_AT(24.0f)) { xj(6, 0.35f, 6.0f); xj(18, 0.3f, 8.0f); }
		if (XP_AT(4.0f)) xp_n(1, 50, 0.5f, 9.0f, 0, 0.0f);    /* the cello on the tempered notes: D3, B3, D4, F4 */
		if (XP_AT(15.0f)) xp_n(1, 59, 0.45f, 8.0f, 0, 0.0f);
		if (XP_AT(25.0f)) xp_n(1, 62, 0.45f, 8.0f, 0, 0.0f);
		if (XP_AT(34.0f)) xp_n(1, 65, 0.45f, 8.0f, 0, 0.0f);
		break;
	case 4:                                   /* pure again, narrowing to the root */
		if (xp_new) for (int k = 16; k < 20; k++) xj(k, 0.0f, 5.0f);
		if (XP_AT(1.0f)) for (int k = 9; k < 16; k++) xj(k, 0.0f, 10.0f);
		if (XP_AT(10.0f)) for (int k = 4; k < 9; k++) xj(k, 0.0f, 12.0f);
		if (XP_AT(22.0f)) { xj(2, 0.0f, 10.0f); xj(3, 0.0f, 10.0f); }
		if (XP_AT(30.0f)) xp_lv(0, 0.0f, 10.0f);
		break;
	}
}

/* ================================================================ side B */

/* ---------------- 8 Liquid ---------------- */
#define E8_SD (60.0f / 174.0f / 4.0f)
static const uint8_t E8_BARS[5] = {16, 32, 16, 32, 16};
static const uint8_t E8_RH[4][4] = {{56, 60, 63, 65}, {58, 62, 63, 67}, {56, 60, 61, 65}, {56, 58, 61, 65}};   /* Dbmaj9 Cm9 Bbm9 Ebsus9, rootless */
static const uint8_t E8_ROOT[4] = {37, 36, 34, 39};
static xp_clk e8_c;
static uint8_t e8_ant;
static void e8_step(uint32_t k, float off)
{
	const int b = (int)(k / 16u), pos = (int)(k % 16u);
	int sec = 0, bs = b;
	while (sec < 4 && bs >= E8_BARS[sec]) {
		bs -= E8_BARS[sec];
		sec++;
	}
	if (sec == 4 && bs >= E8_BARS[4])
		return;
	const int ch = (b / 2) & 3, odd = b & 1, nch = ((b + 1) / 2) & 3;
	const float sw = (pos & 1) ? 0.18f * E8_SD : 0.0f;
	/* the drums */
	int drums = sec == 1 || sec == 3 || (sec == 0 && bs >= 8) || (sec == 4 && bs < 12);
	const int kick = sec == 1 || sec == 3 || (sec == 4 && bs < 8);
	if (sec == 0)
		filt_tgt = bs < 8 ? 0.22f : 0.22f + 0.28f * (float)(bs - 8 + (float)pos / 16.0f) / 8.0f;
	else if (sec == 2)
		filt_tgt = bs >= 14 ? 0.5f - 0.25f * (float)(bs - 14 + (float)pos / 16.0f) / 2.0f : 0.5f;
	else
		filt_tgt = 0.5f;
	if (sec == 2 && bs >= 14) {               /* the build: the snare in sixteenths, harder */
		const float x = (float)((bs - 14) * 16 + pos) / 32.0f;
		xp_h(1, 0.25f + 0.65f * x, off);
		drums = 0;
	}
	if (drums) {
		if (kick && (pos == 0 || pos == 10 || (b % 4 == 3 && pos == 13)))
			xp_h(0, pos == 0 ? 0.92f : 0.8f, off);
		if ((pos == 4 || pos == 12) && !(b % 8 == 7 && pos >= 12))
			xp_h(1, 0.88f, off);
		if ((pos == 7 || pos == 9 || pos == 15) && rnd() < 0.7f)
			xp_h(7, 0.18f + 0.1f * rnd(), off + sw);
		if (sec != 4 || bs < 12)
			xp_h(2, (pos & 1) ? 0.26f + 0.06f * rnd() : (pos & 2) ? 0.5f : 0.38f, off + sw);
		if (odd && pos == 14)
			xp_h(6, 0.42f, off);
		if (sec == 3 && !(pos & 1))
			xp_h(3, (pos & 3) ? 0.28f : 0.36f, off);
		if (b % 8 == 7 && pos >= 12 && kick) {    /* the fill */
			xp_h(1, 0.55f + 0.1f * (float)(pos - 12), off);
			xp_h(pos & 1 ? 11 : 10, 0.6f, off + 0.5f * E8_SD);
		}
	}
	/* the bass */
	const int bass = sec == 1 || sec == 3 || (sec == 4 && bs < 8);
	if (bass) {
		const int r = E8_ROOT[ch];
		if (!odd && pos == 0) xp_n(1, r, 0.85f, 1.2f, 0, off);
		if (!odd && pos == 10) xp_n(1, r, 0.75f, 0.5f, 0, off);
		if (odd && pos == 6) xp_n(1, r + 7, 0.7f, 0.3f, 0, off);
		if (odd && pos == 14) xp_n(1, E8_ROOT[nch] + (E8_ROOT[nch] > r ? -1 : 2), 0.65f, 0.15f, 0, off);
	}
	/* the Rhodes: the chord, pushed into the next one; arpeggios in the break; a line in the second drop */
	const int last = sec == 4 && bs >= 12;
	if (!last) {
		if (!odd && pos == 0 && !e8_ant)
			for (int j = 0; j < 4; j++)
				xp_n(2, E8_RH[ch][j], 0.48f + 0.04f * rnd(), 1.4f, 0, off + 0.004f * (float)j);
		if (!odd && pos == 0)
			e8_ant = 0;
		if (odd && pos == 14 && (sec == 1 || sec == 3)) {
			for (int j = 0; j < 4; j++)
				xp_n(2, E8_RH[nch][j], 0.45f, 1.2f, 0, off + 0.004f * (float)j);
			e8_ant = 1;
		}
		if (sec == 2 && (pos & 1) == 0 && pos) {
			static const uint8_t UD[8] = {0, 1, 2, 3, 2, 1, 0, 1};
			xp_n(2, E8_RH[ch][UD[(pos / 2) & 7]] + 12, 0.32f, 0.22f, 0, off);
		}
		if (sec == 3 && bs >= 8) {
			static const char LP[] = "x..x..x...x.x...";
			static const uint8_t LN[5] = {3, 2, 1, 2, 0};
			if (LP[pos] == 'x') {
				int j = 0;
				for (int i = 0; i < pos; i++)
					j += LP[i] == 'x';
				xp_n(2, E8_RH[ch][LN[(j + odd) % 5]] + 12, 0.38f, 0.25f, 0, off);
			}
		}
	}
	/* the pad: the chord, low, held two bars */
	if (!odd && pos == 0 && !(sec == 4 && bs >= 12)) {
		const float v = sec == 2 ? 0.5f : 0.38f;
		xp_n(3, E8_ROOT[ch] + 12, v, 2.6f, 0, off);
		xp_n(3, E8_RH[ch][0], v * 0.9f, 2.6f, 0, off);
		xp_n(3, E8_RH[ch][2], v * 0.8f, 2.6f, 0, off);
	}
}
static void x8_init(void)
{
	float d[5];
	for (int s = 0; s < 5; s++)
		d[s] = (float)E8_BARS[s] * 16.0f * E8_SD;
	xp_secs(d, 5);
	e8_c.nx = 0.05f;
	e8_c.sd = E8_SD;
	e8_c.k = 0;
	e8_ant = 0;
}
static void x8_tick(float dt)
{
	xp_run(&e8_c, dt, e8_step);
	if (xp_s == 4 && xp_u > 14.0f)
		for (int c = 0; c < GL_NCH; c++)
			cp2_g[c] = clampf(1.0f - (xp_u - 14.0f) / 8.0f, 0.0f, 1.0f);
}

/* ---------------- 9 Break Mosaic ---------------- */
#define E9_SD (60.0f / 185.0f / 4.0f)
static const float S9[] = {20, 31, 31, 8, 31, 14};
static const char E9_K[] = "X.........X.X.....X.......X.....", E9_S[] = "....X..g.g..X..g....X..g.X.gX...",
                  E9_H[] = "x.x.x.x.x.x.x.x.x.x.x.x.x.x.xox.";
static const uint8_t E9_CH[4][3] = {{50, 53, 57}, {46, 50, 53}, {43, 46, 50}, {45, 49, 52}};   /* Dm Bb Gm A */
static const uint8_t E9_MEL[8] = {69, 72, 70, 69, 65, 64, 62, 64};
static xp_clk e9_c;
static int e9_pos, e9_len, e9_bar;
static uint8_t e9_src[16], e9_rat[16];
static float e9_t;
static void e9_bar_new(void)
{
	static const float IN[6] = {0.0f, 0.3f, 0.7f, 0.0f, 0.95f, 0.0f};
	const float I = IN[xp_s < 6 ? xp_s : 0];
	e9_len = 16;
	if (rnd() < I * 0.35f)
		e9_len = rnd() < 0.6f ? 14 : 10;      /* 7/8, 5/8 */
	const int half = (e9_bar & 1) * 16;
	for (int i = 0; i < 16; i++) {
		e9_src[i] = (uint8_t)(half + i);
		e9_rat[i] = 1;
		if (rnd() < I * 0.5f) {
			static const uint8_t HOT[8] = {0, 4, 10, 12, 18, 20, 25, 28};
			e9_src[i] = HOT[rndi(8)];
		}
		if (rnd() < I * 0.22f) {
			static const uint8_t RT[4] = {2, 3, 4, 6};
			e9_rat[i] = RT[rndi(4)];
		}
	}
	if (rnd() < I * 0.2f)
		for (int i = 8; i < 16; i++)
			e9_src[i] = e9_src[i % 4];        /* a stutter */
	if (rnd() < I * 0.1f)
		for (int i = 0; i < 8; i++) {
			const uint8_t t = e9_src[i];
			e9_src[i] = e9_src[15 - i];
			e9_src[15 - i] = t;
		}
	if (e9_bar % 4 == 3)                      /* the phrase's end: a drill */
		for (int i = e9_len - 4; i < e9_len; i++) {
			e9_src[i] = 4;
			e9_rat[i] = (uint8_t)(I > 0.5f ? 6 : 4);
		}
}
static void e9_step(uint32_t k, float off)
{
	(void)k;
	const int sec = xp_s;
	if (sec == 0 || sec == 5)
		return;
	if (sec == 3) {                           /* the brakes: slowing; a silence; the drill back in */
		if (xp_u >= 5.0f && xp_u < 6.5f)
			return;
		if (xp_u >= 6.5f) {
			const float x = (xp_u - 6.5f) / 1.5f;
			xp_h(1, 0.4f + 0.55f * x, off);
			if (x > 0.5f)
				xp_h(1, 0.4f + 0.55f * x, off + 0.5f * E9_SD);
			return;
		}
	}
	if (e9_pos == 0)
		e9_bar_new();
	const int s = e9_src[e9_pos], n = e9_rat[e9_pos];
	const int ch = (e9_bar / 2) & 3;
	for (int j = 0; j < n; j++) {
		const float t = off + (float)j * E9_SD / (float)n, v = n > 1 ? 0.5f + 0.45f * (float)j / (float)(n - 1) : 1.0f;
		if (E9_K[s] != '.')
			xp_h(0, 0.9f * v, t);
		if (E9_S[s] == 'X')
			xp_h(1, 0.9f * v, t);
		else if (E9_S[s] == 'g')
			xp_h(7, 0.35f * v, t);
		if (n == 1 && E9_H[s] != '.')
			xp_h(E9_H[s] == 'o' ? 6 : 2, E9_H[s] == 'o' ? 0.5f : 0.4f + 0.1f * rnd(), t);
	}
	if (E9_K[s] != '.')                       /* the bass on the kicks (fuzzed) */
		xp_n(1, E9_CH[ch][0] - 12 + (sec == 4 && rnd() < 0.3f ? 12 : 0), 0.8f, 2.0f * E9_SD, 0, off);
	if (e9_pos == 0 && (e9_bar & 1) == 0)
		for (int j = 0; j < 3; j++)
			xp_n(2, E9_CH[ch][j] + 12, 0.42f, 2.4f, 0, off);
	if (e9_pos == 0 && sec == 1)
		xp_n(3, E9_MEL[e9_bar & 7], 0.45f, 1.1f, 2, off);
	if (++e9_pos >= e9_len) {
		e9_pos = 0;
		e9_bar++;
	}
}
static void x9_init(void)
{
	xp_secs(S9, 6);
	e9_c.nx = 0.0f;
	e9_c.sd = E9_SD;
	e9_c.k = 0;
	e9_pos = e9_bar = 0;
	e9_len = 16;
	e9_t = -1.0f;
	wm_fz[1] = 0.45f;
}
static void x9_tick(float dt)
{
	const float u = xp_u;
	if (xp_s == 0 || xp_s == 5) {             /* the strings alone: a chord each five seconds, the horn's line over */
		const int k = (int)(u / 5.0f);
		if ((float)k != e9_t && u < (xp_s ? 10.0f : 19.9f)) {
			e9_t = (float)k;
			for (int j = 0; j < 3; j++)
				xp_n(2, E9_CH[k & 3][j] + 12, 0.4f, 5.2f, 0, 0.0f);
			xp_n(3, E9_MEL[(2 * k) & 7], 0.4f, 2.4f, 2, 0.0f);
			xp_n(3, E9_MEL[(2 * k + 1) & 7], 0.38f, 2.4f, 2, 2.5f);
		}
	}
	if (xp_new) {
		e9_t = -1.0f;
		if (xp_s == 1)
			e9_pos = e9_bar = 0;
		gl_dist(GD_FUZZ, xp_s == 2 ? 1 : xp_s == 4 ? 3 : 0, 3);
		if (xp_s == 3)
			cmd_slow = 1;
		if (xp_s == 4)
			e9_pos = 0;
	}
	if (xp_s == 3 && XP_AT(5.0f))
		cmd_slow = 0;
	xp_run(&e9_c, dt, e9_step);
}

/* ---------------- 10 No Memory ---------------- */
static const float S10[] = {40, 40, 50, 30, 6, 34};
enum { XA_REST, XA_POINTS, XA_RUN, XA_LONG, XA_CELL, XA_CLUSTER };
typedef struct { float nt, mt; uint8_t mode, left, cn, ci; int8_t dir; int last, lo, hi, cell[4]; float ioi; } xa_t;
static xa_t XA[4];
static int e10_lastmode = XA_POINTS;
static float e10_i(void)
{
	static const float I[6] = {0.25f, 0.42f, 0.62f, 0.95f, 0.0f, 0.16f};
	float i = I[xp_s < 6 ? xp_s : 0];
	if (xp_s == 2)
		i += 0.2f * xp_u / 50.0f;
	if (xp_s == 5)
		i *= 1.0f - xp_u / 40.0f;
	return i;
}
static int e10_on(int a)
{
	static const uint8_t M[6] = {0x3, 0xB, 0xF, 0xF, 0x0, 0xE};
	return (M[xp_s < 6 ? xp_s : 0] >> a) & 1;
}
static int e10_next(xa_t *a)
{
	static const int8_t IV[8] = {1, 2, 6, 10, 11, 13, 14, 17};
	int n = a->last + IV[rndi(8)] * (rnd() < 0.5f ? -1 : 1);
	while (n < a->lo || n > a->hi)
		n = n < a->lo ? n + 12 : n - 12;
	return n;
}
static void e10_mode(int i, xa_t *a, float I)
{
	if (!e10_on(i)) {
		a->mode = XA_REST;
		a->mt = 1.0f;
		return;
	}
	if (rnd() < 0.3f && e10_lastmode != XA_CLUSTER)
		a->mode = (uint8_t)e10_lastmode;      /* the others heard: one takes up what another began */
	else {
		int alone = 1;                        /* (a rest only while somebody else is playing) */
		for (int o = 0; o < 3; o++)
			if (o != i && e10_on(o) && XA[o].mode != XA_REST)
				alone = 0;
		const float w[6] = {alone ? 0.0f : 1.2f - I, 0.8f, 0.4f + I, i == 2 ? 0.7f : 0.25f, 0.3f + 0.4f * I, i == 1 ? 0.2f + 0.5f * I : i == 0 ? 0.15f : 0.0f};
		float t = 0.0f;
		for (int k = 0; k < 6; k++)
			t += w[k];
		float r = rnd() * t;
		int m = 0;
		while (m < 5 && r >= w[m]) {
			r -= w[m];
			m++;
		}
		a->mode = (uint8_t)m;
	}
	e10_lastmode = a->mode;
	a->mt = (2.0f + 6.0f * rnd()) * (1.3f - 0.6f * I);
	if (a->mode == XA_REST && a->mt > 3.5f)
		a->mt = 3.5f;
	a->left = 0;
	a->dir = (int8_t)(rnd() < 0.5f ? -1 : 1);
	if (a->mode == XA_CELL) {
		a->cn = (uint8_t)(2 + rndi(3));
		for (int k = 0; k < a->cn; k++)
			a->cell[k] = e10_next(a);
		a->ci = 0;
		a->ioi = 0.12f + 0.18f * rnd();
	}
}
static void e10_agent(int i, float dt, float I)
{
	xa_t *a = &XA[i];
	a->mt -= dt;
	if (a->mt <= 0.0f || (!e10_on(i) && a->mode != XA_REST))
		e10_mode(i, a, I);
	a->nt -= dt;
	if (a->nt > 0.0f)
		return;
	const float vel = clampf(0.18f + 0.62f * I * (0.6f + 0.4f * rnd()) + (rnd() < 0.1f ? 0.2f : 0.0f), 0.1f, 0.95f);
	switch (a->mode) {
	case XA_REST: a->nt = 0.2f; break;
	case XA_POINTS:
		a->last = e10_next(a);
		xp_n(i, a->last, vel, 0.3f + 0.8f * rnd(), 0, 0.0f);
		a->nt = 0.3f + 2.0f * rnd() * (1.25f - I);
		break;
	case XA_RUN:
		if (!a->left)
			a->left = (uint8_t)(4 + rndi(9));
		a->last += a->dir * (1 + rndi(3));
		if (a->last < a->lo || a->last > a->hi) {
			a->dir = (int8_t)-a->dir;
			a->last += 2 * a->dir * 3;
		}
		xp_n(i, a->last, vel, 0.12f, i == 2 ? 2 : 0, 0.0f);
		a->left--;
		a->nt = a->left ? 0.05f + 0.06f * rnd() : 0.3f + 0.9f * rnd();
		break;
	case XA_LONG: {
		const float g = 1.5f + 3.5f * rnd();
		a->last = e10_next(a);
		xp_n(i, a->last, vel * 0.8f, g, 0, 0.0f);
		if (i == 2 && rnd() < 0.5f)
			xp_n(i, a->last + (rnd() < 0.5f ? -1 : 1), vel * 0.7f, g * 0.5f, 2, g * 0.6f);   /* a bend */
		a->nt = g + 0.3f;
		break;
	}
	case XA_CELL:
		xp_n(i, a->cell[a->ci % a->cn] + (rnd() < 0.15f ? (rnd() < 0.5f ? -1 : 1) : 0), vel, a->ioi * 0.8f, 0, 0.0f);
		a->ci++;
		a->nt = a->ioi * (0.9f + 0.2f * rnd());
		break;
	case XA_CLUSTER: {
		const int n = i == 1 ? 3 : 2, b = e10_next(a);
		for (int k = 0; k < n; k++)
			xp_n(i, b + rndi(7), vel, 0.4f + rnd(), 0, 0.0f);
		a->last = b;
		a->nt = 0.5f + 1.5f * rnd();
		break;
	}
	}
}
static void e10_kit(float dt, float I)
{
	xa_t *a = &XA[3];
	a->mt -= dt;
	if (a->mt <= 0.0f || (!e10_on(3) && a->mode != XA_REST)) {
		a->mode = !e10_on(3) ? 0 : (uint8_t)(rnd() < 0.25f - 0.15f * I ? 0 : 1 + rndi(5));
		a->mt = (1.5f + 4.0f * rnd()) * (1.3f - 0.6f * I);
		a->left = 0;
	}
	a->nt -= dt;
	if (a->nt > 0.0f)
		return;
	const float v = 0.2f + 0.6f * I;
	switch (a->mode) {
	case 0: a->nt = 0.2f; break;
	case 1: xp_h(rnd() < 0.5f ? 2 : rnd() < 0.5f ? 3 : 4, v * (0.5f + 0.4f * rnd()), 0.0f); a->nt = 0.06f + 0.2f * rnd(); break;      /* texture */
	case 2: xp_h(10 + rndi(4), v * (0.7f + 0.3f * rnd()), 0.0f); a->nt = rnd() < 0.7f ? 0.07f + 0.05f * rnd() : 0.4f; break;     /* toms */
	case 3: xp_h(7, v * 0.6f, 0.0f); a->nt = rnd() < 0.85f ? 0.03f + 0.02f * rnd() : 0.5f + rnd(); break;                         /* a press roll */
	case 4: xp_h(rnd() < 0.5f ? 0 : rnd() < 0.6f ? 1 : 6, clampf(v * 1.3f, 0.2f, 0.95f), 0.0f); a->nt = 0.2f + 1.2f * rnd(); break;  /* bombs */
	case 5:                                   /* a cymbal roll swelling */
		if (!a->left)
			a->left = (uint8_t)(10 + rndi(20));
		xp_h(3, v * (0.3f + 0.7f * (1.0f - (float)a->left / 30.0f)), 0.0f);
		a->left--;
		a->nt = a->left ? 0.045f : 0.8f;
		break;
	}
}
static void x10_init(void)
{
	xp_secs(S10, 6);
	static const int LO[3] = {28, 36, 49}, HI[3] = {55, 96, 80}, ST[3] = {40, 62, 64};
	memset(XA, 0, sizeof XA);
	for (int i = 0; i < 3; i++) {
		XA[i].lo = LO[i];
		XA[i].hi = HI[i];
		XA[i].last = ST[i];
		XA[i].nt = 0.5f + 2.0f * rnd();
	}
}
static void x10_tick(float dt)
{
	const float I = e10_i();
	for (int i = 0; i < 3; i++)
		e10_agent(i, dt, I);
	e10_kit(dt, I);
}

/* ---------------- 11 Short Fuse ---------------- */
enum { PV_C, PV_B, PV_D, PV_S, PV_T, PV_X };
typedef struct { uint8_t type, bars; } pv_part;
static const pv_part PV1[] = {{PV_C, 1}, {PV_B, 2}, {PV_D, 2}, {PV_B, 2}, {PV_T, 1}, {PV_S, 2}, {PV_B, 1}, {PV_X, 1}};
static const pv_part PV2[] = {{PV_C, 1}, {PV_B, 1}, {PV_D, 1}, {PV_B, 1}, {PV_D, 1}, {PV_S, 1}, {PV_B, 2}, {PV_X, 1}};
static const pv_part PV3[] = {{PV_C, 1}, {PV_D, 2}, {PV_S, 2}, {PV_T, 1}, {PV_S, 2}, {PV_B, 2}, {PV_X, 1}};
static const pv_part PV4[] = {{PV_C, 1}, {PV_B, 1}, {PV_T, 1}, {PV_B, 1}, {PV_X, 1}};
static const pv_part *const PVS[4] = {PV1, PV2, PV3, PV4};
static const uint8_t PVN[4] = {8, 8, 7, 5};
static const float PVT[4] = {210, 230, 185, 240};
static const uint8_t PVR[4][8] = {{40, 40, 41, 40, 46, 45, 44, 43}, {38, 38, 39, 38, 44, 43, 38, 39},
                                  {40, 43, 40, 46, 40, 43, 47, 46}, {41, 41, 40, 40, 47, 46, 45, 44}};
static const uint8_t PVSL[4] = {40, 38, 39, 35};
static int e11_song, e11_part, e11_i;
static float e11_nx, e11_vt, e11_sy;
static int e11_syl;
static float e11_sd(int song, int type) { return 60.0f / PVT[song] / 4.0f * (type == PV_S ? 2.0f : 1.0f); }
static void e11_chord(int r, float v, float gate, int how, float off)
{
	xp_n(1, r, v, gate, how, off);
	xp_n(1, r + 7, v * 0.95f, gate, how, off);
	if (!how)
		xp_n(1, r + 12, v * 0.9f, gate, how, off);
}
static void e11_step(int song, int type, int i, float off)
{
	const int beat = i / 4, r = PVR[song][beat & 7];
	switch (type) {
	case PV_C:
		if (!(i & 3)) xp_h(2, 0.8f, off);
		break;
	case PV_B:                                /* the blast: kick and snare in turn every sixteenth, the cymbal on the eighths */
		xp_h(i & 1 ? 1 : 0, 0.82f + 0.1f * rnd(), off);
		if (!(i & 1)) xp_h(2, 0.68f, off);
		if (!(i & 15)) xp_h(6, 0.9f, off);
		e11_chord(r, 0.7f + 0.1f * !(i & 3), e11_sd(song, type), 0, off);
		if (!(i & 1)) xp_n(2, r - 12, 0.8f, 2.0f * e11_sd(song, type), 0, off);
		break;
	case PV_D: {                              /* the d-beat, the guitar chugging */
		const int p = i & 15;
		if (p == 0 || p == 8 || p == 10) xp_h(0, 0.88f, off);
		if (p == 4 || p == 12) xp_h(1, 0.9f, off);
		if (!(i & 1)) xp_h(2, 0.6f, off);
		if (p == 0 || p == 6 || p == 10)
			e11_chord(r, 0.85f, 3.0f * e11_sd(song, type), 0, off);
		else if (!(i & 1))
			e11_chord(r, 0.75f, e11_sd(song, type), 1, off);
		if (p == 0 || p == 8 || p == 10) xp_n(2, r - 12, 0.8f, 2.0f * e11_sd(song, type), 0, off);
		break;
	}
	case PV_S: {                              /* sludge: half time, the chord let ring */
		const int p = i & 15, rr = PVSL[(i / 16) & 3];
		if (p == 0 || p == 11) xp_h(0, 0.95f, off);
		if (p == 8) xp_h(1, 0.95f, off);
		if (p == 0 || p == 8) xp_h(6, 0.85f, off);
		if (!(p & 1)) xp_h(2, 0.4f, off);
		if (p == 0) { e11_chord(rr, 0.92f, 16.0f * e11_sd(song, type), 0, off); xp_n(2, rr - 12, 0.9f, 16.0f * e11_sd(song, type), 0, off); }
		break;
	}
	case PV_T:                                /* stops: two hits, then nothing */
		if (i == 0 || i == 6) {
			xp_h(0, 0.95f, off); xp_h(1, 0.95f, off); xp_h(6, 0.92f, off);
			e11_chord(r, 0.9f, 0.3f, 0, off);
			xp_n(2, r - 12, 0.9f, 0.3f, 0, off);
		}
		break;
	case PV_X:
		if (i == 0) {
			xp_h(0, 0.98f, off); xp_h(1, 0.98f, off); xp_h(6, 0.98f, off);
			e11_chord(40, 0.95f, 2.5f, 0, off);
			xp_n(2, 28, 0.95f, 2.5f, 0, off);
		}
		break;
	}
}
static void x11_init(void)
{
	float d[8];
	for (int s = 0; s < 4; s++) {
		float t = 0.0f;
		for (int k = 0; k < PVN[s]; k++)
			t += (float)PVS[s][k].bars * 16.0f * e11_sd(s, PVS[s][k].type);
		d[2 * s] = t + 0.1f;
		d[2 * s + 1] = s < 3 ? 3.0f : 4.0f;
	}
	xp_secs(d, 8);
	e11_song = e11_part = e11_i = 0;
	e11_nx = 0.05f;
	e11_vt = 1.0f;
	e11_syl = 0;
	wm_fz[1] = 0.8f;
	wm_fz[2] = 0.35f;
	xp_p(3, V_DR, 6.0f, 0.0f);
	xp_p(3, V_FS, 1.0f, 0.0f);
	xp_p(3, V_F0, 300.0f, 0.0f);
}
static void x11_vox(int type, float dt)
{
	e11_vt -= dt;
	if (type != PV_B && type != PV_D && type != PV_S) {
		xp_lv(3, 0.0f, 0.03f);
		return;
	}
	if (e11_vt > 0.0f) {
		if (e11_vt < e11_sy)
			xp_lv(3, 0.0f, 0.04f);
		return;
	}
	const int grunt = type == PV_S;
	if (++e11_syl % (grunt ? 3 : 5) == 0) {
		e11_vt = 0.35f;                       /* a breath */
		e11_sy = 1.0f;
		xp_lv(3, 0.0f, 0.04f);
		return;
	}
	const float dur = grunt ? 0.35f + 0.45f * rnd() : 0.12f + 0.18f * rnd(), f = grunt ? 85.0f + 25.0f * rnd() : 300.0f + 120.0f * rnd();
	xp_p(3, V_F0, f, 0.0f);
	xp_p(3, V_F0, f * 0.75f, dur);
	xp_p(3, V_VW, grunt ? 3.0f + rnd() : (float)rndi(4), 0.05f);
	xp_p(3, V_NZ, grunt ? 0.35f : 0.55f, 0.0f);
	xp_p(3, V_FS, grunt ? 0.85f : 1.25f, 0.0f);
	xp_p(3, V_GR, grunt ? 0.8f : 0.1f, 0.0f);
	xp_p(3, V_DR, grunt ? 5.0f : 9.0f, 0.0f);
	xp_lv(3, 1.0f, 0.006f);
	e11_vt = dur + 0.03f + 0.09f * rnd();
	e11_sy = e11_vt - dur;                    /* (the syllable ends this long before the next) */
}
static void x11_tick(float dt)
{
	const int song = xp_s / 2, gap = xp_s & 1;
	if (xp_new && !gap) {
		e11_song = song;
		e11_part = e11_i = 0;
		e11_nx = 0.02f;
		gl_dist(GD_FUZZ, song == 3 ? 2 : 0, 3);
		xp_p(3, V_SQ, 0.0f, 0.3f);
	}
	if (gap) {                                /* between: the amp's feedback */
		if (xp_new)
			xp_p(3, V_SF, 1200.0f + 1400.0f * rnd(), 0.0f);
		xp_p(3, V_SQ, xp_u < 2.0f ? 0.5f : 0.0f, xp_u < 2.0f ? 1.5f : 0.3f);
		xp_lv(3, 0.0f, 0.05f);
		return;
	}
	if (e11_part >= PVN[song]) {
		xp_lv(3, 0.0f, 0.05f);
		return;
	}
	const pv_part *pp = &PVS[song][e11_part];
	while (e11_nx < dt && e11_part < PVN[song]) {
		pp = &PVS[song][e11_part];
		e11_step(song, pp->type, e11_i, e11_nx > 0.0f ? e11_nx : 0.0f);
		if (pp->type == PV_X && e11_i == 0) {
			xp_p(3, V_SF, 1500.0f + 900.0f * rnd(), 0.0f);
			xp_p(3, V_SQ, 0.45f, 1.0f);
		}
		e11_nx += e11_sd(song, pp->type);
		if (++e11_i >= pp->bars * 16) {
			e11_i = 0;
			e11_part++;
		}
	}
	e11_nx -= dt;
	x11_vox(e11_part < PVN[song] ? PVS[song][e11_part].type : PV_X, dt);
}

/* ---------------- 12 Pressure Room ---------------- */
static const float S12[] = {30, 40, 35, 45, 30, 12};
static float e12_nt, e12_st, e12_vt, e12_sy;
static int e12_left;
static void x12_init(void)
{
	xp_secs(S12, 6);
	xp_p(0, T_F, 48.0f, 0.0f); xp_p(0, T_DT, 1.004f, 0.0f); xp_p(0, T_DR, 2.0f, 0.0f); xp_p(0, T_RT, 3.5f, 0.0f);
	xp_p(0, T_DP, 0.0f, 0.0f); xp_p(0, T_FC, 300.0f, 0.0f); xp_p(0, T_SQ, 0.0f, 0.0f); xp_p(0, T_SF, 1800.0f, 0.0f); xp_p(0, T_SUB, 1.0f, 0.0f);
	xp_lv(0, 0.0f, 0.0f);
	xp_p(1, V_F0, 200.0f, 0.0f); xp_p(1, V_NZ, 0.35f, 0.0f); xp_p(1, V_DR, 8.0f, 0.0f); xp_p(1, V_FS, 1.1f, 0.0f);
	XD[2].mode = 0;
	xp_p(2, N_WH, 0.35f, 0.0f); xp_p(2, N_BR, 0.8f, 0.0f); xp_p(2, N_FC, 3000.0f, 0.0f); xp_p(2, N_RS, 0.2f, 0.0f);
	xp_p(2, N_DR, 3.0f, 0.0f); xp_p(2, N_CR, 1.0f, 0.0f); xp_p(2, N_CD, 30.0f, 0.0f); xp_p(2, N_CL, 0.5f, 0.0f);
	xp_lv(2, 0.0f, 0.0f);
	e12_nt = e12_st = e12_vt = 0.0f;
	e12_left = 0;
}
static void e12_shout(float dt, float every)
{
	e12_vt -= dt;
	if (e12_vt > 0.0f) {
		if (e12_vt < e12_sy)
			xp_lv(1, 0.0f, 0.03f);
		return;
	}
	if (!e12_left) {
		e12_left = 3 + rndi(4);
		e12_vt = every * (0.7f + 0.6f * rnd());
		e12_sy = 99.0f;
		xp_lv(1, 0.0f, 0.03f);
		return;
	}
	e12_left--;
	const float dur = 0.18f + 0.27f * rnd(), f = 160.0f + 80.0f * rnd();
	xp_p(1, V_F0, f, 0.0f);
	xp_p(1, V_F0, f * 0.8f, dur);
	xp_p(1, V_VW, (float)rndi(4), 0.04f);
	xp_lv(1, 1.0f, 0.006f);
	e12_vt = dur + 0.05f + 0.1f * rnd();
	e12_sy = e12_vt - dur;
}
static void x12_tick(float dt)
{
	const float u = xp_u;
	switch (xp_s) {
	case 0:                                   /* the hum, driven harder */
		if (xp_new) { xp_lv(0, 1.0f, 10.0f); xp_p(0, T_DR, 6.0f, 28.0f); xp_p(0, T_FC, 600.0f, 28.0f); }
		break;
	case 1:                                   /* the throb: chopped, faster, harder; the static under it */
		if (xp_new) {
			xp_p(0, T_DP, 0.9f, 20.0f); xp_p(0, T_RT, 6.0f, 38.0f); xp_p(0, T_DR, 14.0f, 38.0f); xp_p(0, T_FC, 1500.0f, 38.0f);
		}
		if (XP_AT(10.0f)) xp_lv(2, 0.5f, 8.0f);
		break;
	case 2:                                   /* the feedback: a squeal wandering; sheet metal struck */
		if (xp_new) { xp_p(0, T_SQ, 0.4f, 6.0f); gl_dist(GD_CHEBYSHEV, 2, 2); }
		e12_st -= dt;
		if (e12_st <= 0.0f) { xp_p(0, T_SF, 1200.0f + 2300.0f * rnd(), 0.3f + 0.8f * rnd()); e12_st = 0.4f + 1.1f * rnd(); }
		e12_nt -= dt;
		if (e12_nt <= 0.0f) { xp_h(9, 0.92f, 0.0f); xp_h(6, 0.85f, 0.0f); xp_h(10 + rndi(2), 0.8f, 0.02f); e12_nt = 2.0f + 4.0f * rnd(); }
		break;
	case 3:                                   /* the address: shouted, into the slapback */
		e12_shout(dt, 5.5f);
		e12_st -= dt;
		if (e12_st <= 0.0f) { xp_p(0, T_SF, 1200.0f + 2300.0f * rnd(), 0.3f + 0.8f * rnd()); e12_st = 0.4f + 1.1f * rnd(); }
		break;
	case 4:                                   /* overload: everything up, the throb racing */
		if (xp_new) {
			xp_p(0, T_RT, 12.0f, 26.0f); xp_p(0, T_DR, 22.0f, 10.0f); xp_p(0, T_SQ, 0.55f, 4.0f);
			xp_lv(2, 0.75f, 6.0f); xp_p(2, N_CR, 3.0f, 0.0f); gl_dist(GD_CHEBYSHEV, 4, 2);
		}
		e12_shout(dt, 2.5f);
		e12_st -= dt;
		if (e12_st <= 0.0f) { xp_p(0, T_SF, 1500.0f + 2500.0f * rnd(), 0.2f + 0.4f * rnd()); e12_st = 0.25f + 0.6f * rnd(); }
		e12_nt -= dt;
		if (e12_nt <= 0.0f) { xp_h(9, 0.95f, 0.0f); xp_h(6, 0.9f, 0.0f); xp_h(0, 0.9f, 0.0f); e12_nt = 0.8f + 2.0f * rnd(); }
		break;
	case 5:                                   /* cut: nothing; then the hum alone, going */
		if (xp_new) {
			xp_lv(0, 0.0f, 0.002f); xp_lv(1, 0.0f, 0.002f); xp_lv(2, 0.0f, 0.002f);
			gl_dist(0, 0, 0);
		}
		if (XP_AT(1.5f)) {
			xp_p(0, T_DP, 0.0f, 0.0f); xp_p(0, T_DR, 3.0f, 0.0f); xp_p(0, T_SQ, 0.0f, 0.0f); xp_p(0, T_FC, 400.0f, 0.0f);
			xp_lv(0, 0.7f, 0.4f);
		}
		if (XP_AT(2.5f)) xp_lv(0, 0.0f, 9.0f);
		break;
	}
	(void)u;
}

/* ---------------- 13 Scrap ---------------- */
static const float S13[] = {25, 40, 35, 30, 25, 5};
static float e13_nt, e13_kb, e13_kt, e13_tt;
static void e13_tex(int ch, int t)
{
	XD[ch].mode = 0;
	for (int k = 0; k < 16; k++) {
		XD[ch].p[k] = XD[ch].pt[k] = 0.0f;
		XD[ch].pk[k] = 1.0f;
	}
	xp_p(ch, N_CR, 1.0f, 0.0f);
	xp_p(ch, N_RS, 0.2f, 0.0f);
	xp_p(ch, N_FC, 5000.0f, 0.0f);
	float lv = 0.55f;
	switch (t) {
	case 0: xp_p(ch, N_WH, 1.0f, 0); xp_p(ch, N_FC, 2000.0f + 4000.0f * rnd(), 0); xp_p(ch, N_RS, 0.3f, 0); xp_p(ch, N_DR, 6.0f, 0); break;       /* roar */
	case 1: xp_p(ch, N_CD, 200.0f + 1800.0f * rnd(), 0); xp_p(ch, N_CL, 1.0f, 0); XD[ch].mode = 2; xp_p(ch, N_FC, 1000.0f, 0); xp_p(ch, N_DR, 2.0f, 0); lv = 0.7f; break;   /* crackle */
	case 2: xp_p(ch, N_MT, 1.0f, 0); xp_p(ch, N_M1, 1000.0f + 2000.0f * rnd(), 0); xp_p(ch, N_M2, 1100.0f + 2600.0f * rnd(), 0);
		XD[ch].mode = 1; xp_p(ch, N_FC, 2000.0f, 0); xp_p(ch, N_RS, 0.7f, 0); xp_p(ch, N_DR, 8.0f, 0); lv = 0.45f; break;                         /* screech */
	case 3: xp_p(ch, N_CH, 1.0f, 0); xp_p(ch, N_CF, 80.0f + 820.0f * rnd(), 0); xp_p(ch, N_FB, 0.6f + 0.8f * rnd(), 0); xp_p(ch, N_DR, 4.0f, 0);
		xp_p(ch, N_CR, 4.0f, 0); XD[ch].mode = 3; lv = 0.5f; break;                                                                               /* chaos */
	case 4: xp_p(ch, N_WH, 0.7f, 0); XD[ch].mode = 1; xp_p(ch, N_RS, 0.97f, 0); xp_p(ch, N_FC, 300.0f + 3000.0f * rnd(), 0);
		xp_p(ch, N_FC, 300.0f + 3000.0f * rnd(), 0.3f + 0.6f * rnd()); xp_p(ch, N_DR, 10.0f, 0); lv = 0.45f; break;                              /* a sweep, screaming */
	case 5: xp_p(ch, N_BR, 1.0f, 0); xp_p(ch, N_FC, 300.0f, 0); xp_p(ch, N_RS, 0.5f, 0); xp_p(ch, N_DR, 12.0f, 0); lv = 0.7f; break;               /* rumble */
	case 6: xp_p(ch, N_WH, 0.8f, 0); xp_p(ch, N_CR, 8.0f + 16.0f * rnd(), 0); xp_p(ch, N_BT, 3.0f + 2.0f * rnd(), 0); xp_p(ch, N_DR, 3.0f, 0); XD[ch].mode = 3; lv = 0.4f; break;   /* crushed */
	case 7: xp_p(ch, N_WH, 1.0f, 0); xp_p(ch, N_FC, 4000.0f, 0); xp_p(ch, N_DR, 6.0f, 0); xp_p(ch, N_GR, 12.0f + 28.0f * rnd(), 0); break;         /* stutter */
	default: lv = 0.0f; break;                                                                                                                 /* silence */
	}
	xp_lv(ch, lv, 0.002f);
}
static void x13_init(void)
{
	xp_secs(S13, 6);
	e13_nt = e13_kb = e13_kt = e13_tt = 0.0f;
	xp_p(3, T_F, 36.0f, 0.0f); xp_p(3, T_DT, 1.02f, 0.0f); xp_p(3, T_DR, 10.0f, 0.0f); xp_p(3, T_FC, 250.0f, 0.0f);
	xp_p(3, T_SUB, 1.0f, 0.0f); xp_p(3, T_SF, 2000.0f, 0.0f);
	xp_lv(3, 0.0f, 0.0f);
}
static void x13_tick(float dt)
{
	static const float MEAN[6] = {1.2f, 0.6f, 0.7f, 0.15f, 2.5f, 0.08f};
	const float m = MEAN[xp_s < 6 ? xp_s : 0];
	if (xp_new)
		gl_dist(GD_XOR, xp_s == 2 ? 2 : xp_s == 3 ? 1 : 0, 1);
	e13_nt -= dt;
	if (e13_nt <= 0.0f) {                     /* a cut: one device or both to a new texture */
		const int w = rndi(3);
		const int t = rnd() < (xp_s == 4 ? 0.0f : 0.07f) ? 8 : xp_s == 4 ? (rnd() < 0.5f ? 5 : 4) : xp_s == 2 ? (rnd() < 0.5f ? 6 : rndi(8)) : rndi(8);
		if (w != 1) e13_tex(0, t);
		if (w != 0) e13_tex(1, rnd() < 0.5f ? t : rndi(9));
		e13_nt = -m * 0.6931f * flog2(1.0f - 0.98f * rnd()) + 0.03f;
		if (rnd() < 0.15f) {                  /* the throb's rumble or squeal now and then */
			xp_p(3, T_SQ, rnd() < 0.5f ? 0.5f : 0.0f, 0.0f);
			xp_p(3, T_SF, 900.0f + 2600.0f * rnd(), 0.0f);
			xp_lv(3, rnd() < 0.6f ? 0.6f : 0.0f, 0.003f);
		}
	}
	if (xp_s == 1 || xp_s == 3) {             /* scrap metal, in bursts */
		e13_tt -= dt;
		if (e13_tt <= 0.0f) {
			e13_kb = 0.2f + 0.8f * rnd();
			e13_tt = 1.0f + 3.0f * rnd();
		}
		if (e13_kb > 0.0f) {
			e13_kb -= dt;
			e13_kt -= dt;
			if (e13_kt <= 0.0f) {
				static const uint8_t LN[8] = {9, 10, 11, 12, 13, 3, 2, 4};
				xp_h(LN[rndi(8)], 0.5f + 0.45f * rnd(), 0.0f);
				e13_kt = 0.02f + 0.07f * rnd();
			}
		}
	}
	if (xp_s == 5 && xp_u > 4.95f)
		for (int c = 0; c < GL_NCH; c++)
			xp_lv(c, 0.0f, 0.002f);
}

/* ---------------- 14 Wall ---------------- */
static const float S14[] = {170};
static float e14_nt;
static void x14_init(void)
{
	xp_secs(S14, 1);
	XD[0].mode = 0;
	xp_p(0, N_BR, 1.0f, 0); xp_p(0, N_WH, 0.35f, 0); xp_p(0, N_FC, 5000.0f, 0); xp_p(0, N_RS, 0.25f, 0); xp_p(0, N_DR, 14.0f, 0); xp_p(0, N_CR, 1.0f, 0);
	XD[1].mode = 2;
	xp_p(1, N_CD, 3000.0f, 0); xp_p(1, N_CL, 1.0f, 0); xp_p(1, N_WH, 0.2f, 0); xp_p(1, N_FC, 2500.0f, 0); xp_p(1, N_DR, 4.0f, 0); xp_p(1, N_CR, 3.0f, 0);
	xp_p(2, T_F, 38.0f, 0); xp_p(2, T_DT, 1.01f, 0); xp_p(2, T_DR, 9.0f, 0); xp_p(2, T_FC, 180.0f, 0); xp_p(2, T_SUB, 1.0f, 0);
	xp_lv(0, 0.0f, 0.0f);
	xp_lv(1, 0.0f, 0.0f);
	xp_lv(2, 0.0f, 0.0f);
	e14_nt = 0.0f;
}
static void x14_tick(float dt)
{
	if (xp_new) {
		xp_lv(0, 0.62f, 0.04f);
		xp_lv(1, 0.3f, 0.04f);
		xp_lv(2, 0.55f, 0.04f);
	}
	e14_nt -= dt;
	if (e14_nt <= 0.0f) {                     /* the wall never still: its grain shifting a little */
		const float t = 3.0f + 3.0f * rnd();
		xp_p(0, N_FC, 5000.0f * (0.85f + 0.3f * rnd()), t);
		xp_p(0, N_DR, 14.0f * (0.9f + 0.2f * rnd()), t);
		xp_p(1, N_CD, 3000.0f * (0.7f + 0.6f * rnd()), t);
		xp_p(1, N_FC, 2500.0f * (0.8f + 0.4f * rnd()), t);
		e14_nt = 2.0f + 2.0f * rnd();
	}
}

/* ================================================================ the album */

static void (*const XP_INIT[XP_N])(void) = {x1_init, x2_init, x3_init, x4_init, x5_init, x6_init, x7_init,
                                            x8_init, x9_init, x10_init, x11_init, x12_init, x13_init, x14_init};
static void (*const XP_TICK[XP_N])(float dt) = {x1_tick, x2_tick, x3_tick, x4_tick, x5_tick, x6_tick, x7_tick,
                                                x8_tick, x9_tick, x10_tick, x11_tick, x12_tick, x13_tick, x14_tick};
/* each piece's devices, a channel each (on the Haze voice), and its Kit's channel (255 none) */
static const uint8_t XP_DEVS[XP_N][GL_NCH] = {
	{XD_SHEP, XD_SHEP, 0, 0}, {XD_EAR, 0, 0, 0}, {0, 0, 0, 0}, {XD_GLISS, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {XD_JI, 0, 0, 0},
	{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, XD_VOX}, {XD_THROB, XD_VOX, XD_NOISE, 0}, {XD_NOISE, XD_NOISE, 0, XD_THROB},
	{XD_NOISE, XD_NOISE, XD_THROB, 0}};
static const uint8_t XP_KIT[XP_N] = {255, 255, 255, 255, 0, 255, 255, 0, 0, 3, 0, 3, 2, 255};

/* the piece from its start: its clock, its devices, its effects */
static void xp_begin(void)
{
	xp_fx_clear();
	memset(XD, 0, sizeof XD);
	memset(xp_q, 0, sizeof xp_q);
	for (int c = 0; c < GL_NCH; c++) {
		XD[c].nz = 0x9E3779B9u * (uint32_t)(c + 1) ^ rnd32();
		XD[c].gk = XD[c].ak = 1.0f;
		for (int k = 0; k < 16; k++)
			XD[c].pk[k] = 1.0f;
	}
	xp_s = 0;
	xp_u = xp_t = xp_ot = 0.0f;
	xp_new = 1;
	xp_over = 0;
	xp_kc = XP_KIT[xp_x - 1];
	XP_INIT[xp_x - 1]();
}
/* each track's level in dB, measured: the album at about -23.5 dB, the noisiest a dB under (brightness sounds louder) */
static const float XP_TRIM[XP_N] = {2.9f, -0.6f, -4.9f, -0.8f, -0.3f, -1.9f, 9.2f, -4.4f, -0.6f, -0.5f, -2.4f, -4.9f, -6.0f, -5.4f};
static void xp_setup(void)
{
	xp_trim = fexp2(XP_TRIM[xp_x - 1] * (1.0f / 6.0206f));
	for (int c = 0; c < GL_NCH; c++)
		xp_dv[c] = XP_DEVS[xp_x - 1][c];
	xp_done = 0;
	xp_begin();
}
static void xp_leave(void)
{
	xp_fx_clear();
	for (int c = 0; c < GL_NCH; c++)
		xp_dv[c] = 0;
}
static void xp_fresh(void)
{
	if (xp_x)
		xp_setup();
}
static void xp_finish(void)
{
	xp_over = 1;
	xp_ot = 0.0f;
	xp_done = (uint8_t)(xp_done + 1u);
	for (int c = 0; c < GL_NCH; c++)
		if (xp_dv[c])
			xp_lv(c, 0.0f, xp_x == 14 ? 0.008f : 0.08f);
}
/* each control tick: the notes waiting; the clock; the section; the piece's own tick */
static void xp_tick(float dt)
{
	for (int i = 0; i < 48; i++)
		if (xp_q[i].t > 0.0f) {
			xp_q[i].t -= dt;
			if (xp_q[i].t <= 0.0f) {
				xp_q[i].t = 0.0f;
				if (playing)
					wm_note(&CH[xp_q[i].ch], xp_q[i].ch, xp_q[i].note, clampf(xp_q[i].vel, 0.03f, 1.0f), xp_q[i].gate, xp_q[i].how);
			}
		}
	if (!playing)
		return;
	if (xp_over) {                            /* ended: four seconds' quiet, then again */
		xp_ot += dt;
		if (xp_ot > 4.0f)
			xp_begin();
		return;
	}
	const float sdt = dt * speed;
	xp_t += sdt;
	xp_u += sdt;
	while (xp_u >= xp_dur[xp_s]) {
		xp_u -= xp_dur[xp_s];
		xp_s++;
		xp_new = 1;
		if (xp_s >= xp_ns) {
			xp_s = (uint8_t)(xp_ns - 1);
			xp_finish();
			return;
		}
	}
	XP_TICK[xp_x - 1](sdt);
	xp_new = 0;
}

/* (for a page: 0 which piece, 1 to 14, or 0; 1 the section; 2 the sections; 3 seconds into the piece
 * (tenths); 4 times it has ended; 5 seconds into the section (tenths); 6 its length (tenths); 7 over) */
int gl_xp_info(int k)
{
	switch (k) {
	case 0: return xp_x;
	case 1: return xp_x ? xp_s : 0;
	case 2: return xp_x ? xp_ns : 0;
	case 3: return (int)(xp_t * 10.0f);
	case 4: return xp_done;
	case 5: return (int)(xp_u * 10.0f);
	case 6: {
		float t = 0.0f;
		for (int s = 0; s < xp_ns; s++)
			t += xp_dur[s];
		return xp_x ? (int)(t * 10.0f) : 0;
	}
	case 7: return xp_over;
	default: return 0;
	}
}
/* (section s: 0 its start, 1 its length, tenths of a second; -1 none) */
int gl_xp_sec(int s, int what)
{
	if (!xp_x || (unsigned)s >= (unsigned)xp_ns)
		return -1;
	float t = 0.0f;
	for (int k = 0; k < s; k++)
		t += xp_dur[k];
	return what == 0 ? (int)(t * 10.0f + 0.5f) : what == 1 ? (int)(xp_dur[s] * 10.0f + 0.5f) : -1;
}
