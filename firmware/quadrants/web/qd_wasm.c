/* SPDX-License-Identifier: MIT
 * The page's glue: the instrument and Glag, the same files as the firmware, as WebAssembly. */
#include <stddef.h>
#include <stdint.h>
#include "../quadrants.h"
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
#define HEAD 12                         /* step, bpm, playing, key, prog, chord, three presets, 3 spare */
static float st[HEAD + QD_ALL * LANEW], lg[LOGN * 4];
static int ln;
static void hook(int lane, int note, int vel, uint32_t ms)
{
	if (ln >= LOGN)
		return;
	float *e = lg + 4 * ln++;
	e[0] = (float)ms * 0.001f;
	e[1] = (float)lane;
	e[2] = (float)note;
	e[3] = (float)vel;
}
EXPORT void qw_init(uint32_t seed) { qd_note_hook = hook; ln = 0; qd_init(seed); }
EXPORT void qw_seed(uint32_t seed) { qd_seed(seed); }
EXPORT void qw_preset(int q, int p) { qd_preset(q, p); }
EXPORT void qw_light(int on) { qd_light(on); }
EXPORT void qw_fader(int f, float v) { qd_fader(f, v); }
EXPORT void qw_bpm(int bpm) { qd_bpm(bpm); }
EXPORT void qw_play(int on) { qd_play(on); }
EXPORT void qw_skip(int ms) { qd_skip((uint32_t)ms); }
EXPORT int16_t *qw_render(void) { qd_render(pcm, FRAMES, 1.0f); return pcm; }
EXPORT float *qw_state(void)
{
	const qd_view *v = qd_look();
	st[0] = (float)v->step;
	st[1] = v->bpm;
	st[2] = v->playing;
	st[3] = v->key;
	st[4] = v->prog;
	st[5] = v->chord;
	for (int q = 0; q < QD_QUADS; q++)
		st[6 + q] = v->preset[q];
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
