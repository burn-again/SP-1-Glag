/* SPDX-License-Identifier: MIT
 * The composer's harbors on the SP-1: its sliders and buttons read, its lights lit, and a line on the serial port now and then. What they mean is in hb.c. It
 * makes the calls the shell's main.c and sp1_audio.c expect (glui_*, ll_dev_*), as Quadrants' qd_dev.c does. VOL and the power gestures are the shell's. */
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <app_version.h>
#include "glag_ui.h"
#include "sp1_controls.h"
#include "hb.h"
#ifdef HB_TOUR                          /* the tour's firmware: hb_tour.h, and its table on the serial port */
#include <zephyr/drivers/uart.h>
#include "sp1_audio.h"
#include "sp1_logbuf.h"
#endif
void gl_out_mono(int on);
int gl_out_is_mono(void);

/* ---- main writes, audio reads ---- */
static volatile float want_f[4];
static volatile uint32_t want_b, wakes;
/* ---- audio writes, main reads: the load of each second ---- */
static volatile uint32_t load_avg, load_top, load_at;

#ifdef HB_TOUR
static struct { float to[4], sec; int8_t stop; uint8_t back, all; } ask;
static volatile uint32_t asks;
static void tour_say(const float *to, float sec, int stop, int all)     /* (the audio thread outranks this one; no interrupt reads it) */
{
	k_sched_lock();
	ask.back = !to;
	for (int f = 0; f < 4; f++)
		ask.to[f] = to ? to[f] : 0;
	ask.sec = sec;
	ask.stop = (int8_t)stop;
	ask.all = (uint8_t)all;
	asks++;
	k_sched_unlock();
}
static void stacks(const struct k_thread *t, void *least)
{
	const char *n = k_thread_name_get((k_tid_t)t);
	if (n && !strcmp(n, "audio"))
		(void)k_thread_stack_space_get(t, (size_t *)least);
	if (n && !strcmp(n, "main"))
		(void)k_thread_stack_space_get(t, (size_t *)least + 1);
}
static void tour_end(void)
{
	struct sp1_audio_stats as;
	size_t least[2] = {0, 0};
	sp1_audio_stats(&as);
	k_thread_foreach_unlocked(stacks, least);
	printk("TOUR stream fail %u, restarts %u, lost %u/%u; stacks never used: audio %u B, main %u B\n", (unsigned)as.write_fails, (unsigned)as.restarts, (unsigned)as.tx_lost,
	       (unsigned)as.tx_rebuilt, (unsigned)least[0], (unsigned)least[1]);
}
#define TOUR_PRINTF printk
#define TOUR_LOCK k_sched_lock
#define TOUR_UNLOCK k_sched_unlock
#define TOUR_GO tour_say
#define TOUR_VERSION "Composer harbors " APP_VERSION_STRING " (" HB_COMMIT ")"
#include "hb_tour.h"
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
			tour_table();
	}
}
#endif

/* ---- the audio thread ---- */
void ll_dev_render(int16_t *b, int n, float fade)
{
	if (!__atomic_load_n(&wakes, __ATOMIC_ACQUIRE)) {       /* (not before the sliders have been read) */
		memset(b, 0, (size_t)n * 4u);
		return;
	}
	for (int f = 0; f < 4; f++)
		hb_fader(f, want_f[f]);
#ifdef HB_TOUR
	static uint32_t asked;
	if (asked != asks) {
		asked = asks;
		if (ask.all)
			hb_all();
		if (ask.stop < 9)
			hb_ask(ask.stop);
		hb_glide(ask.back ? 0 : ask.to, ask.sec);
	}
#endif
	hb_buttons(want_b);
	hb_render(b, n, fade);
}
void ll_dev_mono(int on) { gl_out_mono(on); }
int ll_dev_is_mono(void) { return gl_out_is_mono(); }
void ll_dev_load(float load)
{
	static float sum, top;
	static int n;
	if (!wakes)
		return;
	hb_load(load);
#ifdef HB_TOUR
	tour_load(load);
#endif
	sum += load;
	top = load > top ? load : top;
	if (++n < 500)
		return;
	load_avg = (uint32_t)(sum * 0.2f + 0.5f);
	load_top = (uint32_t)(top * 100.0f + 0.5f);
	load_at++;
	sum = top = 0;
	n = 0;
}

/* ---- the shell's calls ---- */
static gl_patch none;
static uint8_t entering;
void glui_init(void) {}
void glui_enter(void) { entering = 1; }         /* on, or on again after standby */
void glui_restart(int i) { (void)i; }
int glui_city_shift(void) { return 0; }
const gl_patch *glui_patch(void) { return &none; }
void glui_track(int *piece, int *mode, uint32_t *ui_seed, uint32_t *fresh_seed) { *piece = -1; *mode = 0; *ui_seed = *fresh_seed = 0; }
/* the ADC's noise held out, as Glag's controls do; more of it while the rocker is held and the shell corrects the sliders for the voltage it draws */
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
/* T1 to T4 and PLAY, two at once included (qd_dev.c's): while a press settles the mask is 0 and the last reading stands, for 60 ms at most */
static uint32_t ladder(uint32_t now)
{
	static uint32_t was, was_at;
	const uint32_t m = sp1_chord_mask(), t = m & 15u;
	if (m ? !(m & 16u) || !(t & (t - 1u)) : sp1_ladder_raw(0) < 120u || now - was_at > 60u)
		was = m;
	else if (m)
		return was;
	if (m)
		was_at = now;
	return was;
}
/* where it is and what it takes: at each harbor and stop, and every ten seconds. s: the sliders, hundredths; load: a second's average and its longest block,
 * percent; resting: players left out because the chip had too much to do */
static void say(void)
{
	static uint32_t seen, secs, sum, n, top;
	static int was = -1;
	if (seen == load_at)
		return;
	seen = load_at;
	const int h = hb_look.home, k = h * 8 + hb_look.stop + 3;
	if (k != was) {
		was = k;
		secs = sum = n = top = 0;
		printk("HARBOR %d%d%d%d stop %d\n", h >> 3 & 1, h >> 2 & 1, h >> 1 & 1, h & 1, hb_look.stop);
		return;
	}
	sum += load_avg;
	n++;
	top = load_top > top ? load_top : top;
	if (++secs < 10u)
		return;
	char with[72];
	hb_glues(with, hb_look.glued < 0.1f ? 0 : (hb_look.glue < 0 ? 0 : 1u << hb_look.glue) | (hb_look.glue2 < 0 ? 0 : 1u << hb_look.glue2));
	printk("HARBOR %d%d%d%d stop %d s %d %d %d %d load %u top %u resting %d peak %d glue %s\n", h >> 3 & 1, h >> 2 & 1, h >> 1 & 1, h & 1, hb_look.stop, (int)(hb_look.s[0] * 100.0f),
	       (int)(hb_look.s[1] * 100.0f), (int)(hb_look.s[2] * 100.0f), (int)(hb_look.s[3] * 100.0f), (unsigned)(sum / n), (unsigned)top, hb_look.eased, (int)(hb_look.peak * 100.0f), with);
	secs = sum = n = top = 0;
}
void glui_tick(uint32_t now, const gl_input *in, gl_ui_out *o)
{
	const uint16_t b = in->buttons;
	for (int f = 0; f < 4; f++)
		want_f[f] = in->fader[f];
	uint32_t down = ladder(now) | (b >> GB_FFWD & 1u ? BB_FFWD : 0u) | (b >> GB_RWD & 1u ? BB_RWD : 0u) | (b >> GB_FN & 1u ? BB_FN : 0u);
	if (entering) {
		entering = 0;
		const int first = !wakes;
		if (first) {                   /* (the first time. After standby it goes on from where it was, and glides to where the sliders are now) */
			hb_init(k_cycle_get_32() | 1u, in->fader);
			printk("HARBORS " APP_VERSION_STRING " (" HB_COMMIT ")\n");
			__atomic_store_n(&wakes, 1u, __ATOMIC_RELEASE);
		}
#ifdef HB_TOUR
		for (int f = 0; first && f < 4; f++)
			hb_look.s[f] = in->fader[f];    /* (it starts at the harbor they are at) */
		tour_enter(now, first);
#else
		(void)first;
#endif
	}
#ifdef HB_TOUR
	down = tour_tick(now, in->fader, down);
	tour_port(now);
	sp1_logbuf_hold(true);                  /* (the table is kept here already: it would push the stored log out) */
	tour_print();
	sp1_logbuf_hold(false);
	if (!TR.on || TR.over || TR.paused)
#endif
	say();
	want_b = down;

	/* the lights. Above T1 to T4: dim, a place is kept there; bright, the sound is at it; pulsing, on its way to it. All four flash as a harbor is entered.
	 * The side: how far up each of the sound's four sliders is, F1 at the •• end; for a second after a tap of the rocker, its stop: from the PLAY end up, from
	 * the •• end down, all four dim in the middle. Everything blinks slowly while it is stopped */
	static uint32_t tapped, entered;
	static uint8_t taps, enters;
	if (taps != hb_look.taps)
		taps = hb_look.taps, tapped = now | 1u;
	if (enters != hb_look.enters)
		enters = hb_look.enters, entered = now | 1u;
	if (tapped && now - tapped >= 1000u)
		tapped = 0;
	if (entered && now - entered >= 350u)
		entered = 0;
	const uint32_t w = now >> 1 & 255u;
	const int pulse = (int)(w < 128u ? w * 2u : 510u - w * 2u), dark = !hb_look.playing && (now & 1023u) >= 512u, r = hb_look.stop;
	for (int i = 0; i < 4; i++) {
		const float s = hb_look.s[i];
		int t = entered ? 255 : hb_look.going == i + 1 ? 20 + pulse * 9 / 10 : hb_look.at == i + 1 ? 255 : 22, p = 4 + (int)(251.0f * s * s);
		if (tapped)
			p = !r ? 40 : r > 0 ? (3 - i < r ? 255 : 0) : (i < -r ? 255 : 0);
		o->led_t[i] = (uint8_t)(dark ? t / 8 : t > 255 ? 255 : t);
		o->led_p[i] = (uint8_t)(dark ? p / 8 : p > 255 ? 255 : p);
	}
#ifdef HB_TOUR
	const int tl = tour_lights(now);
	if (tl == 1 && (now & 1023u) < 512u)
		o->led_p[3] = 255;              /* (the one next to PLAY blinks while the tour sails) */
	for (int i = 0; tl == 2 && i < 4; i++) {
		o->led_t[i] = (now >> 7 & 7u) == (uint32_t)i ? 255 : 0;
		o->led_p[i] = (now >> 7 & 7u) == (uint32_t)(4 + i) ? 255 : 0;
	}
#endif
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
