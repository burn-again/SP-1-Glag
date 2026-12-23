/* SPDX-License-Identifier: MIT
 * Quadrants on the SP-1: the controls and lights, in place of Glag's (glag_ui.c). It makes the
 * calls the shell's main.c and sp1_audio.c expect (glui_*, ll_dev_*; the second pair keep the
 * Living LFO's names, whose shell this is).
 *
 * The controls so far:
 *   F1            the arp: one sparse line .. three, then wilder
 *   F2            percussion: silent at the bottom, one line .. three, then stranger
 *   F3            textures: silent at the bottom, then likewise
 *   "••" + T1     the next arp preset; the lights above T1-T4 show which for a second
 *   "••" + T2     the next percussion preset, the same way
 *   "••" + T3     the next texture preset, the same way
 *   "••" + T4     the light reverb and output (one light), or Glag's own (four), to compare the load
 *   PLAY          start / stop          "••" + PLAY: roll new loops, key and chords
 *   FFWD / RWD    tempo, 4 BPM a press
 *   VOL           the output level (the shell's)
 *   T4 held       the audio load, averaged over a second, as a number on the lights (below)
 *   T3 held       the worst single block of the last five seconds, the same way
 *   F4            nothing yet; T1, T2 alone neither
 *
 * The lights: above T1 the arps' notes, above T2 the percussion's hits, above T3 the
 * textures' pieces; on the side the arps' three
 * lines and the beat.
 *
 * The number: the lights above T1-T4 are the tens, worth 8, 4, 2, 1 from the left. The lights on
 * the side (the battery's) are the ones, 8 at the "••" end, 1 next to PLAY. 0110 and 0011 is 63 (% of the time a block has). */
#include <string.h>
#include <zephyr/kernel.h>
#include "glag_ui.h"
#include "quadrants.h"

/* ---- main writes, audio reads ---- */
static volatile float want_f1 = 0.45f, want_f2, want_f3;
static volatile int want_bpm = 96, want_play = 1, want_preset[QD_QUADS], want_light = 1;
static volatile uint32_t want_seed, rolls;      /* rolls counts up after want_seed is set */
/* ---- audio writes, main reads ---- */
static volatile uint8_t ready;
static volatile float load_avg, load_worst;
static volatile uint8_t lamp[QD_LANES], hit[QD_QUADS], beat;

/* the audio thread: n stereo frames into b */
void ll_dev_render(int16_t *b, int n, float fade)
{
	static uint32_t seen;
	if (!ready) {
		memset(b, 0, (size_t)n * 4u);
		return;
	}
	const uint32_t r = __atomic_load_n(&rolls, __ATOMIC_ACQUIRE);
	if (r != seen) {
		seen = r;
		qd_seed(want_seed);
	}
	const qd_view *v = qd_look();
	for (int q = 0; q < QD_QUADS; q++)
		if (v->preset[q] != want_preset[q])
			qd_preset(q, want_preset[q]);
	if (v->light != want_light)
		qd_light(want_light);
	if (v->playing != want_play)
		qd_play(want_play);
	if (v->bpm != want_bpm)
		qd_bpm(want_bpm);
	qd_fader(0, want_f1);
	qd_fader(1, want_f2);
	qd_fader(2, want_f3);
	qd_render(b, (uint32_t)n, fade);
	for (int q = 0; q < QD_QUADS; q++) {
		float top = 0.0f;
		for (int i = 0; i < QD_LANES; i++) {
			const qd_lane_view *p = &v->lane[q * QD_LANES + i];
			if (q == 0)
				lamp[i] = (uint8_t)(255.0f * p->level * (0.10f + 0.25f * p->lfo + 0.65f * p->glow));
			top = p->glow * p->level > top ? p->glow * p->level : top;
		}
		hit[q] = (uint8_t)(255.0f * top);
	}
	beat = ((v->step + 3u) & 3u) == 0u;      /* (step is the next one) */
}

/* the audio thread, after each 2 ms block: the share of its time it took */
void ll_dev_load(float load)
{
	static float sum, w[5], cur;
	static int n, k;
	sum += load;
	cur = load > cur ? load : cur;
	if (++n < 500)
		return;
	load_avg = sum * (1.0f / 500.0f);
	w[k] = cur;
	k = (k + 1) % 5;
	float m = 0.0f;
	for (int i = 0; i < 5; i++)
		m = w[i] > m ? w[i] : m;
	load_worst = m;
	sum = cur = 0.0f;
	n = 0;
}

/* ---- the shell's calls ---- */
static gl_patch none;
static uint16_t was_b;
static uint32_t dice = 1u;

static void roll(void)
{
	dice = dice * 1664525u + 1013904223u + k_cycle_get_32();
	want_seed = dice ? dice : 1u;
	__atomic_store_n(&rolls, rolls + 1u, __ATOMIC_RELEASE);
}
void glui_init(void)
{
	dice = k_cycle_get_32() | 1u;
	qd_init(dice);
	ready = 1;
}
void glui_enter(void)                   /* on again after standby: new loops */
{
	want_play = 1;
	roll();
}
void glui_restart(int i) { (void)i; }
const gl_patch *glui_patch(void) { return &none; }
void glui_faders_condition(gl_input *in, int hold)
{
	static float y[4], o[4];        /* the ADC's noise held out, as Glag's controls do */
	static int have;
	for (int f = 0; f < 4; f++) {
		if (!have)
			y[f] = o[f] = in->fader[f];
		else if (!hold) {
			y[f] += 0.35f * (in->fader[f] - y[f]);
			if (y[f] - o[f] > 0.004f || o[f] - y[f] > 0.004f)
				o[f] = y[f];
		}
		in->fader[f] = o[f];
	}
	have = 1;
}
void glui_track(int *piece, int *mode, uint32_t *ui_seed, uint32_t *fresh_seed)
{
	*piece = -1;
	*mode = 0;
	*ui_seed = *fresh_seed = want_seed;
}

static int down(uint16_t b, int k) { return (b >> k) & 1; }

void glui_tick(uint32_t now, const gl_input *in, gl_ui_out *o)
{
	static uint32_t shown_at, said_at;
	static int said;                /* a choice shown for a second: 1 the arp, 2 the percussion, 3 the texture, 4 the reverb */
	static int shown = -1, num;
	const uint16_t b = in->buttons, dn = b & (uint16_t)~was_b;
	want_f1 = in->fader[0];
	want_f2 = in->fader[1];
	want_f3 = in->fader[2];
	if (down(dn, GB_PLAY)) {
		if (down(b, GB_FN)) {
			roll();
			want_play = 1;
		} else
			want_play = !want_play;
	}
	static const uint8_t KEY[QD_QUADS] = {GB_T1, GB_T2, GB_T3};
	for (int q = 0; q < QD_QUADS; q++)
		if (down(b, GB_FN) && down(dn, KEY[q])) {
			want_preset[q] = (want_preset[q] + 1) % QD_PRESETS;
			said_at = now;
			said = 1 + q;
		}
	if (down(b, GB_FN) && down(dn, GB_T4)) {
		want_light = !want_light;
		said_at = now;
		said = QD_QUADS + 1;
	}
	int bpm = want_bpm + 4 * (down(dn, GB_FFWD) - down(dn, GB_RWD));
	want_bpm = bpm < QD_BPM_LO ? QD_BPM_LO : bpm > QD_BPM_HI ? QD_BPM_HI : bpm;
	was_b = b;

	for (int i = 0; i < 4; i++)
		o->led_t[i] = o->led_p[i] = 0;
	const int ask = down(b, GB_FN) ? 0 : down(b, GB_T4) ? 1 : down(b, GB_T3) ? 2 : 0;
	if (said && now - said_at >= 1000u)
		said = 0;
	if (ask) {
		if (shown != ask || now - shown_at >= 1000u) {      /* still for a second at a time, to read */
			num = (int)(100.0f * (ask == 1 ? load_avg : load_worst) + 0.5f);
			num = num < 0 ? 0 : num > 159 ? 159 : num;
			shown = ask;
			shown_at = now;
		}
		for (int i = 0; i < 4; i++) {
			o->led_t[i] = (num / 10) & (8 >> i) ? 255 : 0;
			o->led_p[i] = (num % 10) & (8 >> i) ? 255 : 0;
		}
	} else {
		shown = 0;
		for (int q = 0; q < QD_QUADS; q++)
			o->led_t[q] = want_play ? hit[q] : (uint8_t)(hit[q] >> 2);
		for (int l = 0; l < QD_LANES; l++)
			o->led_p[l] = want_play ? lamp[l] : (uint8_t)(lamp[l] >> 3);
		o->led_p[3] = want_play && beat ? 90 : 0;
		if (said)
			for (int i = 0; i < 4; i++)
				o->led_t[i] = (said <= QD_QUADS ? i == want_preset[said - 1] : i == 0 || !want_light) ? 255 : 0;
	}
	o->volume = o->fade = 1.0f;
	o->save_slot = o->page = o->channel = o->piece = 0;
	o->dist_type = o->dist_amt = o->dist_post = 0;
	o->reverb = GR_CHAMBER;
	o->shimmer = 0;
	for (int i = 0; i < 4; i++) {
		o->macro[i] = 0;
		o->macro_period[i] = 0.0f;
	}
	o->world_song = o->world_arp = o->world_pump = o->world_tex = 0;
	o->world_focus = -1;
	o->demo = 0;
	o->demo_ms = 0;
}
