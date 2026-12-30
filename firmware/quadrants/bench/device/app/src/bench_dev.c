/* SPDX-License-Identifier: MIT
 * The sound bench on the SP-1: its sliders and buttons read, its lights lit, and the tour's table on the serial port. What the buttons mean is in bp.c. It
 * makes the calls the shell's main.c and sp1_audio.c expect (glui_*, ll_dev_*, and the few gl_* of Glag's engine they name), as Quadrants' qd_dev.c does.
 * VOL and the power gesture are the shell's. */
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/sys/printk.h>
#include <app_version.h>
#include "glag_ui.h"
#include "sp1_audio.h"
#include "sp1_controls.h"
#include "sp1_logbuf.h"
#include "bp.h"

/* ---- main writes, audio reads ---- */
static volatile float want_f[4], want_hold[4] = {-1, -1, -1, -1};
static volatile uint32_t want_b, want_ask, wakes;       /* want_ask: a count, then the setting + 1, then the stop + 8 */

static void ask(int at, int rock) { want_ask = ((want_ask & 0xFFFF0000u) + 0x10000u) | (uint32_t)(at + 1) << 8 | (uint32_t)(rock + 8); }
static void stacks(const struct k_thread *t, void *least)
{
	const char *n = k_thread_name_get((k_tid_t)t);
	if (n && !strcmp(n, "audio"))
		(void)k_thread_stack_space_get(t, (size_t *)least);
}
static void tour_end(void)
{
	struct sp1_audio_stats as;
	size_t least = 0;
	sp1_audio_stats(&as);
	k_thread_foreach_unlocked(stacks, &least);
	printk("BENCH stream fail %u, restarts %u, lost %u/%u; the audio stack never used %u B\n", (unsigned)as.write_fails, (unsigned)as.restarts, (unsigned)as.tx_lost,
	       (unsigned)as.tx_rebuilt, (unsigned)least);
}
#define TOUR_PRINTF printk
#define TOUR_LOCK k_sched_lock          /* (the audio thread outranks this one; no interrupt touches the counts) */
#define TOUR_UNLOCK k_sched_unlock
#define TOUR_ASK ask
#define TOUR_HOLD(f, v) (want_hold[f] = (v))
#define TOUR_VERSION "Sound bench " APP_VERSION_STRING " (" BENCH_COMMIT ")"
#include "bp_tour.h"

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

/* ---- the audio thread ---- */
void ll_dev_render(int16_t *b, int n, float fade)
{
	static uint32_t asked;
	if (!__atomic_load_n(&wakes, __ATOMIC_ACQUIRE)) {       /* (not before the sliders have been read) */
		memset(b, 0, (size_t)n * 4u);
		return;
	}
	for (int f = 0; f < 4; f++) {
		bp_fader(f, want_f[f]);
		bp_hold(f, want_hold[f]);
	}
	bp_buttons(want_b);
	const uint32_t a = want_ask;
	if (a != asked) {
		asked = a;
		bp_ask((int)(a >> 8 & 255u) - 1, (int)(a & 255u) - 8);
	}
	bp_render(b, n, fade);
}
void ll_dev_mono(int on) { bp_mono(on); }
int ll_dev_is_mono(void) { return bp_is_mono(); }
void ll_dev_load(float load) { bp_load(load); tour_load(load); }

/* ---- the shell's calls ---- */
static gl_patch none;
static uint8_t entering;
void glui_init(void) { bp_init(k_cycle_get_32() | 1u); }
void glui_enter(void) { entering = 1; }
void glui_restart(int i) { (void)i; }
const gl_patch *glui_patch(void) { return &none; }
void glui_track(int *piece, int *mode, uint32_t *ui_seed, uint32_t *fresh_seed) { *piece = -1; *mode = 0; *ui_seed = *fresh_seed = 0; }
/* Glag's engine isn't in here: what the shell still names of it */
void gl_init(uint32_t seed) { (void)seed; }
void gl_fresh(uint32_t seed) { (void)seed; }
int glui_city_shift(void) { return 0; }
void gl_load(float frac) { (void)frac; }
void gl_prof_hook(volatile const uint32_t *cycles, volatile const uint32_t *misses) { (void)cycles; (void)misses; }
const char *gl_piece_name(int i) { (void)i; return "-"; }
const char *const GL_VOICE_NAME[GV_COUNT] = {"-"}, *const GL_DIST_NAME[GD_COUNT] = {"-"}, *const GL_REVERB_NAME[GR_COUNT] = {"-"}, *const GL_SHIMMER_NAME[GS_COUNT] = {"-"};

/* the ADC's noise held out, as qd_dev.c does; more of it while the rocker is held and the shell corrects the sliders for the voltage it draws */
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
void glui_tick(uint32_t now, const gl_input *in, gl_ui_out *o)
{
	const uint16_t b = in->buttons;
	for (int f = 0; f < 4; f++)
		want_f[f] = in->fader[f];
	uint32_t down = ladder(now) | (b >> GB_FFWD & 1u ? BB_FFWD : 0u) | (b >> GB_RWD & 1u ? BB_RWD : 0u) | (b >> GB_FN & 1u ? BB_FN : 0u);
	if (entering) {
		entering = 0;
		ask(bp_look.at, 9);
		tour_enter(now);
		__atomic_store_n(&wakes, wakes + 1u, __ATOMIC_RELEASE);
	}
	down = tour_tick(now, in->fader, down);
	want_b = down;
	tour_port(now);
	sp1_logbuf_hold(true);                  /* (the table is kept here already: it would push the stored log out) */
	tour_print();
	sp1_logbuf_hold(false);

	/* the lights. Above T1 to T4 the column, on the side from the •• end which of its settings: 1 is T1 alone, 5 T1 again, 9 T1 once more. The side's last
	 * light blinks while the tour measures. For a second after a tap of the rocker the side shows its stop: from the PLAY end up, from the •• end down */
	static uint32_t shown;
	static uint8_t taps;
	if (taps != bp_look.taps) {
		taps = bp_look.taps;
		shown = now;
	}
	const int at = bp_look.at, r = bp_look.rock, show = !bp_look.ready ? 60 : bp_look.playing || (now & 1023u) < 512u ? 255 : 40, tl = tour_lights(now);
	for (int i = 0; i < 4; i++) {
		if (b >> GB_FN & 1u)
			o->led_t[i] = !(bp_look.has >> i & 1u) ? 0 : bp_look.mute >> i & 1u ? 25 : 255;
		else
			o->led_t[i] = (at & 3) == i ? show : 0;
		o->led_p[i] = tl == 1 && i == 3 ? 200 : at >> 2 == i ? show : 0;
		if (shown && now - shown < 1000u && TR.on * !TR.over * !TR.paused == 0)
			o->led_p[i] = !r ? 40 : r > 0 ? (3 - i < r ? 255 : 0) : (i < -r ? 255 : 0);
		if (tl == 2) {
			o->led_t[i] = (now >> 7 & 7u) == (uint32_t)i ? 255 : 0;
			o->led_p[i] = (now >> 7 & 7u) == (uint32_t)(4 + i) ? 255 : 0;
		}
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
