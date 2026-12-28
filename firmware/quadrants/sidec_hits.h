/* SPDX-License-Identifier: MIT
 * Side C's small players, included by sidec.c: four of the light drums' ways of making a sound (drums.c, after Glag's Lich drums) at a key's pitch: a skin, a
 * wooden bar, a rungler and a gendy. The rungler's leaps are octaves and fifths, and the gendy's round is as long as the note's. A place holds one of them, four
 * notes at once, with the level, pan, sends, cuts and shape that a channel of Glag's has. */
enum { T_SKIN, T_BAR, T_RUNG = 12, T_GENDY };        /* (the tuner's numbers) */
#define TV 4
#define TP 3
#define TN 24                           /* samples a ms */
#define TH (TN / 2)
typedef struct {
	uint8_t on, key, stage, note;   /* stage: 0 struck, 1 to 4 a key's: up, down to where it stays, let go */
	int left;
	float f, env, dec, amp, a, lo, ba, last;        /* f: turns a sample */
	union {
		struct { float c[4], r[4], y1[4], y2[4]; int m, late; } p;      /* partials */
		struct { uint32_t p, q, ip; float b, c, dac; uint8_t reg, pt, n; } r;
		struct { float y[6], d[6], sum, ph; uint8_t pt; } g;
	};
} tiny_v;
typedef struct {
	uint8_t kind, on;
	float len, chr, tone, echo, verb, pan, was, host;
	float dry;                      /* what is heard of it past its sends */
	float ka, kd, ks, kr;           /* a key's shape: seconds; as a ms's share */
	float dc;
	cut_t q;
	tiny_v v[TV];
} tiny_t;
static tiny_t tiny[TP];
static uint32_t tiny_rn;
static inline float t_white(void) { tiny_rn = tiny_rn * 1664525u + 1013904223u; return (float)(int32_t)tiny_rn * (1.0f / 2147483648.0f); }
static float t_sin(float x) { const float y = x * x; return x * (1.0f - y * (1.0f / 6.0f) * (1.0f - y * (1.0f / 20.0f) * (1.0f - y * (1.0f / 42.0f)))); }
/* 2^x for an x just under 0. (exp2_ there is a hundred thousandth off: too much for what a sample leaves of the last one) */
static float t_near(float x) { const float y = 0.69314718f * x; return 1.0f + y * (1.0f + y * (0.5f + y * (0.16666667f + y * 0.04166667f))); }
static float t_fall(float t) { return t_near(-9.96578f / (24000.0f * (t < 0.002f ? 0.002f : t))); }
/* one pole's step at hz */
static float t_pole(float hz) { const float w = 6.2831853f * (hz > 7000.0f ? 7000.0f : hz) * (1.0f / 24000.0f); return w * (1.0f - 0.5f * w * (1.0f - w * (1.0f / 3.0f))); }

/* ---- a note ---- */
/* partials over the first, their loudness, and how long they ring against it (drums.c) */
static const float T_PART[2][3][4] = {
	{{1.0f, 1.593f, 2.136f, 2.653f}, {1.0f, 0.55f, 0.35f, 0.22f}, {1.0f, 0.60f, 0.45f, 0.35f}},
	{{1.0f, 3.98f, 10.1f, 0.0f}, {1.0f, 0.30f, 0.10f, 0.0f}, {1.0f, 0.30f, 0.12f, 0.0f}},
};
static void tiny_let(tiny_t *t, int note)
{
	for (int i = 0; i < TV; i++)
		if (t->v[i].key == note + 1) {
			t->v[i].key = 0;
			if (t->v[i].stage)
				t->v[i].stage = 4;
		}
}
static void tiny_note(tiny_t *t, int note, float vel)
{
	int best = 0, again = 0;
	float least = 1e9f;
	for (int i = 0; i < TV && !again; i++) {
		const tiny_v *u = &t->v[i];
		const float x = !u->on ? -1.0f : u->env * u->amp * (u->stage == 4 || !u->key ? 0.3f : 1.0f);
		if (u->on && u->note == note)
			best = i, again = 1;
		else if (x < least)
			least = x, best = i;
	}
	tiny_v *v = &t->v[best];
	if (v->on)
		t->dc += v->last;
	/* (how long each rings: seconds at the middle of its length and C4; and how loud it is) */
	static const float RING[14] = {0.55f, 0.5f, [T_RUNG] = 0.7f, 0.0f}, LOUD[14] = {1.35f, 1.57f, [T_RUNG] = 3.1f, 1.08f};
	const float f = 440.0f * exp2_(((float)note - 69.0f) * (1.0f / 12.0f)), k = exp2_((60.0f - (float)note) * (1.0f / 30.0f)), key = k < 0.5f ? 0.5f : k > 1.7f ? 1.7f : k;
	const float ring = RING[t->kind] * 0.3f * exp2_(t->len * 3.472488f) * key;     /* (3.33 / 0.3) */
	const tiny_v was = *v;
	static const tiny_v Z;
	*v = Z;
	v->on = 1;
	v->key = (uint8_t)(note + 1);
	v->note = (uint8_t)note;
	v->f = f * (1.0f / 24000.0f);
	v->env = 1.0f;
	v->dec = t_fall(ring);
	v->amp = LOUD[t->kind] * vel;
	v->left = (int)(0.85f * ring * 24000.0f);
	if (t->kind <= T_BAR) {
		const float (*p)[4] = T_PART[t->kind], br = 0.45f + 0.95f * t->tone, st = 0.8f + 0.4f * t->chr;
		float b = v->amp;
		v->p.late = (int)(0.4f * (float)v->left);
		for (int i = 0; i < 4; i++, b *= br) {
			const float fi = f * (1.0f + (p[0][i] - 1.0f) * st);
			if (p[0][i] <= 0.0f || fi > 8000.0f)
				break;
			const float half = 3.14159265f * fi * (1.0f / 24000.0f), s = t_sin(half < 1.1f ? half : 1.1f), r = t_fall(ring * p[2][i]);
			const float cs = 1.0f - 2.0f * s * s, sn = 2.0f * s * __builtin_sqrtf(1.0f - s * s);
			v->p.c[i] = 2.0f * r * cs;
			v->p.r[i] = r * r;
			v->p.y2[i] = -p[1][i] * b * sn;
			if (again && was.p.m > i) {     /* (struck while it rings: the stroke is added) */
				v->p.y1[i] = was.p.y1[i];
				v->p.y2[i] += was.p.y2[i];
			}
			v->p.m = i + 1;
		}
		if (again)
			t->dc -= v->last = was.last;
		v->a = t->kind == T_SKIN ? 0.05f * vel * (0.4f + t->tone) : 0.0f;       /* (the hand on the skin) */
	} else if (t->kind == T_RUNG) {
		v->r.ip = (uint32_t)(v->f * 4294967296.0f);
		v->r.reg = (uint8_t)(1u | (tiny_rn >> 24));
		v->r.dac = 0.4f;
		v->r.n = (uint8_t)(f > 4000.0f ? 250 : 1 + (int)(0.06f * f));
		v->a = t->chr < 0.25f ? 0.5f : t->chr < 0.45f ? 0.75f : t->chr < 0.7f ? 1.5f : t->chr < 0.9f ? 2.0f : 1.37f;
		v->r.b = 1.0f;
	} else {
		if (again) {                    /* (a key struck again while it sounds goes on from there) */
			const uint8_t key_ = v->key;
			const float amp = v->amp;
			*v = was;
			v->key = key_;
			v->stage = 1;
			v->amp = amp;
			t->dc -= was.last;
			return;
		}
		for (int i = 0; i < 6; i++) {
			v->g.y[i] = t_sin(1.0471976f * (float)(i < 3 ? i : i - 3) * 0.9f) * (i < 3 ? 1.0f : -1.0f) + 0.35f * t_white();
			v->g.d[i] = 1.0f;
		}
		v->g.sum = 6.0f;
		v->stage = 1;
		v->env = 0.0f;
		v->left = 1 << 30;
	}
}

/* ---- a ms of each ---- */
#define T_PAIR(m) const float c##m = v->p.c[m], r##m = v->p.r[m]; float a##m = v->p.y1[m], b##m = v->p.y2[m];
#define T_NEXT(m, y1, y2) y2##m = c##m * y1##m - r##m * y2##m;
static void t_partials(tiny_v *v, float *o)
{
	T_PAIR(0)
	T_PAIR(1)
	if (v->p.m > 2 && v->left > v->p.late) {
		T_PAIR(2)
		T_PAIR(3)
		for (int i = 0; i < TN; i += 2) {
			T_NEXT(0, a, b) T_NEXT(1, a, b) T_NEXT(2, a, b) T_NEXT(3, a, b)
			o[i] = b0 + b1 + b2 + b3;
			T_NEXT(0, b, a) T_NEXT(1, b, a) T_NEXT(2, b, a) T_NEXT(3, b, a)
			o[i + 1] = a0 + a1 + a2 + a3;
		}
		v->p.y1[2] = a2, v->p.y2[2] = b2, v->p.y1[3] = a3, v->p.y2[3] = b3;
	} else
		for (int i = 0; i < TN; i += 2) {
			T_NEXT(0, a, b) T_NEXT(1, a, b)
			o[i] = b0 + b1;
			T_NEXT(0, b, a) T_NEXT(1, b, a)
			o[i + 1] = a0 + a1;
		}
	v->p.y1[0] = a0, v->p.y2[0] = b0, v->p.y1[1] = a1, v->p.y2[1] = b1;
	if (v->a > 0.002f) {
		float k = v->a, l = v->lo;
		for (int i = 0; i < TN; i++) {
			l += 0.4f * (k * t_white() - l);
			o[i] += l;
			k *= 0.97f;
		}
		v->a *= 0.4814f;
		v->lo = l;
	}
	v->env *= v->dec * v->dec * v->dec * v->dec;    /* (only to know which is quietest) */
}
/* the other two have nothing above 5 kHz: they run at 12 kHz and are drawn out to 24 */
static inline void t_twice(tiny_v *v, const float *x, float *o)
{
	float a = v->last;
	for (int i = 0; i < TH; i++) {
		o[2 * i] = 0.5f * (a + x[i]);
		o[2 * i + 1] = a = x[i];
	}
}
static void t_rungler(tiny_v *v, float *o, float tone)
{
	static const float LEAP[8] = {1.0f, 1.0f, 2.0f, 0.5f, 1.0f, 1.5f, 1.0f, 2.0f};
	float env = v->env, lo = v->lo, ba = v->ba, c = v->r.c;
	uint32_t p = v->r.p, q = v->r.q;
	uint32_t ip = (uint32_t)(2.0f * (float)v->r.ip * v->r.b), iq = (uint32_t)(2.0f * v->f * v->a * 4294967296.0f);
	const float dec = v->dec * v->dec, a = v->amp;
	float z[TH];
	for (int i = 0; i < TH; i++) {
		const uint32_t was = p;
		p += ip;
		q += iq;
		if (p < was || c == 0.0f) {             /* the first one's turn takes in a bit of the second */
			v->r.pt++;
			if (v->r.pt >= v->r.n || c == 0.0f) {
				v->r.pt = 0;
				v->r.reg = (uint8_t)(v->r.reg << 1 | ((q >> 31) ^ (v->r.reg >> 7)));
				v->r.dac = (float)(v->r.reg & 7u) * (1.0f / 7.0f);
				v->r.b = LEAP[v->r.reg & 7u];
				ip = (uint32_t)(2.0f * (float)v->r.ip * v->r.b);
				const float x = v->f * 24000.0f * (1.5f + 9.0f * tone) * (0.4f + 1.2f * v->r.dac) * (0.4f + 0.6f * env);
				c = 2.0f * t_sin(6.2831853f * (x > 2600.0f ? 2600.0f : x) * (1.0f / 24000.0f));
			}
		}
		const float ta = 1.0f - (float)__builtin_abs((int32_t)p >> 1) * (1.0f / 536870912.0f), tb = 1.0f - (float)__builtin_abs((int32_t)q >> 1) * (1.0f / 536870912.0f);
		env *= dec;
		lo += c * ba;
		ba += c * (ta * (0.55f + 0.45f * tb) * env - lo - 0.7f * ba);
		z[i] = a * (0.7f * lo + ba);
	}
	v->r.c = c, v->r.p = p, v->r.q = q, v->lo = lo, v->ba = ba, v->env = env;
	t_twice(v, z, o);
}
/* a key's shape: a ms of it, from env to what this gives */
static float t_shape(const tiny_t *t, tiny_v *v)
{
	float e = v->env;
	if (v->stage == 1) {
		e += t->ka;
		if (e >= 1.0f) {
			e = 1.0f;
			v->stage = 2;
		}
	} else if (v->stage == 2)
		e += (t->ks - e) * (1.0f - t->kd);
	else {
		e *= t->kr;
		if (e < 0.0008f) {
			e = 0.0f;
			v->left = 0;
		}
	}
	return e;
}
static void t_gendy(tiny_v *v, float *o, float e1, float chr, float k)
{
	const float de = (e1 - v->env) * (1.0f / TH), a = v->amp, w = 0.03f + 0.5f * chr * chr, turn = 2.0f * v->f;
	float z[TH];
	float env = v->env, ph = v->g.ph, lo = v->lo, ba = v->ba;
	int i0 = v->g.pt;
	for (int i = 0; i < TH; i++) {
		ph += turn * v->g.sum * v->a;
		if (v->a == 0.0f || ph >= 1.0f) {       /* the point just left takes a step of its own */
			ph = v->a == 0.0f ? 0.0f : ph - 1.0f;
			float y = 0.985f * v->g.y[i0] + w * t_white();
			v->g.y[i0] = y > 1.0f ? 2.0f - y : y < -1.0f ? -2.0f - y : y;
			y = v->g.d[i0] + 0.2f * w * t_white();
			y = y < 0.6f ? 0.6f : y > 1.5f ? 1.5f : y;
			v->g.sum += y - v->g.d[i0];
			v->g.d[i0] = y;
			i0 = i0 == 5 ? 0 : i0 + 1;
			v->a = 1.0f / v->g.d[i0];
		}
		const float y0 = v->g.y[i0], y1 = v->g.y[i0 == 5 ? 0 : i0 + 1];
		env += de;
		lo += k * (env * (y0 + (y1 - y0) * ph) - lo);
		ba += k * (lo - ba);
		z[i] = a * ba;
	}
	v->g.ph = ph, v->lo = lo, v->ba = ba, v->g.pt = (uint8_t)i0;
	t_twice(v, z, o);
}
static int tiny_run(tiny_t *t, float *A)
{
	int any = 0;
	for (int i = 0; i < TV; i++) {
		tiny_v *v = &t->v[i];
		if (!v->on)
			continue;
		float o[TN];
		any = 1;
		if (t->kind <= T_BAR)
			t_partials(v, o);
		else if (t->kind == T_RUNG)
			t_rungler(v, o, t->tone);
		else {
			const float e = t_shape(t, v), up = 300.0f + v->f * 24000.0f * (1.0f + 1.5f * t->tone) + 5200.0f * t->tone * t->tone;
			t_gendy(v, o, e, t->chr, t_pole(2.0f * up));
			v->env = e;
		}
		v->last = o[TN - 1];
		if ((v->left -= TN) <= 0) {
			v->on = 0;
			t->dc += v->last;
		}
		for (int j = 0; j < TN; j++)
			A[j] += o[j];
	}
	if (t->dc > 1e-5f || t->dc < -1e-5f) {          /* (one that was cut short goes in a ms or two) */
		float d = t->dc;
		for (int j = 0; j < TN; j++) {
			d *= 0.93f;
			A[j] += d;
		}
		t->dc = d;
		any = 1;
	}
	return any;
}
/* a ms of all of them into the mix and the two sends, as Glag has it for a channel; we, wv: a piece's own way with the sends */
static void tiny_mix(float *hl, float *hr, float *e, float *v, const float *we, const float *wv)
{
	static float d1, d2;
	float dark[TN];
	int any = 0;
	for (int x = 0; x < TP; x++) {
		tiny_t *p = &tiny[x];
		if (!p->on)
			continue;
		float a[TN];
		for (int i = 0; i < TN; i++)
			a[i] = 0.0f;
		if (!tiny_run(p, a)) {
			cut_there(&p->q);
			p->was = p->host;
			continue;
		}
		if (cut_tick(&p->q)) {
			cut_run(&p->q, 0, a, TN);
			cut_done(&p->q);
		}
		const float g = 0.5f * 0.7f * 0.7f, pan = p->pan;
		float h = p->was;
		const float dh = (p->host - h) * (1.0f / TN);
		p->was = p->host;
		for (int i = 0; i < TN; i++) {
			h += dh;
			a[i] *= h * g;
		}
		const float es = 4.0f * p->echo * we[x], vs = 4.0f * p->verb * wv[x];
		const int held_ = p->kind == T_GENDY;   /* (a held one goes into the reverb dark) */
		if (held_ && !any) {
			any = 1;
			for (int i = 0; i < TN; i++)
				dark[i] = 0.0f;
		}
		float *to = held_ ? dark : v;
		const float l = (1.0f - pan) * p->dry, r = pan * p->dry;
		for (int i = 0; i < TN; i++) {
			hl[i] += l * a[i];
			hr[i] += r * a[i];
			e[i] += es * a[i];
			to[i] += vs * a[i];
		}
	}
	if (!any && d1 * d1 + d2 * d2 < 1e-12f)
		return;
	for (int i = 0; i < TN; i++) {
		d1 += 0.3245f * ((any ? dark[i] : 0.0f) - d1);
		d2 += 0.3245f * (d1 - d2);
		v[i] += d2;
	}
}
