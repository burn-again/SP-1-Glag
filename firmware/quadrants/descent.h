/* SPDX-License-Identifier: MIT
 * The descents' conductor (descents.c): one of Glag's pieces let go of, through the dub space and the three-part drift
 * of its City to Noir (D+), into another band in another key. ds_start(n), then ds_tick() before every 2 ms block.
 * The piece goes on until ds_fall is set; the band it lands in goes on until the piece is started again.
 *
 * Everything that sounds is Glag's: the voices, their players, the phrases. This only decides who plays,
 * how loud, in which key and how fast. The curves are f2_d_shape()'s, f2_c_join()'s and F2_GAIN's. */
enum { DS_A, DS_PIV, DS_DRIFT, DS_DARK };
enum { NO_CH = 9 };
typedef struct {
	const char *name;
	uint8_t a, wm;                  /* the piece it starts as (its groove, or its song form) */
	int8_t root, mode;              /* its key, or -1: the piece's own */
	uint8_t prog;                   /* its chords, or 0: its own */
	float bpm;                      /* its tempo, or 0 */
	uint8_t bars;                   /* how long before it lets go, in the sketch (here it waits for the rocker) */
	float trim;                     /* its level (a factor on every channel's gain) */
	int8_t dr, ba, co, le;          /* its drums, bass, chords and lead: which channels (-1 none) */
	uint8_t piv, to, tomode;        /* the pivot's chords; the key it lands in, semitones up; its mode */
	uint8_t b;                      /* the piece whose band it lands in */
	uint8_t map[4];                 /* channel c of ours is channel map[c] of that band's */
	uint8_t bprog, wash;            /* its chords; the voice that swells in the drift (GV_PROPHET, or 0: its own) */
	uint8_t bdr, bba, bco, ble;     /* its drums, bass, chords, lead, in our channels (NO_CH none) */
	float tf;                       /* its tempo, as a share of the first */
	uint8_t drift, dark;            /* bars */
	float btrim;
	uint8_t echo;                   /* its echo's time */
	uint8_t low;                    /* (two bits a channel) octaves the first's channels come down: nothing above D5 */
	uint8_t dub;                    /* the first's chords thrown into a dotted-eighth echo */
	float fl;                       /* the floor's level (its chords'), a factor */
	uint8_t resp;                   /* who answers the lead (NO_CH nobody) */
	uint8_t harp;                   /* the channel, from 1, whose sequencer is a harp instead (0 none) */
} ds_def;

#ifndef DS_HTONE
#define DS_HTONE 0.0f
#define DS_HLEN 0.10f
#define DS_HLEVEL 0.65f
#endif
static const float DS_PRO[GL_NCP] = {0.35f, 0.3f, 0.62f, 0.5f, 0.2f, 0.55f, 0.4f, 0.3f, 0.86f};   /* (f2_c_voices' Prophet) */
static struct {
	const ds_def *d;
	gl_patch pa, pb;
	uint8_t st, bar, on;
	uint32_t seen;
	float tf, tft, wet, wett, g[4], gt[4], wo, bin, end_t;
	uint8_t mark, swapped, fall, eased;     /* fall: it is to let go; eased: it has begun to */
	float exa, t;
	uint32_t mask;                  /* the steps the arps still play, while they are leaving */
	uint8_t masked;                 /* (bits) the channels it holds */
	float cd, cr;
	uint8_t sn;
	int8_t root;                    /* its key, before the fifths of the hand */
} D;
static const ds_def DS[];
static void ds_hand_bar(void);          /* (descents.c: what the rocker does) */
static void ds_hand_tick(uint32_t pos);
static float ds_hand_gain(int c), ds_hand_verb(void), ds_hand_echo(void);

static void ds_voice(int c, int voice, const float *p, uint8_t chx)
{
	P.voice[c] = Pb.voice[c] = (uint8_t)voice;
	for (int k = 0; k < GL_NCP; k++)
		P.ch[c][k] = Pb.ch[c][k] = p[k];
	P.chx[c] = Pb.chx[c] = chx;
}
static void ds_chords(int prog)
{
	prog_x = (uint8_t)prog;
	prog_i = 0;
	prog_bars = 255;                /* (its first bar begins with the next step) */
	chord_pending = 0;
	harmony_update();
	chord_build();
}
static void ds_no_toms(void)
{
	KT[KT_TOM_FILL] = 0.0f;
	KT[KT_L_TOMS] = 0.0f;
}
static void ds_start(int n, uint32_t seed)
{
	const ds_def *d = &DS[n];
	memset(&D, 0, sizeof D);
	D.d = d;
	gl_phrase_style(2);
	gl_env_shape(1);
	gl_world_style(d->wm);
	gl_piece(d->b, &D.pb);          /* (the landing's patch, read; its state is set when it is reached) */
	gl_piece(d->a, &D.pa);
	D.pa.space[GL_SP_REVERB] = GR_CHAMBER;
	seq_harp = -1;
	if (d->harp) {                  /* (not as in Glag's piece: the notes and the player stay, the voice is its harp's) */
		const int c = seq_harp = (int8_t)(d->harp - 1);
		D.pa.voice[c] = GV_HARP;
		D.pa.ch[c][CP_TONE] = DS_HTONE;
		D.pa.ch[c][CP_LENGTH] = DS_HLEN;
		D.pa.ch[c][CP_LEVEL] = DS_HLEVEL;
	}
	if (d->root >= 0)
		D.pa.g[GP_ROOT] = (float)d->root / 11.0f;
	if (d->mode >= 0)
		D.pa.g[GP_MODE] = (float)d->mode / (float)(GL_NMODES - 1);
	if (d->bpm > 0.0f)
		D.pa.g[GP_TEMPO] = (d->bpm - 20.0f) * 0.01f;
	if (d->prog)
		prog_x = d->prog;
	comp_amt = 0.45f;
	for (int c = 0; c < 4; c++)
		D.pa.ch[c][CP_REGISTER] = clampf(D.pa.ch[c][CP_REGISTER] - 0.25f * (float)((d->low >> (2 * c)) & 3u), 0.0f, 1.0f);
	if (d->dub) {
		D.pa.ch[d->co][CP_ECHO] = 0.7f;
		D.pa.space[GL_SP_ECHO] = 6;
		D.pa.g[GP_DELAY] = 0.5f;
	}
	ds_int = -1.0f;
	D.exa = echo_x;
	D.root = (int8_t)stepped(D.pa.g[GP_ROOT], 12);
	gl_post_patch(&D.pa);
	gl_fresh(seed);
	D.on = 1;
	D.seen = ~0u;
	D.tf = D.tft = 1.0f;
	for (int c = 0; c < 4; c++)
		D.g[c] = D.gt[c] = d->trim;
}
/* a bar of the pivot: the chords in the echo, the drums on two downbeats, the arps losing steps */
static void ds_piv_bar(int b)
{
	const ds_def *d = D.d;
	static const uint32_t ARP[4] = {0x0FFF, 0x00FF, 0x003F, 0x0007};
	D.mask = ARP[b & 3];
	if (d->dr >= 0)
		cp2_mute[d->dr] = (uint8_t)(b & 1);
	if (d->le >= 0 && b >= 1 && !cp2_mute[d->le]) {
		cp2_mute[d->le] = 1;
		f2_quiet(d->le);
	}
	if (b == 3) {                   /* its last bar: the bass eased to the drift's level */
		if (d->ba >= 0)
			D.gt[d->ba] = 0.6f * 0.62f * d->trim;
		if (d->co >= 0)
			D.gt[d->co] *= 0.92f;
	}
}
static void ds_piv_enter(void)
{
	const ds_def *d = D.d;
	if (d->dr >= 0)
		D.gt[d->dr] = 0.75f * d->trim;
	if (d->ba >= 0)
		D.gt[d->ba] = 0.85f * d->trim;
	if (d->co >= 0) {
		D.gt[d->co] = 0.85f * d->trim;
		P.ch[d->co][CP_ECHO] = 0.95f;
	}
	if (d->le >= 0) {
		D.gt[d->le] = 0.4f * d->trim;
		P.ch[d->le][CP_ECHO] = clampf(P.ch[d->le][CP_ECHO] + 0.45f, 0.0f, 1.0f);
	}
	D.tft = 0.5f * (D.tf + d->tf);
	D.wett = 2.4f;
	P.space[GL_SP_ECHO] = 1;                /* a half note */
	echo_x = 1.08f;
	cp2_spd = 1;
	ds_chords(d->piv);
	D.masked = 0;
	for (int c = 0; c < 4; c++)
		if (P.voice[c] == GV_SEQ || seq_harp == c || P.voice[c] == GV_ARP || (P.voice[c] == GV_GLOW && c != d->co) || P.voice[c] == GV_PIZZ)
			D.masked |= (uint8_t)(1u << c);
}
/* across: the new key, the new band; whoever is held over keeps playing in it for a while */
static void ds_cross(void)
{
	const ds_def *d = D.d;
	gl_patch keep = P;
	gl_patch q;
	const int root = ((int)(P.g[GP_ROOT] * 11.0f + 0.5f) + d->to) % 12;
	D.root = (int8_t)((D.root + d->to) % 12);
	if (wm_x)                               /* (out of an odd meter: from here a bar is four beats) */
		step_n = (step_n + 15u) & ~15u;
	gl_piece(d->b, &q);                     /* its manner of phrasing, its envelopes */
	comp_amt = 0.45f;
	prog_force = 0;
	if (ph_piece && ph_piece < 40) {        /* (Glag ties who leads and who answers to channels, by piece: ours sit elsewhere) */
		C_LEAD[ph_piece] = (int8_t)d->ble;
		C_RESP[ph_piece] = d->resp == NO_CH ? -1 : (int8_t)d->resp;
	}
	ds_int = 0.3f;
	esh_pc = 1;
	scale_x = 0;
	ds_no_toms();
	room_x = 0.7f;
	echo_x = 0.8f;
	P.g[GP_ROOT] = Pb.g[GP_ROOT] = (float)root / 11.0f;
	P.g[GP_MODE] = Pb.g[GP_MODE] = (float)d->tomode / (float)(GL_NMODES - 1);
	Pb.g[GP_DELAY] = 0.32f;
	Pb.g[GP_REVERB] = 0.56f;
	P.g[GP_FILTER] = Pb.g[GP_FILTER] = 0.5f;
	P.g[GP_DRIFT] = Pb.g[GP_DRIFT] = q.g[GP_DRIFT];
	P.g[GP_MOTION] = Pb.g[GP_MOTION] = 0.3f;
	P.space[GL_SP_ECHO] = Pb.space[GL_SP_ECHO] = d->echo;
	P.space[3] = Pb.space[3] = 0;
	cp2_spd = 1;
	D.pb = q;
	for (int c = 0; c < 4; c++) {
		const int m = d->map[c];
		const int hold = (c == d->dr && keep.voice[c] == GV_KIT) || c == d->co;
		cp2_mute[c] = 0;
		if (!hold) {
			if (c == d->bco && d->wash)
				ds_voice(c, d->wash, DS_PRO, 0);
			else
				ds_voice(c, q.voice[m], q.ch[m], q.chx[m]);
			D.g[c] = 0.0f;
		} else {
			P.ch[c][CP_ECHO] = Pb.ch[c][CP_ECHO];
			if (keep.voice[c] == GV_KIT)
				P.chx[c] = Pb.chx[c] = 16;      /* (the Kit's half time) */
		}
		f2_wake(c);
	}
	D.masked = 0;
	ds_chords(d->bprog);
	D.wo = 0.12f;
}
static void ds_swap_in(int c)
{
	const ds_def *d = D.d;
	const int m = d->map[c];
	if (c == d->bco && d->wash)
		ds_voice(c, d->wash, DS_PRO, 0);
	else
		ds_voice(c, D.pb.voice[m], D.pb.ch[m], D.pb.chx[m]);
	D.g[c] = 0.0f;
	f2_wake(c);
}
static void ds_drift_bar(int b)
{
	const ds_def *d = D.d;
	const float u = (float)b / (float)d->drift, bu = (float)(b + 1) / (float)d->drift, T = d->btrim;
	if (b == 0)
		D.tft = d->tf;
	/* the drums: half time, fading across the first half; nothing in the third quarter; the brushes from nothing in the last */
	if (d->dr >= 0 && D.pa.voice[d->dr] == GV_KIT) {
		if (u < 0.5f) {
			D.gt[d->dr] = 0.55f * (1.0f - 0.8f * bu / 0.5f) * d->trim;
			w_act[d->dr] = 0.65f - 0.6f * u;
		} else if (!(D.swapped & 1)) {
			D.swapped |= 1;
			f2_quiet(d->dr);
			ds_swap_in(d->dr);
		}
	}
	if (d->bdr != NO_CH && (d->bdr != d->dr || u >= 0.5f)) {
		if (u < 0.75f) {
			cp2_mute[d->bdr] = 1;
		} else {
			const float k = (u - 0.75f) / 0.25f;
			if (cp2_mute[d->bdr]) {
				cp2_mute[d->bdr] = 0;
				f2_wake(d->bdr);
				D.g[d->bdr] = 0.0f;
			}
			D.gt[d->bdr] = (0.1f + 0.35f * k) * T;
			w_act[d->bdr] = 0.4f + 0.3f * k;
		}
	}
	/* the chords: the old voice fading for a quarter, then the wash swelling in */
	if (d->co >= 0 && u < 0.25f) {
		D.gt[d->co] = 0.75f * (1.0f - 0.5f * bu / 0.25f) * d->trim;
	} else if (d->co >= 0 && !(D.swapped & 2)) {
		D.swapped |= 2;
		f2_quiet(d->co);
		ds_swap_in(d->co);
	}
	if (d->co != d->bco || u >= 0.25f)
		D.gt[d->bco] = 0.8f * T * d->fl;
	for (int c = 0; c < 4; c++)     /* (a fourth player none of these) */
		if (c != d->dr && c != d->co && c != d->bdr && c != d->bba && c != d->bco && c != d->ble)
			D.gt[c] = (u < 0.25f ? 0.45f : 0.6f) * T;
	D.gt[d->bba] = 0.62f * T * (u < 0.5f ? 0.9f + 0.2f * u : 1.0f + (u > 0.75f ? 0.4f * (u - 0.75f) : 0.0f));
	w_act[d->bba] = u < 0.75f ? 0.35f : 0.35f + 1.8f * (u - 0.75f);
	if (b == 0) {
		cp2_mute[d->ble] = 1;
	} else if (cp2_mute[d->ble] && b >= 1) {
		cp2_mute[d->ble] = 0;
		f2_wake(d->ble);
	}
	D.gt[d->ble] = 0.72f * T * (u < 0.5f ? 0.7f + 0.6f * u : 1.0f);
	ds_int = u < 0.75f ? 0.25f : 0.35f;
	D.wett = u < 0.5f ? 1.25f - 0.5f * u : u < 0.75f ? 1.0f : 1.0f - 1.4f * (u - 0.75f);
}
static void ds_dark_bar(int b)
{
	const ds_def *d = D.d;
	const float T = d->btrim, k = b < 4 ? (float)(b + 1) / 4.0f : 1.0f;
	D.wett = 0.6f - 0.5f * k;
	ds_int = b + 3 >= d->dark ? 0.2f : b < 2 ? 0.4f : 0.4f + 0.45f * (float)(b - 1) / (float)(d->dark - 3);   /* (one swell, late, then letting go) */
	for (int c = 0; c < 4; c++)
		w_act[c] = 1.0f;
	if (d->bdr != NO_CH)
		D.gt[d->bdr] = (0.45f + 0.45f * k) * T;
	D.gt[d->bba] = (0.68f + 0.27f * k) * T;
	D.gt[d->ble] = (0.72f + 0.23f * k) * T;
	D.gt[d->bco] = (0.8f + 0.1f * k) * T * d->fl;
	for (int c = 0; c < 4; c++)
		if (c != d->bdr && c != d->bba && c != d->bco && c != d->ble)
			D.gt[c] = (0.6f + 0.2f * k) * T;
}
static void ds_ease(void)               /* the last bar: the lead's phrase end thrown, all easing */
{
	const ds_def *d = D.d;
	D.eased = 1;
	if (d->le >= 0)
		P.ch[d->le][CP_ECHO] = clampf(Pb.ch[d->le][CP_ECHO] + 0.45f, 0.0f, 1.0f);
	D.wett = 0.35f;
	for (int c = 0; c < 4; c++)
		D.gt[c] = 0.88f * d->trim;
}
static void ds_bar(void)
{
	const ds_def *d = D.d;
	const int len = D.st == DS_PIV ? 4 : D.st == DS_DRIFT ? d->drift : 255;
	if (D.st == DS_A ? D.eased : D.bar >= len) {
		D.st++;
		D.bar = 0;
		D.mark = 1;
		if (D.st == DS_PIV)
			ds_piv_enter();
		else if (D.st == DS_DRIFT)
			ds_cross();
	}
	if (D.st == DS_A && D.fall && D.bar >= 2)
		ds_ease();
	if (D.st == DS_PIV)
		ds_piv_bar(D.bar);
	else if (D.st == DS_DRIFT)
		ds_drift_bar(D.bar);
	else if (D.st == DS_DARK)
		ds_dark_bar(D.bar);
	D.bar++;
	if (D.st == DS_A && D.bar > 200)
		D.bar = 100;
	if (D.st == DS_DARK && D.bar >= d->dark)        /* (its swell again) */
		D.bar = 4;
	ds_hand_bar();
}
static void ds_tick(void)
{
	const float dt = 0.002f;
	const ds_def *d = D.d;
	if (!D.on)
		return;
	if (cmd_fresh != seen_fresh)
		return;                                 /* (its first block sets the piece up) */
	D.t += dt;
	if (D.t <= 0.003f && D.pa.voice[0] == GV_KIT && !wm_x)
		ds_no_toms();
	const uint32_t pos = wm_x ? step_n % wm_bar : step_n & 15u;
	if (pos == 0u && step_n != D.seen) {
		D.seen = step_n;
		ds_bar();
		D.seen = step_n;                        /* (the crossing may have moved it to a whole bar) */
	} else if (D.st == DS_A && D.fall && !D.eased && D.bar > 2)
		ds_ease();                              /* (asked for in the middle of a bar) */
	if (D.st == DS_PIV) {
		if (d->dr >= 0 && pos >= 1u && pos < 14u)
			cp2_mute[d->dr] = 1;
		for (int c = 0; c < 4; c++)
			if ((D.masked >> c) & 1u)
				cp2_mute[c] = (uint8_t)!((D.mask >> pos) & 1u);
	}
	ds_hand_tick(pos);
	/* the levels over a beat or two, the tempo over the whole way down, the wetness in between: Glag's own rates */
	for (int c = 0; c < 4; c++) {
		D.g[c] += (D.gt[c] - D.g[c]) * (1.0f - dcoef(2.5f, dt));
		cp2_g[c] = cp2_gt[c] = D.g[c] * ds_hand_gain(c);
	}
	D.tf += (D.tft - D.tf) * (1.0f - dcoef(40.0f, dt));
	const float give = D.st == DS_DRIFT ? 0.93f : 1.0f;
	cp2_tk += (D.tf * give - cp2_tk) * (1.0f - dcoef(6.0f, dt));
	D.wet += (D.wett - D.wet) * (1.0f - dcoef(5.0f, dt));
	P.g[GP_REVERB] = clampf(Pb.g[GP_REVERB] + 0.2f * D.wet + D.wo + ds_hand_verb(), 0.0f, 0.92f);
	P.g[GP_DELAY] = clampf(Pb.g[GP_DELAY] + 0.22f * D.wet + 0.5f * D.wo + ds_hand_echo(), 0.0f, 0.92f);
	if (++D.sn >= 10 || cp2_spd) {
		D.sn = 0;
		const float a = P.g[GP_DELAY] - D.cd, b = P.g[GP_REVERB] - D.cr;
		if (cp2_spd || a > 0.004f || a < -0.004f || b > 0.004f || b < -0.004f) {
			cp2_spd = 0;
			D.cd = P.g[GP_DELAY];
			D.cr = P.g[GP_REVERB];
			space_derive(gl_tempo_bpm(P.g[GP_TEMPO]));
		}
	}
}

#define AEO 5
#define ION 0
static const ds_def DS[] = {
	/* name, piece, song, root, mode, chords, bpm, bars, trim, drums bass chords lead, pivot, to, mode, band, map, chords, wash, drums bass chords lead, tempo, drift, dark, trim, echo, low, dub, who answers */
	{"Last Ferry Home", 185, 0, -1, -1, 0, 0.0f, 16, 0.70f, 0, 1, 3, 2, 44, 0, AEO, 142, {3, 2, 1, 0}, 37, GV_PROPHET, 0, 1, 2, 3, 0.72f, 8, 13, 1.0f, 6, 0, 0, 1.0f, NO_CH},
	{"The Sequencer Sleeps", 38, 0, -1, -1, 0, 0.0f, 14, 0.66f, -1, 3, 2, -1, 79, 5, AEO, 132, {2, 0, 1, 3}, 82, 0, NO_CH, 3, 1, 2, 0.70f, 12, 14, 0.9f, 6, 0, 0, 1.0f, NO_CH},
	{"Dub Goes Under", 115, 0, 9, AEO, 84, 74.0f, 10, 0.66f, 0, 3, 2, 1, 81, 8, AEO, 144, {3, 1, 2, 0}, 85, GV_PROPHET, 0, 3, 2, 1, 0.76f, 8, 10, 1.0f, 1, 0, 1, 1.0f, NO_CH},
	{"Glass Tower, Lamp Lit", 49, 0, 2, ION, 25, 112.0f, 16, 0.55f, -1, -1, 3, -1, 43, 9, AEO, 140, {2, 0, 3, 1}, 83, 0, NO_CH, 0, 3, 1, 0.62f, 12, 14, 0.74f, 6, 26, 0, 1.7f, NO_CH, 3},
	{"Canvas Room at Closing", 62, 0, -1, -1, 0, 0.0f, 12, 0.66f, 0, 2, 1, -1, 80, 7, 1, 139, {2, 3, 1, 0}, 39, GV_PROPHET, 0, 2, 1, 3, 0.74f, 8, 13, 1.1f, 6, 0, 0, 0.9f, NO_CH},
	{"Rain Comes In", 39, 0, -1, -1, 0, 0.0f, 16, 0.60f, 2, -1, 3, 0, 80, 7, AEO, 138, {0, 2, 3, 1}, 5, GV_PROPHET, 2, 1, 3, 0, 0.72f, 8, 10, 1.3f, 6, 70, 0, 0.9f, NO_CH},
};
#define DS_N (int)(sizeof DS / sizeof DS[0])
