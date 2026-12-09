/* SPDX-License-Identifier: MIT
 * Glag Lab's glue: the engine alone (no SP-1 controls), compiled to WebAssembly, for the page
 * that tries the light voices and the performance effects. Morph pads are offsets on the patch,
 * glided in and out here so a press never jumps. */
#include <stdint.h>
#include <string.h>
#include "glag_engine.h"

#define EXPORT __attribute__((visibility("default")))

void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
int memcmp(const void *a, const void *b, size_t n)
{
	const unsigned char *p = a, *q = b;
	for (; n; n--, p++, q++)
		if (*p != *q)
			return *p - *q;
	return 0;
}

static int16_t pcm[2 * 480];
static float fbuf[2 * 480];
static gl_patch base, now;
/* the morph's offsets: what the page asks for, and where the glide has got to (each channel's
 * controls, then the globals) */
static float m_tgt[GL_NCH * GL_NCP + GL_NGP], m_cur[GL_NCH * GL_NCP + GL_NGP];
static uint32_t m_tick;
static int cur_piece;
static float vol = 0.8f;

static float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
static void post_now(void)
{
	now = base;
	for (int c = 0; c < GL_NCH; c++)
		for (int p = 0; p < GL_NCP; p++)
			now.ch[c][p] = clamp01(base.ch[c][p] + m_cur[c * GL_NCP + p]);
	for (int g = 0; g < GL_NGP; g++)
		if (g != GP_ROOT && g != GP_MODE)
			now.g[g] = clamp01(base.g[g] + m_cur[GL_NCH * GL_NCP + g]);
	gl_post_patch(&now);
}

EXPORT void lab_init(uint32_t seed) { gl_init(seed); }
EXPORT int lab_npieces(void) { return GL_NPIECES; }
EXPORT const char *lab_name(int i) { return gl_piece_name(i); }
EXPORT const char *lab_voice_name(int v) { return (unsigned)v < GV_COUNT ? GL_VOICE_NAME[v] : ""; }
EXPORT int lab_voice(int c) { return base.voice[c & 3]; }
EXPORT float lab_tempo(void) { return gl_tempo_bpm(base.g[GP_TEMPO]); }
EXPORT int lab_reverb(void) { return base.space[GL_SP_REVERB]; }
EXPORT float lab_cost(void) { return gl_cost_est(&base, 0, 0, 0); }
EXPORT void lab_piece(int i, uint32_t seed)
{
	cur_piece = i;
	gl_piece(i, &base);
	for (int k = 0; k < GL_NCH * GL_NCP + GL_NGP; k++)
		m_tgt[k] = m_cur[k] = 0.0f;
	post_now();
	gl_fresh(seed);
	uint8_t st[4];
	float per;
	gl_piece_macro(i, st, &per);
	for (int c = 0; c < GL_NCH; c++)
		gl_macro(c, (float)st[c] / 4.0f, per);
	gl_play(1);
}
EXPORT void lab_perform(int what, float v) { gl_perform(what, v); }
EXPORT void lab_freeze(int on) { gl_freeze(on); }
EXPORT void lab_play(int on) { gl_play(on); }
EXPORT void lab_volume(float v) { vol = v; }
/* the morph: an offset for a channel's control (c 0..3) or a global (c 4) */
EXPORT void lab_morph(int c, int p, float d)
{
	if (c >= 0 && c < GL_NCH && p >= 0 && p < GL_NCP)
		m_tgt[c * GL_NCP + p] = d;
	else if (c == GL_NCH && p >= 0 && p < GL_NGP)
		m_tgt[GL_NCH * GL_NCP + p] = d;
}
EXPORT void lab_morph_clear(void)
{
	for (int k = 0; k < GL_NCH * GL_NCP + GL_NGP; k++)
		m_tgt[k] = 0.0f;
}
/* the instrument page: one channel played by keys, its patch set control by control */
EXPORT void lab_note(int c, int note, int vel) { gl_midi_note(c, note, vel); }
EXPORT void lab_keep(int mask) { gl_midi_keep(mask); }
EXPORT int lab_nvoices(void) { return GV_COUNT; }
EXPORT void lab_set_voice(int c, int v) { if ((unsigned)c < GL_NCH && (unsigned)v < GV_COUNT) { base.voice[c] = (uint8_t)v; post_now(); } }
EXPORT void lab_set_cp(int c, int p, float v) { if ((unsigned)c < GL_NCH && (unsigned)p < GL_NCP) { base.ch[c][p] = clamp01(v); post_now(); } }
EXPORT float lab_get_cp(int c, int p) { return ((unsigned)c < GL_NCH && (unsigned)p < GL_NCP) ? base.ch[c][p] : 0.0f; }
EXPORT void lab_set_gp(int g, float v) { if ((unsigned)g < GL_NGP) { base.g[g] = clamp01(v); post_now(); } }
EXPORT float lab_get_gp(int g) { return (unsigned)g < GL_NGP ? base.g[g] : 0.0f; }
EXPORT void lab_set_space(int i, int v) { if ((unsigned)i < GL_NSP) { base.space[i] = (uint8_t)v; post_now(); } }
EXPORT int lab_get_space(int i) { return (unsigned)i < GL_NSP ? base.space[i] : 0; }
EXPORT void lab_set_chx(int c, int v) { if ((unsigned)c < GL_NCH) { base.chx[c] = (uint8_t)v; post_now(); } }
EXPORT void lab_macro(int c, float depth, float per) { gl_macro(c, depth, per); }
/* the album: song mode's arcs, and each piece kept in its own key */
EXPORT void lab_song(int on) { gl_world(GW_SONG, on ? 1.0f : 0.0f); }
EXPORT void lab_key_hold(int on) { gl_world(GW_KEY_HOLD, on ? 1.0f : 0.0f); }
/* the space page: the tide, and what the space is doing */
EXPORT int lab_tide_info(int k) { int a[5]; gl_tide_info(&a[0], &a[1], &a[2], &a[3], &a[4]); return (unsigned)k < 5u ? a[k] : 0; }
EXPORT int lab_tide_kind_at(int s) { return gl_tide_kind_at(s); }
EXPORT int lab_tide_bars_at(int s) { return gl_tide_bars_at(s); }
EXPORT void lab_tide(int what, float v) { gl_tide(what, v); }
EXPORT float lab_space_now(int k) { return gl_space_now(k); }
EXPORT void lab_phrase_style(int st) { gl_phrase_style(st); }
EXPORT void lab_room_noir(float k, float e) { gl_room_noir(k, e); }
EXPORT void lab_env_shape(int on) { gl_env_shape(on); }
EXPORT int lab_prog_step(void) { return gl_prog_step(); }
EXPORT void lab_citypop_style(int b) { gl_citypop_style(b); }
EXPORT int lab_cp2_section(void) { return gl_cp2_section(); }
EXPORT void lab_cp2_style(int b) { gl_cp2_style(b); }
EXPORT int lab_cp2_nsec(void) { return gl_cp2_nsec(); }
EXPORT int lab_cp2_kind(int s) { return gl_cp2_kind(s); }
EXPORT int lab_cp2_bars(int s) { return gl_cp2_bars(s); }
EXPORT void lab_cp2_demo(int k, int v) { gl_cp2_demo(k, v); }
EXPORT int lab_cp2_key(void) { return gl_cp2_key(); }
EXPORT void lab_cp2_shift(int n) { gl_cp2_shift(n); }
/* the note log, for the page's MIDI file */
EXPORT void lab_nlog(int on) { gl_nlog(on); }
EXPORT int lab_nlog_n(void) { return gl_nlog_n(); }
EXPORT const uint32_t *lab_nlog_t(void) { return gl_nlog_t(); }
EXPORT const uint32_t *lab_nlog_i(void) { return gl_nlog_i(); }
EXPORT int lab_nlog_sn(void) { return gl_nlog_sn(); }
EXPORT const uint32_t *lab_nlog_st(void) { return gl_nlog_st(); }
EXPORT int lab_cp2_world(void) { return gl_cp2_world(); }
EXPORT int lab_gg_info(int k) { return gl_gg_info(k); }
EXPORT int lab_wm_info(int k) { return gl_wm_info(k); }
EXPORT void lab_world_style(int v) { gl_world_style(v); }
EXPORT int lab_wm_sec(int s, int w) { return gl_wm_sec(s, w); }
EXPORT int lab_xp_info(int k) { return gl_xp_info(k); }
EXPORT int lab_xp_sec(int s, int w) { return gl_xp_sec(s, w); }
EXPORT void lab_prog_force(int n) { gl_prog_force(n); }
EXPORT void lab_scale_force(int n) { gl_scale_force(n); }
EXPORT int lab_harm_info(int k) { return gl_harm_info(k); }
EXPORT float lab_glow(int c) { return gl_glow[c & 3]; }
EXPORT float lab_beat(void) { return gl_beat; }
EXPORT int lab_ducked(void) { return gl_ducked(); }
/* n frames (a multiple of 48, at most 480), as interleaved float; the morph glides here (~0.3 s) */
EXPORT float *lab_render(uint32_t n)
{
	if ((++m_tick & 3u) == 0u) {
		int moving = 0;
		for (int k = 0; k < GL_NCH * GL_NCP + GL_NGP; k++) {
			const float d = m_tgt[k] - m_cur[k];
			if (d > 0.002f || d < -0.002f) {
				m_cur[k] += d * 0.12f;
				moving = 1;
			} else if (d != 0.0f) {
				m_cur[k] = m_tgt[k];
				moving = 1;
			}
		}
		if (moving)
			post_now();
	}
	gl_render(pcm, n, vol);
	for (uint32_t i = 0; i < 2u * n; i++)
		fbuf[i] = (float)pcm[i] * (1.0f / 32768.0f);
	return fbuf;
}
