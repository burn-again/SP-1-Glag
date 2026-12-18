/* ll_gv.h: v12, Glag's eight voices as Glag runs them (included by ll_synth.c, after slot).
 *
 * Every number here is Glag's, from its source (glag_engine.c, glag_new.h, glag_new2.h in the
 * Glag tree); the comment by each says where. What is the page's own, not Glag's, says so.
 *
 * How Glag runs a voice, and so how these run:
 *  - control once a sub-block (1 ms): the envelope, the pitch, the filter's coefficients; the
 *    level and the FM index ramp linearly across the next millisecond (glag_engine.c ramp(),
 *    1290; ainc = (a - amp) * ctl_inv)
 *  - the voice rendered at 24 kHz, half the output rate (glag_engine.c:80 VOICE_HALF 1, :98 VSR)
 *  - brought up to 48 kHz by Glag's 12-tap half-band (glag_engine.c:5372-5375, used at 5874):
 *    "27 dB down by 15 kHz and 42 by 16"; that, and each voice's own filter, is all the
 *    low-pass Glag puts on a voice. It has no filter after the voices (chan_render, ~5729-5800:
 *    pump, pan and the sends only). So these bypass the page's own per-note filter.
 *
 * The knobs (Glag's per-channel TONE, LENGTH, CHARACTER) are fixed, each voice's from one of
 * Glag's own pieces (glag_engine.c's preset table; the nine numbers per channel are ACTIVITY,
 * TONE, LENGTH, REGISTER, ECHO, VERB, PAN, CHARACTER, LEVEL, glag_engine.h:68). Glag's eff_tone
 * (glag_engine.c:869) adds a section's arc and the register to TONE as a piece plays: not here.
 */

#define GV_SR 24000.0f                  /* glag_engine.c:98, VSR at VOICE_HALF 1 */
#define GV_DT 0.001f                    /* the page's control step, Glag's sub-block */
#define GV_IDX_TOP (0.42f * GV_SR)      /* glag_engine.c:1276, 10 kHz at half rate */
enum { GST_IDLE, GST_ATT, GST_DEC, GST_REL };

/* the knobs: TONE, LENGTH, CHARACTER (0..1), and the piece they come from */
typedef struct { float tone, len, chr; } gv_knobs;
static const gv_knobs GV_K[NT] = {
	[T_MBOX]    = {0.55f, 0.55f, 0.40f},  /* "Paper Cathedral", glag_engine.c:6760, ch 2 */
	[T_BREATH]  = {0.45f, 0.70f, 0.55f},  /* "Wind Harp", glag_engine.c:6775, ch 1 */
	[T_FLUTE]   = {0.45f, 0.50f, 0.50f},  /* "Wobble Room", glag_engine.c:6227, ch 3 */
	[T_RIBBON]  = {0.45f, 0.55f, 0.25f},  /* "Lab Ribbon", glag_engine.c:6613, ch 1 */
	[T_SHIMMER] = {0.50f, 0.60f, 0.50f},  /* "Rain City", glag_engine.c:6160, ch 4 */
	[T_ORGAN]   = {0.40f, 0.50f, 0.55f},  /* "Soft Machines", glag_engine.c:6816, ch 3 */
	[T_FUNK]    = {0.40f, 0.35f, 0.25f},  /* "Shibuya, 5 PM" (city pop), glag_engine.c:6966, ch 2 */
	[T_UPR]     = {0.30f, 0.85f, 0.10f},  /* "Rain Window" (noir), glag_engine.c:6868, ch 3 */
};

/* the page's mix level for each (not Glag's: Glag's channel LEVEL and mixer are not ported), set
 * so each voice's loudest 50 ms is as loud as v11's was, keeping the harbors' balance */
static const float GV_MIX[NT] = {
	[T_MBOX] = 0.278f, [T_BREATH] = 0.612f, [T_FLUTE] = 0.292f, [T_RIBBON] = 0.540f,
	[T_SHIMMER] = 0.214f, [T_ORGAN] = 1.98f, [T_FUNK] = 0.524f, [T_UPR] = 1.538f,
};

/* Glag's own helpers, copied */
static inline float gv_dcoef(float t)   /* glag_engine.c:103: -60 dB over t s, applied each ms */
{
	return p2(-9.9658f * GV_DT / t);
}
static float gv_log2(float x)           /* glag_engine.c:106 flog2 */
{
	union { float f; int32_t i; } u;
	u.f = x;
	float e = (float)(((u.i >> 23) & 255) - 128);
	u.i = (u.i & 0x007FFFFF) | 0x3F800000;
	float m = u.f;
	return e + (-0.34484843f * m + 2.02466578f) * m - 0.67487759f;
}
static inline float gv_expmap(float v, float lo, float hi)   /* glag_engine.c:116 */
{
	return lo * p2(v * gv_log2(hi / lo));
}
/* glag_engine.c:1281 idx_cap: an FM index (radians) kept so its partials stay under 10 kHz
 * (Carson, plus a sideband to spare); fc the carrier's Hz, fm the modulator's */
static inline float gv_idx_cap(float fc, float fm, float i)
{
	if (fm < 1.0f)
		return i;
	float cap = (GV_IDX_TOP - fc) / fm - 2.0f;
	cap = cap > 0.0f ? cap : 0.0f;
	return i < cap ? i : cap;
}
static inline float gv_noise(uint32_t *r)   /* glag_new.h:204 nb_noise */
{
	uint32_t x = *r ? *r : 0x1234567u;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	*r = x;
	return (float)(int32_t)x * (1.0f / 2147483648.0f);
}
/* Glag's sine: a 4096-point table read by the phase's top bits, no interpolation
 * (glag_engine.c:20-24, SIN[ph >> TBL_SHIFT]); here the phase in turns, its floor's bin (v12b:
 * was the page's polynomial sine, half of every voice's cost on the M4F model) */
#ifdef LL_LEAN
/* (lean: Glag's own table, filled by gl_init before this; 16 KB saved) */
const float *gl_sin_tab(void);
static const float *GV_SIN;
static void gv_init(void) { GV_SIN = gl_sin_tab(); }
#else
static float GV_SIN[4096];
static void gv_init(void)
{
	for (int i = 0; i < 4096; i++)
		GV_SIN[i] = ll_sin_turns((float)i * (1.0f / 4096.0f));
}
#endif
static inline float gv_sin(float t)
{
	return GV_SIN[(int32_t)(t * 4096.0f + 1048576.0f) & 4095];   /* (t > -256 turns) */
}
/* and Glag's phase: 32 bits a turn, stepped by an integer add, its top 12 bits the bin (the
 * oscillators of every voice read by a table; a modulation in turns added as Glag adds it,
 * (uint32_t)(int32_t)(m * 2^32), here wrapped to a turn first) */
static inline float gv_sq(uint32_t q) { return GV_SIN[q >> 20]; }
static inline uint32_t gv_inc(float turns) { return (uint32_t)(turns * 4294967296.0f); }   /* (0 <= turns < 1) */
static inline uint32_t gv_turn(float m)
{
	m -= (float)(int32_t)m;
	return (uint32_t)(int32_t)(m * 2147483647.0f) << 1;
}

/* glag_new.h:225 band_set: a two-pole band at hz, bw Hz wide; *g its gain for a level peak */
static void gv_band_set(float hz, float bw, float *a, float *b, float *g)
{
	const float w = clampf(hz, 20.0f, 0.45f * GV_SR) * (1.0f / GV_SR);   /* (in turns) */
	const float r = p2(-1.4427f * 3.1416f * bw / GV_SR);
	const float cw = gv_sin(w + 0.25f), c2 = 2.0f * cw * cw - 1.0f;
	*a = 2.0f * r * cw;
	*b = r * r;
	float q = 1.0f - 2.0f * r * c2 + r * r, y = 1.0f;
	q = q > 0.0f ? q : 0.0f;
	for (int it = 0; it < 6; it++)
		y = 0.5f * (y + q / y);
	*g = (1.0f - r) * y;
}
/* glag_engine.c:5375, the half-band's taps */
static const float GV_HB[6] = {0.619623f, -0.166023f, 0.062933f, -0.021032f, 0.004843f, -0.000343f};

/* Glag's global LFOs (glag_engine.c:5238-5239): the vibrato 5.1 Hz, the tremolo 7.3 Hz; and the
 * organ's Leslie, (0.75 + 0.3 CHARACTER) Hz (glag_new.h:495), in turns */
static float gv_vib, gv_trem, gv_les, gv_l0;   /* (gv_l0: sin of the Leslie, this block) */

static inline int gv_is(int t, int kind)
{
	return (t >= T_MBOX && t <= T_FUNK) || (t == T_UPR && (kind == K_BASS || kind == K_ARPBASS));
}

/* a new note on Glag voice t: Glag's nv_trigger (glag_engine.c:933) and each voice's trigger.
 * len: the page's note length (its own players decide it; see each voice for how it is used).
 * att_add: the page's own slower attacks (the time rocker, the monolith's), added to Glag's */
static void gv_start(slot *s, int t, float midi, float len, float att_add, int echo)
{
	const gv_knobs K = GV_K[t];
	s->gv = t;
	s->gst = GST_ATT;
	s->genv = 0.0f;
	s->gmenv = 1.0f;                     /* nv_trigger: menv = 1 */
	s->gamp = s->gainc = 0.0f;
	s->gidx = s->giinc = s->gidx2 = s->gfb = 0.0f;   /* "the index starts from nothing" */
	s->gt = 0.0f;
	s->gbend = 0.0f;
	s->gf1 = s->gf2 = s->gf3 = s->gf4 = 0.0f;
	s->gp1 = s->gp2 = s->gp3 = 0.0f;
	s->gq1 = s->gq2 = s->gq3 = 0u;
	s->gth = 1.0f;
	s->gfast = 0;
	s->gecho = echo;
	s->gatt = att_add;
	s->gnz = rng | 1u;
	for (int i = 0; i < 11; i++)
		s->ghb[i] = 0.0f;
	for (int i = 0; i < 48; i++)
		s->gbuf[i] = 0.0f;
	s->gvk = 1.0f;
	s->ghold = 1e9f;
	switch (t) {
	case T_MBOX:
		s->gvk = 1.35f;                  /* glag_engine.c:2493: vel * 1.35 (not the flute or breath) */
		break;
	case T_BREATH:
		/* glag_engine.c:2484: "its loop never past D5: above, a breath turns shrill", and the
		 * top of it softer */
		while (midi > 74.0f)
			midi -= 12.0f;
		s->gvk = clampf(1.0f - (midi - 67.0f) * 0.03f, 0.8f, 1.0f);
		s->ghold = gv_expmap(K.len, 0.8f, 7.0f);   /* (the hold: as the flute's, below) */
		if (len < s->ghold)
			s->ghold = len;
		break;
	case T_FLUTE:
		/* glag_engine.c:2495: the hold expmap(LENGTH, 0.8, 7) s. The page's: its note's length,
		 * never longer than Glag's */
		s->ghold = gv_expmap(K.len, 0.8f, 7.0f);
		if (len < s->ghold)
			s->ghold = len;
		break;
	case T_SHIMMER:
		/* glag_engine.c:2453-2458: a swoop up into the note (3 semitones), vel * 1.15; its echo
		 * an octave up, vel * 0.55, a dotted eighth later, bent 2 (3453-3460) */
		s->gbend = echo ? -2.0f : -3.0f;
		s->gvk = echo ? 1.0f : 1.15f;
		break;
	case T_RIBBON:
		/* ribbon_blow (glag_engine.c:2051): hold the phrase's gate, "blown hard: a touch sharp
		 * for an instant" (+0.18), gliding to the note (ribbon_control 2165: 0.06 s). The gate:
		 * the page's note length */
		s->ghold = len;
		s->gbend = 0.18f;
		break;
	case T_ORGAN:
		/* held_control (glag_new.h:488): held while the chord is; the page's: its note's length */
		s->ghold = len;
		break;
	case T_FUNK:
		/* glag_engine.c:2645: held expmap(LENGTH, 0.07, 0.6) s, whatever the page's length */
		s->ghold = gv_expmap(K.len, 0.07f, 0.6f);
		break;
	case T_UPR:
		/* upright_step (glag_new2.h:631): held 3.6 or 1.8 beats; the page's: its note's length */
		s->ghold = len;
		break;
	}
	s->gnote = midi;
}

/* the finger on the string: glag_new2.h:549, the last note stopped (released over 0.08 s). The
 * page uses it wherever a part stops its last note for a new one */
static void gv_stop(slot *s)
{
	if (s->gst != GST_IDLE) {
		s->gst = GST_REL;
		s->gfast = 1;
	}
}

/* the 24 kHz half-band up to 48 kHz (glag_engine.c:5874-5885) */
static void gv_up(slot *s, const float *x24)
{
	float w[11 + 24];
	for (int i = 0; i < 11; i++)
		w[i] = s->ghb[i];
	for (int i = 0; i < 24; i++)
		w[11 + i] = x24[i];
	for (int i = 0; i < 24; i++) {
		const float *a = w + i;
		s->gbuf[2 * i] = GV_HB[0] * (a[5] + a[6]) + GV_HB[1] * (a[4] + a[7]) + GV_HB[2] * (a[3] + a[8]) +
			GV_HB[3] * (a[2] + a[9]) + GV_HB[4] * (a[1] + a[10]) + GV_HB[5] * (a[0] + a[11]);
		s->gbuf[2 * i + 1] = a[6];
	}
	for (int i = 0; i < 11; i++)
		s->ghb[i] = w[24 + i];
}

/* the attack and release shared by the held voices: linear up over att, then hold, then -60 dB
 * over rel (or the finger's 0.08 s) */
static void gv_held_env(slot *s, float att, float rel)
{
	if (s->gst == GST_ATT) {
		s->genv += GV_DT / att;
		if (s->genv >= 1.0f) {
			s->genv = 1.0f;
			s->gst = GST_DEC;
		}
	} else if (s->gst == GST_DEC) {
		s->ghold -= GV_DT;
		if (s->ghold <= 0.0f)
			s->gst = GST_REL;
	} else if (s->gst == GST_REL) {
		s->genv *= gv_dcoef(s->gfast ? 0.08f : rel);
		if (s->genv < 0.0005f) {
			s->genv = 0.0f;
			s->gst = GST_IDLE;
		}
	}
}
/* nv_perc (glag_engine.c:1313): attack att, decay -60 dB over dec; the modulation's over mdec */
static void gv_perc_env(slot *s, float att, float dec, float mdec)
{
	if (s->gst == GST_ATT) {
		s->genv += GV_DT / att;
		if (s->genv >= 1.0f) {
			s->genv = 1.0f;
			s->gst = GST_DEC;
		}
	} else if (s->gst == GST_DEC || s->gst == GST_REL) {
		s->genv *= gv_dcoef(s->gfast ? 0.08f : dec);
		if (s->genv < 0.0005f) {
			s->genv = 0.0f;
			s->gst = GST_IDLE;
		}
	}
	s->gmenv *= gv_dcoef(mdec);
}
static inline void gv_ramp(slot *s, float a, float idx)
{
	s->gainc = (a - s->gamp) * (1.0f / 24.0f);
	s->giinc = (idx - s->gidx) * (1.0f / 24.0f);
}

/* one millisecond of voice: control (Glag's), then 24 samples at 24 kHz, then up to 48 kHz.
 * vel: the note's level (Glag's vel; the page's, which its parts may set after the note) for
 * the voices whose filter follows it. Returns 0 once the voice is silent */
static int gv_block(slot *s, float vel, int k)
{
	const gv_knobs K = GV_K[s->gv];
	const float tone = K.tone, chr = K.chr, len = K.len;
	float x[24];
	float a = 0.0f;
	s->gt += GV_DT;
	switch (s->gv) {
	case T_MBOX: {
		/* glag_new.h:309 mbox_control, :333 mbox_render */
		gv_perc_env(s, 0.004f + s->gatt, gv_expmap(len, 0.5f, 4.0f), 0.4f);
		const float hz = mtof(s->gnote);
		const float kt = clampf(p2(-(s->gnote - 48.0f) * (1.0f / 24.0f)), 0.2f, 1.0f);
		const float fk = (0.3f * tone + 0.08f) * kt;
		const float fq = 1.0f - p2(-1.4427f * 6.2832f * (1200.0f + 2800.0f * tone) / GV_SR);
		const float tilt = clampf(1.0f - (s->gnote - 60.0f) * 0.02f, 0.55f, 1.0f);
		a = s->genv * s->gvk;
		gv_ramp(s, a, 0.0f);
		const float l2 = s->gmenv * fk, l3 = s->gmenv * s->gmenv * fk * 0.5f;
		const float i1 = hz * (1.0f / GV_SR);
		const uint32_t q1 = gv_inc(i1), q2 = gv_inc(i1 * 2.756f), q3 = gv_inc(i1 * 5.404f);
		float y = s->gf1, amp = s->gamp;
		for (int j = 0; j < 24; j++) {
			y += fq * ((gv_sq(s->gq1) + l2 * gv_sq(s->gq2) + l3 * gv_sq(s->gq3)) - y);
			x[j] = y * amp * tilt;
			s->gq1 += q1;
			s->gq2 += q2;
			s->gq3 += q3;
			amp += s->gainc;
		}
		s->gf1 = y;
		s->gamp = amp;
		break;
	}
	case T_BREATH: {
		/* glag_new.h:359 breath_control, :395 breath_render */
		gv_held_env(s, 0.06f + 0.4f * (1.0f - tone) + s->gatt, 0.3f + 1.5f * len);
		const float hz = mtof(s->gnote);
		float ba, bb, g;
		gv_band_set(hz, hz / (60.0f - 50.0f * chr), &ba, &bb, &g);
		g = g * 3.2f / (1.0f + 2.0f * (1.0f - chr));       /* "a narrow band passes less noise" */
		const float sn = 0.35f * (1.0f - chr);              /* the sine under it */
		a = s->genv * s->gvk * 1.2f;
		gv_ramp(s, a, 0.0f);
		const uint32_t q1 = gv_inc(hz * (1.0f / GV_SR));
		float y1 = s->gf1, y2 = s->gf2, amp = s->gamp;
		for (int j = 0; j < 24; j++) {
			const float y = ba * y1 - bb * y2 + g * gv_noise(&s->gnz);
			y2 = y1;
			y1 = y;
			x[j] = (y + sn * gv_sq(s->gq1)) * amp;
			s->gq1 += q1;
			amp += s->gainc;
		}
		s->gf1 = y1; s->gf2 = y2; s->gamp = amp;
		break;
	}
	case T_FLUTE: {
		/* glag_engine.c:3293 (control), :4318 (render) */
		gv_held_env(s, 0.4f + 1.2f * len + s->gatt, 0.6f + 2.0f * len);
		const float hz0 = mtof(s->gnote);
		a = s->genv;
		float fbk = (0.1f + 1.1f * tone) * (0.4f + 0.6f * s->genv);
		const float top = (GV_IDX_TOP / hz0 - 1.0f) * 0.25f;
		fbk = fbk < top ? fbk : (top > 0.0f ? top : 0.0f);
		gv_ramp(s, a, gv_idx_cap(hz0, hz0, fbk));            /* (ramp caps it again, :1292) */
		/* the vibrato, each of its three voices a third of a turn apart (1000000000 / 2^32) */
		const float vib = 1.0f + (0.0015f + 0.006f * chr) * gv_sin(gv_vib + 0.2328306f * (float)(k % 3));
		const uint32_t q1 = gv_inc(hz0 * vib * (1.0f / GV_SR));
		float amp = s->gamp, idx = s->gidx, fb = s->gfb;
		for (int j = 0; j < 24; j++) {
			const float o = gv_sq(s->gq1 + gv_turn(0.15915494f * fb * idx));
			fb = 0.5f * (fb + o);                         /* "the DX7's two-sample average" */
			s->gq1 += q1;
			x[j] = o * amp;
			amp += s->gainc;
			idx += s->giinc;
		}
		s->gamp = amp; s->gidx = idx; s->gfb = fb;
		break;
	}
	case T_SHIMMER: {
		/* glag_engine.c:3449 (control), :1395 nv_render_shimmer */
		gv_perc_env(s, 0.04f + 0.2f * len + s->gatt, gv_expmap(len, 1.5f, 8.0f), 3.0f);
		const float trem = 1.0f - 0.22f * (0.5f + 0.5f * gv_sin(gv_trem));
		const float fbn = s->gidx2;
		s->gbend *= gv_dcoef(0.15f);
		const float vib = 1.0f + 0.004f * gv_sin(gv_vib + 0.25f * (float)(k & 3));
		const float hz = mtof(s->gnote + s->gbend) * vib;
		float I = gv_idx_cap(hz, hz * (1.0f + 2.0f * fbn), (0.3f + 1.8f * tone) * (0.4f + 0.6f * s->gmenv));
		I = gv_idx_cap(hz, hz, I);
		a = s->genv * s->gvk * trem;
		gv_ramp(s, a, I);
		s->gidx2 = (0.4f + 1.4f * chr) * clampf((3000.0f - hz) * (1.0f / 2200.0f), 0.1f, 1.0f);
		const uint32_t q1 = gv_inc(hz * (1.0f / GV_SR));
		const float fk = 0.15915494f * s->gidx2;
		float amp = s->gamp, idx = s->gidx, fb = s->gfb;
		for (int j = 0; j < 24; j++) {
			const float mo = gv_sq(s->gq2 + gv_turn(fb * fk));
			fb = mo;
			x[j] = gv_sq(s->gq1 + gv_turn(0.15915494f * mo * idx)) * amp;
			s->gq1 += q1;
			s->gq2 += q1;
			amp += s->gainc;
			idx += s->giinc;
		}
		s->gamp = amp; s->gidx = idx; s->gfb = fb;
		break;
	}
	case T_RIBBON: {
		/* Glag's default ribbon (glag_engine.c:729, alt_m[GV_RIBBON] = 1): ribbon_control's
		 * subtractive method (2143-2215), rendered by nv_render_ribbon (3746, the LADDER) */
		const float att = 0.05f + 0.12f * len + s->gatt, rel = 0.25f + 0.8f * len;
		if (s->gst == GST_ATT) {
			s->genv += GV_DT / att;
			if (s->genv >= 1.0f) {
				s->genv = 1.0f;
				s->gst = GST_DEC;
			}
		}
		if (s->gst == GST_ATT || s->gst == GST_DEC) {
			s->ghold -= GV_DT;
			if (s->gst == GST_DEC)               /* "the breath giving out: a long note falls away" */
				s->genv += (0.2f - s->genv) * (1.0f - gv_dcoef(1.0f + 2.5f * len));
			if (s->ghold <= 0.0f)
				s->gst = GST_REL;
		} else if (s->gst == GST_REL) {
			s->genv *= gv_dcoef(s->gfast ? 0.08f : rel);
			if (s->genv < 0.0005f) {
				s->genv = 0.0f;
				s->gst = GST_IDLE;
			}
		}
		const float e = s->genv;
		const float late = clampf((s->gt - 0.9f) * (1.0f / 1.2f), 0.0f, 1.0f) * (s->gst == GST_REL ? 0.0f : 1.0f);
		const float vib = 1.0f + 0.0015f * late * gv_sin(gv_vib);
		s->gbend *= gv_dcoef(0.06f);             /* the glide from the blow's +0.18 */
		const float note = s->gnote + s->gbend;
		const float hz = mtof(note) * vib;
		const float harm = 1.15f + (1.0f + 1.4f * tone + 1.6f * chr) * e;
		const float fc = clampf(hz * harm * p2(-(note - 60.0f) * (1.0f / 60.0f)), 1.1f * hz, 3000.0f);
		const float g = clampf(1.0f - p2(-fc * (9.0647f / GV_SR)), 0.005f, 0.8f), q = 0.3f;
		a = e * 0.8f;                            /* GAIN[1] */
		gv_ramp(s, a, 0.0f);
		const float ia = hz * 1.0012f * (1.0f / GV_SR), ib = hz * (1.0f / 1.0012f) * (1.0f / GV_SR);
		float l1 = s->gf1, l2 = s->gf2, l3 = s->gf3, l4 = s->gf4, amp = s->gamp;
		for (int j = 0; j < 24; j++) {
			const float xin = 0.5f * (saw(s->gp1, ia) + saw(s->gp2, ib));
			s->gp1 += ia; s->gp1 -= (float)(int)s->gp1;
			s->gp2 += ib; s->gp2 -= (float)(int)s->gp2;
			const float u = xin - q * l4;
			l1 += g * (u - l1);
			l2 += g * (l1 - l2);
			l3 += g * (l2 - l3);
			l4 += g * (l3 - l4);
			x[j] = l4 * (1.0f + 0.6f * q) * amp;
			amp += s->gainc;
		}
		s->gf1 = l1; s->gf2 = l2; s->gf3 = l3; s->gf4 = l4; s->gamp = amp;
		break;
	}
	case T_ORGAN: {
		/* glag_new.h:488 held_control, :578 held_render */
		gv_held_env(s, 0.012f + s->gatt, 0.08f);
		const float vib = 1.0f + 0.0015f * gv_sin(gv_vib + 0.3333333f * (float)(k % 3)) * gv_sin(gv_les);
		const float hz = mtof(s->gnote) * vib;
		const float d4 = 0.25f + 0.55f * chr, d3 = chr * chr * 0.6f;
		const float d2 = clampf(chr - 0.4f, 0.0f, 0.6f) * (0.5f + 0.8f * tone);
		/* the level: vel (Glag's 0.55, the page's own here) * 0.27, the top softer */
		a = s->genv * 0.27f * clampf(1.0f - (s->gnote - 72.0f) * 0.025f, 0.6f, 1.0f);
		gv_ramp(s, a, 0.0f);
		const uint32_t q1 = gv_inc(hz * (1.0f / GV_SR));
		float amp = s->gamp;
		for (int j = 0; j < 24; j++) {
			const uint32_t p = s->gq1;              /* (glag_new.h:597: sin_u(2u * pc) ...) */
			x[j] = (gv_sq(p) + d4 * gv_sq(2u * p) + d3 * gv_sq(3u * p) + d2 * gv_sq(4u * p)) * amp;
			s->gq1 += q1;
			amp += s->gainc;
		}
		s->gamp = amp;
		break;
	}
	case T_FUNK: {
		/* glag_engine.c:3182 (control), :3714 nv_render_seq */
		const float slap = chr;
		if (s->gst == GST_ATT) {
			s->genv += GV_DT / (0.003f + s->gatt);
			if (s->genv >= 1.0f) {
				s->genv = 1.0f;
				s->gst = GST_DEC;
			}
		} else if (s->gst == GST_DEC) {
			s->genv += (0.7f - s->genv) * (1.0f - gv_dcoef(0.4f));
			s->ghold -= GV_DT;
			if (s->ghold <= 0.0f)
				s->gst = GST_REL;
		} else if (s->gst == GST_REL) {
			s->genv *= gv_dcoef(s->gfast ? 0.08f : 0.12f);
			if (s->genv < 0.0005f) {
				s->genv = 0.0f;
				s->gst = GST_IDLE;
			}
		}
		s->gmenv *= gv_dcoef(0.12f + 0.35f * (1.0f - slap));
		s->gbend *= gv_dcoef(0.12f);
		const float hz = mtof(s->gnote + s->gbend);
		const float q = s->gmenv * vel;          /* (ratio 1: not a ghost) */
		float fc = (120.0f + 700.0f * tone * tone + q * (250.0f + 3200.0f * slap)) * p2((s->gnote - 40.0f) * (1.0f / 24.0f));
		fc = clampf(fc, 1.2f * hz, 5000.0f);
		const float f = 2.0f * gv_sin(0.5f * clampf(fc / GV_SR, 0.0f, 0.16f));   /* 2 sin(pi fc / VSR) */
		const float fq = 1.3f - 0.85f * slap;
		a = s->genv * 0.9f;
		gv_ramp(s, a, 0.0f);
		const float i1 = hz * (1.0f / GV_SR);
		float lo = s->gf1, bp = s->gf2, amp = s->gamp;
		for (int j = 0; j < 24; j++) {
			float pb = s->gp1 + 0.5f;
			pb -= pb >= 1.0f ? 1.0f : 0.0f;
			const float xin = 0.75f * saw(s->gp1, i1) - 0.35f * saw(pb, i1);
			s->gp1 += i1; s->gp1 -= (float)(int)s->gp1;
			lo += f * bp;
			const float hi = xin - lo - fq * bp;
			bp += f * hi;
			bp = clampf(bp, -4.0f, 4.0f);
			x[j] = lo * amp * 1.5f;
			amp += s->gainc;
		}
		s->gf1 = lo; s->gf2 = bp; s->gamp = amp;
		break;
	}
	case T_UPR: {
		/* glag_new2.h:563 upright_control, :601 upright_render */
		if (s->gst == GST_ATT) {
			s->genv += GV_DT / (0.008f + s->gatt);
			if (s->genv >= 1.0f) {
				s->genv = 1.0f;
				s->gst = GST_DEC;
			}
		} else if (s->gst == GST_DEC) {
			s->genv *= gv_dcoef(gv_expmap(len, 1.2f, 5.0f));
			s->ghold -= GV_DT;
			if (s->ghold <= 0.0f || s->genv < 0.0005f)
				s->gst = GST_REL;
		} else if (s->gst == GST_REL) {
			s->genv *= gv_dcoef(s->gfast ? 0.08f : 0.25f);
			if (s->genv < 0.0005f) {
				s->genv = 0.0f;
				s->gst = GST_IDLE;
			}
		}
		s->gmenv *= gv_dcoef(0.25f + 0.3f * tone);     /* "the pluck's brightness" */
		/* "a string plucked hard sits a little sharp for a moment" */
		const float hz = mtof(s->gnote + 0.12f * vel * p2(-s->gt * 18.0f));
		const float h2 = 0.42f + 0.25f * tone, h3 = (0.08f + 0.35f * tone) * (0.3f + 0.7f * s->gmenv);
		const float kt = 1.0f - p2(-1.4427f * 6.2832f * 500.0f / GV_SR);   /* the thump's low-pass */
		a = s->genv * 0.62f;
		gv_ramp(s, a, 0.0f);
		const uint32_t q1 = gv_inc(hz * (1.0f / GV_SR));
		float amp = s->gamp, th = s->gth, y = s->gf1;
		for (int j = 0; j < 24; j++) {
			y += kt * (gv_noise(&s->gnz) * th - y);
			th *= 0.996f;                          /* "the thump: ~20 ms" */
			const uint32_t p = s->gq1;
			x[j] = (gv_sq(p) + h2 * gv_sq(2u * p) + h3 * gv_sq(3u * p) + 1.5f * y) * amp;
			s->gq1 += q1;
			amp += s->gainc;
		}
		s->gamp = amp; s->gth = th; s->gf1 = y;
		break;
	}
	default:
		for (int j = 0; j < 24; j++)
			x[j] = 0.0f;
		s->gst = GST_IDLE;
		break;
	}
	gv_up(s, x);
	/* Glag's: idle once the envelope is done and the level has ramped to nothing */
	return !(s->gst == GST_IDLE && s->gamp < 0.0002f && s->gamp > -0.0002f);
}
