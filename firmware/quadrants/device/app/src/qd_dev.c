/* SPDX-License-Identifier: MIT
 * Quadrants on the SP-1: its sliders and buttons read, its lights lit. What they mean is in panel.c, the
 * same code the page runs. It takes the place of Glag's controls (glag_ui.c) and makes the calls the
 * shell's main.c and sp1_audio.c expect (glui_*, ll_dev_*; the second pair keep the Living LFO's names,
 * whose shell this is). VOL is the shell's: the output level.
 *
 * The load, with T1 + T2 (the average over a second) or T3 + T4 (the worst 2 ms block of the last five
 * seconds) held, is a number: the lights above T1-T4 are the tens, worth 8, 4, 2, 1 from the left, those on
 * the side (the battery's) the ones, 8 at the "••" end, 1 next to PLAY. 0110 and 0011 is 63 (% of the time a
 * block has). */
#include <string.h>
#include <zephyr/kernel.h>
#include "glag_ui.h"
#include "sp1_controls.h"
#include "quadrants.h"
#ifdef QD_SIDEC
#include "sidec_rules.h"
#endif
#ifdef QD_TOUR                          /* the test firmware: the tour, and its table on the serial port (qd_tour.h) */
#include <zephyr/drivers/uart.h>
#include <zephyr/sys/printk.h>
#include <app_version.h>
#include "sp1_audio.h"
#include "sp1_logbuf.h"
#define TOUR_PRINTF printk
#define TOUR_LOCK k_sched_lock          /* (the audio thread outranks this one; no interrupt touches the counts) */
#define TOUR_UNLOCK k_sched_unlock
#if defined(QD_OPEN)
#define TOUR_VERSION "Quadrants " APP_VERSION_STRING " with side C and the crossings (" QD_COMMIT ")"
#elif defined(QD_SIDEC)
#define TOUR_VERSION "Quadrants " APP_VERSION_STRING " with side C (" QD_COMMIT ")"
#else
#define TOUR_VERSION "Quadrants " APP_VERSION_STRING " (" QD_COMMIT ")"
#endif
static void stacks(const struct k_thread *t, void *least)
{
	const char *n = k_thread_name_get((k_tid_t)t);
	if (n && !strcmp(n, "audio"))
		(void)k_thread_stack_space_get(t, (size_t *)least);
	if (n && !strcmp(n, "rules"))
		(void)k_thread_stack_space_get(t, (size_t *)least + 1);
}
static void tour_end(void)
{
	struct sp1_audio_stats as;
	size_t least[2] = {0, 0};
	sp1_audio_stats(&as);
	k_thread_foreach_unlocked(stacks, least);
	printk("; stream fail %u, restarts %u, lost %u/%u; stacks never used: audio %u B", as.write_fails, as.restarts, as.tx_lost, as.tx_rebuilt, (unsigned)least[0]);
#ifdef QD_SIDEC
	printk(", rules %u B; their notes late %u ms", (unsigned)least[1], (unsigned)sidec_late());
#endif
	printk("\n");
}
#ifdef QD_OPEN                          /* the tour of open water, and what goes on between two blocks for it (qd_water.h) */
#define TOUR_SPIN k_busy_wait
#define TOUR_LATE() sidec_late()
#include "qd_water.h"
#define TOUR_ROWS (WATER_ROWS)
#define tour_audio water_audio
#define tour_load water_load
#define tour_enter water_enter
#define tour_tick water_tick
#define tour_print water_print
#define tour_table water_table
#else
#include "qd_tour.h"
#endif
/* a terminal has opened the port: after the banner and the stored log, the table */
static void tour_port(uint32_t now)
{
	static const struct device *const cdc = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
	static uint32_t was, at;
	static int soon;
	uint32_t dtr = 0;
	if (!device_is_ready(cdc) || uart_line_ctrl_get(cdc, UART_LINE_CTRL_DTR, &dtr))
		return;
	if (dtr && !was) {
		at = now;
		soon = 1;
	}
	was = dtr;
	if (soon && now - at >= 300u && !sp1_logbuf_replaying()) {
		soon = 0;
		if (dtr)
			tour_table(0, TOUR_ROWS);
	}
}
#endif

#ifdef QD_SIDEC
/* side C's notes, made up below everything else: in what time the sound, the controls and USB leave (sidec_rules.h) */
#define RULES_STACK 2048                /* (0.9 KB of it used, by the cycle model's count) */
static void rules_run(void *a, void *b, void *c)
{
	ARG_UNUSED(a);
	ARG_UNUSED(b);
	ARG_UNUSED(c);
	for (;;) {
		while (sidec_compose()) {
		}
		k_msleep(4);
	}
}
K_THREAD_DEFINE(rules, RULES_STACK, rules_run, NULL, NULL, NULL, K_LOWEST_APPLICATION_THREAD_PRIO, K_FP_REGS, 0);
#endif

/* ---- main writes, audio reads ---- */
static volatile float want_f[4];
static volatile uint32_t want_b;
static volatile uint32_t want_seed, wakes;      /* wakes counts up after want_seed and the sliders are set */
/* ---- audio writes, main reads ---- */
static volatile float load_avg, load_worst;

/* the audio thread: n stereo frames into b */
void ll_dev_render(int16_t *b, int n, float fade)
{
	static uint32_t seen;
	const uint32_t w = __atomic_load_n(&wakes, __ATOMIC_ACQUIRE);
	if (!w) {                               /* (not before the sliders have been read) */
		memset(b, 0, (size_t)n * 4u);
		return;
	}
	for (int f = 0; f < 4; f++)
		qd_fader(f, want_f[f]);
	qd_buttons(want_b);
#ifdef QD_TOUR
	tour_audio();
#endif
	if (w != seen) {
		seen = w;
		qd_wake(want_seed);
	}
	qd_render(b, (uint32_t)n, fade);
#ifdef QD_OPEN
	water_sound(b, n, fade);
	water_work();
#endif
}

/* the audio thread: the speaker plays, or headphones may; and what the last block was */
void ll_dev_mono(int on) { gl_out_mono(on); }
int ll_dev_is_mono(void) { return gl_out_is_mono(); }

/* the audio thread, after each 2 ms block: the share of its time it took */
void ll_dev_load(float load)
{
	static float sum, w[5], cur;
	static int n, k;
#ifdef QD_TOUR
	tour_load(load);
#endif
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
static uint8_t entering;

void glui_init(void) { qd_init(k_cycle_get_32() | 1u); }
void glui_enter(void) { entering = 1; }         /* on, or on again after standby: new lines, once the sliders are read */
void glui_restart(int i) { (void)i; }
const gl_patch *glui_patch(void) { return &none; }
/* the ADC's noise held out, as Glag's controls do; more of it while the rocker is held and the shell
 * corrects the sliders for the voltage it draws */
void glui_faders_condition(gl_input *in, int corrected)
{
	static float y[4], o[4];
	static int have;
	const float still = corrected ? 0.02f : 0.004f;
	for (int f = 0; f < 4; f++) {
		if (!have)
			y[f] = o[f] = in->fader[f];
		y[f] += 0.35f * (in->fader[f] - y[f]);
		if (y[f] - o[f] > still || o[f] - y[f] > still)
			o[f] = y[f];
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

/* T1 to T4 and PLAY, two at once included: the shell's own buttons leave those out. The mask is 0 while a
 * press settles, so with something still down on the ladder the last reading stands, for 60 ms at most.
 * PLAY with two T's (a finger rolling from one to the next) is not a reading either: they lie too close. */
static uint32_t ladder(uint32_t now)
{
	static uint32_t was, was_at;
	const uint32_t m = sp1_chord_mask(), t = m & 15u;     /* T1 1 .. T4 8, PLAY 16: as QB_ */
	if (m ? !(m & 16u) || !(t & (t - 1u)) : sp1_ladder_raw(0) < 120u || now - was_at > 60u)
		was = m;
	else if (m)
		return was;
	if (m)
		was_at = now;
	return was;
}
void glui_tick(uint32_t now, const gl_input *in, gl_ui_out *o)
{
	static uint32_t shown_at;
	static int shown, num;
	const uint16_t b = in->buttons;
#ifndef QD_TOUR
	for (int f = 0; f < 4; f++)
		want_f[f] = in->fader[f];
#endif
	uint32_t down = ladder(now) | (b >> GB_FFWD & 1u ? QB_FFWD : 0u) | (b >> GB_RWD & 1u ? QB_RWD : 0u) | (b >> GB_FN & 1u ? QB_FN : 0u);
#ifdef QD_TOUR
	float f[4];
	if (entering)
		tour_enter();
	down = tour_tick(now, in->fader, down, f);
	for (int i = 0; i < 4; i++)
		want_f[i] = f[i];
	tour_port(now);
	sp1_logbuf_hold(true);                  /* (the table is kept here already: it would push the stored log out) */
	tour_print();
	sp1_logbuf_hold(false);
#endif
	want_b = down;
	if (entering) {
		entering = 0;
		want_seed = want_seed * 1664525u + 1013904223u + (k_cycle_get_32() | 1u);
		__atomic_store_n(&wakes, wakes + 1u, __ATOMIC_RELEASE);
	}
	const qd_view *v = qd_look();
	const int ask = v->ask;
	if (ask && (shown != ask || now - shown_at >= 1000u)) {     /* still for a second at a time, to read */
		num = (int)(100.0f * (ask == 1 ? load_avg : load_worst) + 0.5f);
		num = num < 0 ? 0 : num > 159 ? 159 : num;
		shown_at = now;
	}
	shown = ask;
	for (int i = 0; i < 4; i++) {
		o->led_t[i] = ask ? ((num / 10) & (8 >> i) ? 255 : 0) : v->led[i];
#ifdef QD_OPEN
		if (!ask && water_light(i) >= 0)
			o->led_t[i] = (uint8_t)water_light(i);
#endif
		o->led_p[i] = ask ? ((num % 10) & (8 >> i) ? 255 : 0) : v->led[4 + i];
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
