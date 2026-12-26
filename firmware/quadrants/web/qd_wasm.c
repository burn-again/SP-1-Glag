/* SPDX-License-Identifier: MIT
 * The page's glue: the instrument and Glag, the same files as the firmware, as WebAssembly. */
#include <stddef.h>
#include <stdint.h>
#include "../quadrants.h"
#include "../descents.h"
#define EXPORT __attribute__((visibility("default")))

void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
void *memmove(void *d, const void *s, size_t n)
{
	unsigned char *p = d;
	const unsigned char *q = s;
	if (p < q)
		while (n--) *p++ = *q++;
	else
		while (n--) p[n] = q[n];
	return d;
}
int memcmp(const void *a, const void *b, size_t n)
{
	const unsigned char *p = a, *q = b;
	for (; n; n--, p++, q++)
		if (*p != *q)
			return *p - *q;
	return 0;
}

#define FRAMES 480
#define LANEW 39                        /* len, div, pos, wave, level, glow, on[16], note[16], starts */
#define LOGN 256
static int16_t pcm[2 * FRAMES];
/* what the page looks at, HEAD numbers and then LANEW a line: web/page.html's names for them */
#define HEAD 90
static float st[HEAD + QD_ALL * LANEW], lg[LOGN * 4];
static int ln;
static uint32_t ms;                     /* since qw_init: the clock the notes are timed by */
static void hook(int lane, int note, int vel, uint32_t at)
{
	if (ln >= LOGN)
		return;
	float *e = lg + 4 * ln++;
	e[0] = (float)at * 0.001f;
	e[1] = (float)lane;
	e[2] = (float)note;
	e[3] = (float)vel;
}
EXPORT void qw_init(uint32_t seed) { qd_note_hook = hook; ln = 0; ms = 0; qd_init(seed); }
EXPORT void qw_wake(uint32_t seed) { qd_wake(seed); }
EXPORT void qw_preset(int q, int p) { qd_preset(q, p); }
EXPORT void qw_light(int on) { qd_light(on); }
EXPORT void qw_fader(int f, float v) { qd_fader(f, v); }
EXPORT void qw_buttons(uint32_t down) { qd_buttons(down); }
EXPORT void qw_rock(int stop) { qd_rock(stop); }
EXPORT void qw_evolve(int how) { qd_evolve(how); }
EXPORT void qw_swap(void) { qd_swap(); }
EXPORT void qw_flip(void) { qd_flip(); }
EXPORT void qw_lean(int on) { ds_lean(on); }
EXPORT int qw_side_has(int h) { return qd_side_has(h); }
EXPORT const char *qw_side_name(int h, int scale) { return qd_side_name(h, scale); }
EXPORT int qw_side_number(int h, int k) { return qd_side_number(h, k); }
EXPORT int qw_character(int h, int k) { return qd_character(h, k); }
EXPORT void qw_hands(void) { qd_hands(); }
EXPORT void qw_skip(int n) { ms += (uint32_t)n; qd_skip((uint32_t)n); }
EXPORT void qw_beyond(int h, int kind) { qd_beyond(h, kind); }
EXPORT int qw_beyond_at(int h) { return qd_beyond_at(h); }
EXPORT void qw_duck(int on) { qd_duck(on); }
EXPORT void qw_solo(int parts) { qd_solo(parts); }
EXPORT void qw_hush(void) { qd_hush(); }
/* so many ms, ten at most. bar_: the ms among them that a bar begins in, or -1 */
static int bar_;
EXPORT int16_t *qw_piece(int n)
{
	bar_ = -1;
	for (int i = 0; i < n && i < FRAMES / 48; i++) {
		const uint32_t was = qd_look()->step;
		ms++;
		qd_render(pcm + 96 * i, 48, 1.0f);
		if (qd_look()->step != was && (qd_look()->step - 1u) % 16u == 0u)
			bar_ = i;
	}
	return pcm;
}
EXPORT int qw_bar(void) { return bar_; }
EXPORT int16_t *qw_render(void) { return qw_piece(FRAMES / 48); }
EXPORT float *qw_state(void)
{
	const qd_view *v = qd_look();
	const float h[] = {(float)v->step, v->bpm, v->playing, v->key, v->prog, v->chord,
		v->preset[0], v->preset[1], v->preset[2], v->preset[3],
		v->harbor, v->due, v->near_, v->entries, v->lean, v->open,
		v->real[0], v->real[1], v->real[2], v->real[3], v->v[0], v->v[1], v->v[2], v->v[3],
		v->x[0], v->x[1], v->x[2], v->x[3], v->cost,
		v->path, v->place, v->mine, v->recording, v->moves, v->ask, v->arc, v->build,
		v->led[0], v->led[1], v->led[2], v->led[3], v->led[4], v->led[5], v->led[6], v->led[7],
		(float)ms * 0.001f, (float)(v->seed >> 16), (float)(v->seed & 0xFFFFu)};
	for (unsigned i = 0; i < sizeof h / sizeof *h; i++)
		st[i] = h[i];
	for (int i = 0; i < 16; i++)
		st[48 + i] = qd_place(i / 4, i % 4);
	const float more[26] = {v->chr, v->glue, v->changes, v->stop, v->stop_to, v->guest, v->to, v->turn, v->hard, v->soft, v->remix, v->noir, v->noir_bar, v->evolve, v->evolve_s, v->lift,
		v->side, v->side_to, v->flipped, ds.on, ds.st, ds.bar, ds.of, ds.chord, v->x8, (float)qd_beyond_at(v->harbor)};
	for (int i = 0; i < 26; i++)
		st[64 + i] = more[i];
	for (int l = 0; l < QD_ALL; l++) {
		const qd_lane_view *p = &v->lane[l];
		float *o = st + HEAD + l * LANEW;
		o[0] = p->len;
		o[1] = p->div;
		o[2] = p->pos;
		o[3] = p->lfo;
		o[4] = p->level;
		o[5] = p->glow;
		for (int s = 0; s < QD_MAXSTEPS; s++) {
			o[6 + s] = p->on[s];
			o[22 + s] = p->note[s];
		}
		o[38] = p->starts;
	}
	return st;
}
EXPORT float *qw_log(void) { return lg; }
EXPORT int qw_log_take(void) { const int n = ln; ln = 0; return n; }
EXPORT const char *qw_chord(int prog, int chord) { return qd_chord_name(prog, chord); }
EXPORT const char *qw_ds_chord(int chord) { return ds_chord(chord); }
EXPORT int qw_chords(int prog) { return qd_chords(prog); }
EXPORT int qw_chord_bars(int prog, int chord) { return qd_chord_bars(prog, chord); }
extern qd_view vw;
EXPORT void qw_tables(int stop) { vw.x8 = stop == 3; vw.stop = (int8_t)(vw.x8 ? 0 : stop); }     /* (the page's names: what a harbor's row is at that stop. Only 1001 and 1011 have others) */
EXPORT const char *qw_harbor(int h, int scale) { return scale ? qd_harbor_at(h)->scale : qd_harbor_at(h)->name; }
EXPORT int qw_harbor_number(int h, int k)       /* key, chords, tempo, bars a chord, the four instruments; what a slider
                                                 * brings up for each, -1 none; how percussive */
{
	const qd_harbor *p = qd_harbor_at(h);
	const int n[13] = {p->key, p->prog, p->bpm, p->bars, p->inst[0], p->inst[1], p->inst[2], p->inst[3],
		qd_own(h, 0), qd_own(h, 1), qd_own(h, 2), qd_own(h, 3), qd_hard(h)};
	return n[k < 0 || k > 12 ? 0 : k];
}
