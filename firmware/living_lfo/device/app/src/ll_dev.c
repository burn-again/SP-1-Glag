/* SPDX-License-Identifier: MIT
 * The Living LFO on the SP-1, in place of Glag's controls (glag_ui.c): the same glui_* calls
 * main.c makes, so Glag's firmware (Wakes' board, power, controls, LEDs, audio) runs it as is.
 *
 * Two threads. main.c's control tick calls glui_tick(): it reads the faders and buttons, turns
 * presses into commands on a small queue and shows the LEDs the audio thread left. The audio
 * thread calls ll_dev_render() for each I2S block: it takes the commands, ticks the engine every
 * 480 frames (100 Hz, as the page), places each tick's events in it, and renders the lean
 * synth (with Glag's voices) straight into the block.
 *
 * Controls (the page's default, "scenes; shift: roles"):
 *   faders          the four modulators (the harbor is where they sit)
 *   T1-T4 tap       fade to that scene (if saved)       hold 5 s: save what plays now there
 *   "••" + T1..T4   hold (the arp's loop), roll again, lock the harmony, drop
 *   FFWD / RWD      time faster / slower                "••" + FFWD / RWD: the note source
 *   PLAY            start / stop new notes
 *   VOL             the output level (Wakes', in main.c)
 */
#include <string.h>
#include <zephyr/kernel.h>
#include "glag_ui.h"
#include "living_lfo.h"
#include "ll_synth.h"

#define TICK 480                        /* frames a tick at 48 kHz (cfg.tick_hz 100) */
#define CHUNK 96
#define HOLD_MS 5000u
#define TAP_MS 1000u

enum { C_NONE, C_HOLD, C_ROLL, C_LOCK, C_DROP, C_GO, C_SAVE, C_TIME, C_SRC, C_PLAY, C_RESTART };

/* ---- the command queue: main writes, audio reads ---- */
#define QN 32u
static volatile uint8_t q_op[QN];
static volatile int8_t q_arg[QN];
static volatile uint32_t q_w, q_r;
static void push(int op, int arg)
{
	const uint32_t w = q_w;
	if (w - q_r >= QN)
		return;
	q_op[w % QN] = (uint8_t)op;
	q_arg[w % QN] = (int8_t)arg;
	__atomic_store_n(&q_w, w + 1u, __ATOMIC_RELEASE);
}

/* ---- what main hands the audio thread, and back ---- */
static volatile float fad[4];
static volatile uint8_t led_t[4], led_p[4];
static volatile uint8_t st_held, st_locked, st_drop, st_scenes, st_playing = 1;
static volatile int8_t st_scene_at = -1;

/* ---- the audio thread's ---- */
static ll_engine E;
static ll_event ev[LL_MAX_EVENTS];
static int ev_at[LL_MAX_EVENTS], nev, evi, tpos = TICK, ready;
static int drop_on, play_on = 1;
static uint32_t seed0 = 1u;
static float L[CHUNK], R[CHUNK];

static void start(uint32_t seed)
{
	ll_config cfg;
	ll_config_default(&cfg);
	cfg.harbor_modes = 2;                   /* (the page's defaults) */
	cfg.latch_s = 16.0f;
	cfg.roll = 1;
	cfg.time_shapes = 1;
	cfg.grid_lock = 1;
	cfg.phrasing = 1;
	cfg.gchords = 1;
	cfg.melody = 1;
	ll_init(&E, &cfg, seed);
	ll_source_set(&E, LL_SRC_LOGISTIC);
	ls_init(seed ^ 0xA5A5A5A5u);
	ls_volume(0.7f);
	drop_on = 0;
	play_on = 1;
	tpos = TICK;
	nev = evi = 0;
	ready = 1;
}

static void take(void)
{
	uint32_t r = q_r;
	const uint32_t w = __atomic_load_n(&q_w, __ATOMIC_ACQUIRE);
	for (; r != w; r++) {
		const int a = q_arg[r % QN];
		switch (q_op[r % QN]) {
		case C_HOLD: ll_hold(&E, !E.out.held); break;
		case C_ROLL: ll_reroll(&E); break;
		case C_LOCK: ll_lock(&E, !E.out.locked); break;
		case C_DROP: drop_on = !drop_on; ls_drop(drop_on); break;
		case C_GO: ll_scene_go(&E, a); break;
		case C_SAVE: ll_scene_save(&E, a); break;
		case C_TIME: ll_time_step(&E, a); break;
		case C_SRC: ll_source_cycle(&E, a); break;
		case C_PLAY: play_on = !play_on; ll_play(&E, play_on); break;
		case C_RESTART: start(seed0 = seed0 * 1664525u + 1013904223u); break;
		default: break;
		}
	}
	__atomic_store_n(&q_r, r, __ATOMIC_RELEASE);
}

static void tick(void)
{
	take();
	float f[4];
	for (int i = 0; i < 4; i++)
		f[i] = fad[i];
	ll_faders(&E, f);
	nev = ll_tick(&E, ev, LL_MAX_EVENTS);
	ls_control(&E);
	int pos = 0;
	for (int i = 0; i < nev; i++) {         /* (as ll_render.c places them) */
		int at = (int)(ev[i].frac * (float)TICK);
		at = at < pos ? pos : at > TICK - 1 ? TICK - 1 : at;
		ev_at[i] = pos = at;
	}
	evi = 0;
	tpos = 0;
	for (int i = 0; i < 4; i++) {
		led_t[i] = E.out.led_track[i];
		led_p[i] = E.out.led_side[i];
	}
	st_held = (uint8_t)E.out.held;
	st_locked = (uint8_t)E.out.locked;
	st_drop = (uint8_t)drop_on;
	st_scenes = E.out.scenes;
	st_scene_at = (int8_t)E.out.scene_at;
	st_playing = (uint8_t)play_on;
}

static void out(int16_t *b, int n, float g)
{
	ls_render(L, R, n);
	g *= 32767.0f;
	for (int i = 0; i < n; i++) {
		float l = L[i] * g, r = R[i] * g;
		l = l > 32767.0f ? 32767.0f : l < -32768.0f ? -32768.0f : l;
		r = r > 32767.0f ? 32767.0f : r < -32768.0f ? -32768.0f : r;
		b[2 * i] = (int16_t)l;
		b[2 * i + 1] = (int16_t)r;
	}
}

/* the audio thread: n stereo frames into b (interleaved, 16-bit) */
void ll_dev_render(int16_t *b, int n, float fade)
{
	if (!ready) {
		memset(b, 0, (size_t)n * 4u);
		return;
	}
	while (n > 0) {
		if (tpos >= TICK)
			tick();
		int end = tpos + n;
		end = end > TICK ? TICK : end;
		while (tpos < end) {
			int stop = end;
			if (evi < nev && ev_at[evi] < stop)
				stop = ev_at[evi];
			while (tpos < stop) {
				const int k = stop - tpos > CHUNK ? CHUNK : stop - tpos;
				out(b, k, fade);
				b += 2 * k;
				n -= k;
				tpos += k;
			}
			while (evi < nev && ev_at[evi] <= tpos && ev_at[evi] < end) {
				ls_clock(((float)ev[evi].tick + ev[evi].frac) / E.cfg.tick_hz);
				ls_event(&ev[evi]);
				evi++;
			}
		}
	}
}

/* the audio thread, after each block: its render's share of the block's time. Smoothed over
 * about 40 ms; past 0.9 the synth's own textures drop out (Glag's voices play on, and Glag's
 * governor sheds its notes by the same measure); back below 0.7 for two seconds, they return */
static float load_s;
static int shed, calm;
void ll_dev_load(float load)
{
	load_s += (load - load_s) * 0.05f;
	if (!shed && load_s > 0.9f) {
		shed = 1;
		calm = 0;
		ls_shed(1);
	} else if (shed) {
		calm = load_s < 0.7f ? calm + 1 : 0;
		if (calm > 1000) {
			shed = 0;
			ls_shed(0);
		}
	}
}

/* ---- Glag's control calls, for main.c ---- */
static gl_patch none;
static uint16_t was_b;
static uint32_t t_down[4];
static uint8_t t_used[4], t_saved[4];
static uint8_t fn_used;

void glui_init(void)
{
	seed0 = k_cycle_get_32() | 1u;
	start(seed0);
}
void glui_enter(void) { push(C_RESTART, 0); }
void glui_restart(int i) { (void)i; }
const gl_patch *glui_patch(void) { return &none; }
void glui_faders_condition(gl_input *in, int hold) { (void)in; (void)hold; }
void glui_track(int *piece, int *mode, uint32_t *ui_seed, uint32_t *fresh_seed)
{
	*piece = -1;
	*mode = 0;
	*ui_seed = *fresh_seed = seed0;
}
#ifdef GL_CITY_TEST
int glui_city_shift(void) { return 0; }
#endif

static uint8_t mx(uint8_t a, uint8_t b) { return a > b ? a : b; }

void glui_tick(uint32_t now, const gl_input *in, gl_ui_out *o)
{
	for (int i = 0; i < 4; i++)
		fad[i] = in->fader[i];
	const uint16_t b = in->buttons, dn = b & (uint16_t)~was_b, up = was_b & (uint16_t)~b;
	const int fn = (b >> GB_FN) & 1;
	if ((dn >> GB_FN) & 1)
		fn_used = 0;
	for (int v = 0; v < 4; v++) {
		const uint16_t m = (uint16_t)(1u << (GB_T1 + v));
		if (dn & m) {
			t_down[v] = now;
			t_used[v] = t_saved[v] = 0;
			if (fn) {               /* the roles act at once */
				static const uint8_t role[4] = {C_HOLD, C_ROLL, C_LOCK, C_DROP};
				push(role[v], 0);
				t_used[v] = 1;
				fn_used = 1;
			}
		}
		if ((b & m) && !t_used[v] && !t_saved[v] && now - t_down[v] >= HOLD_MS) {
			push(C_SAVE, v);
			t_saved[v] = 1;
		}
		if ((up & m) && !t_used[v] && !t_saved[v] && now - t_down[v] < TAP_MS &&
		    ((st_scenes >> v) & 1u))
			push(C_GO, v);
	}
	if (dn & (1u << GB_FFWD)) {
		push(fn ? C_SRC : C_TIME, +1);
		fn_used |= (uint8_t)fn;
	}
	if (dn & (1u << GB_RWD)) {
		push(fn ? C_SRC : C_TIME, -1);
		fn_used |= (uint8_t)fn;
	}
	if (dn & (1u << GB_PLAY))
		push(C_PLAY, 0);
	was_b = b;

	/* LEDs: each modulator on its T, a saved scene lit under it, the one sounding full; with
	 * "••" held, the roles' states; the play row the coupling */
	for (int v = 0; v < 4; v++) {
		uint8_t l = (uint8_t)(led_t[v] >> 1);
		if ((st_scenes >> v) & 1u)
			l = mx(l, 60);
		if (st_scene_at == v)
			l = 255;
		if ((b >> (GB_T1 + v)) & 1u && !t_used[v])
			l = t_saved[v] ? 255 : (uint8_t)(40 + (now - t_down[v]) * 200u / HOLD_MS);
		if (fn) {
			const uint8_t on = v == 0 ? st_held : v == 2 ? st_locked : v == 3 ? st_drop : 0;
			l = on ? 255 : 20;
		}
		o->led_t[v] = l;
		o->led_p[v] = st_playing ? led_p[v] : (uint8_t)(led_p[v] >> 3);
	}
	o->volume = 1.0f;
	o->fade = 1.0f;
	o->save_slot = 0;
	o->page = o->channel = o->piece = 0;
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
	(void)fn_used;
}
