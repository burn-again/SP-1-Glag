/* SPDX-License-Identifier: MIT
 * Side A's textures for the composer: texs.c as it is, and the little it asks of Quadrants' clock, chords and dice. */
#include "../qd_core.h"
#include "cx.h"
static uint32_t dice = 1;
float rf(void) { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; return (float)(dice >> 8) * (1.0f / 16777216.0f); }
int ri(int n) { return (int)((dice >> 8) % (uint32_t)n); }
float ramp01(float x, float a, float b) { return b <= a ? (x >= a ? 1.0f : 0.0f) : clamp01((x - a) / (b - a)); }
loop_t lp[QD_ALL];
float fs[QD_QUADS];
static float ms_ = 125.0f; static int from_, len_ = 64; static int pcs[5], npc;
float step_ms(void) { return ms_; }
uint32_t chord_at(uint32_t k) { (void)k; return (uint32_t)from_; }
int chord_steps(void) { return len_; }
int in_chord(int note) { for (int i = 0; i < npc; i++) if ((note + 120 - pcs[i]) % 12 == 0) return 1; return 0; }
const lane_def *ld(int l) { return &TEX[vw.preset[2]].lane[l % QD_LANES]; }
static float dens_(int l) { return clamp01(ld(l)->dens0 + (ld(l)->dens1 - ld(l)->dens0) * fs[2] + 0.35f * (vw.lane[l].lfo - 0.5f)); }
float loud(int l, float accent) { const qd_lane_view *v = &vw.lane[l]; return clamp01(ld(l)->vel * v->level * accent * (0.45f + 0.55f * v->lfo)); }
int turn(int l, uint32_t k)
{
	const lane_def *d = ld(l); if (k % d->div) return -1;
	const int s = (int)(k / d->div % d->len); vw.lane[l].pos = (uint8_t)s;
	if (s == 0 && k && rf() < 0.5f) { const int j = (int)(rf() * (d->len - 0.01f)); lp[l].odd[j] = rf(); lp[l].when[j] = rf(); }
	return vw.lane[l].level >= 0.02f && lp[l].when[s] <= dens_(l) ? s : -1;
}
void shown(int l, int note, int vel, int ms) { (void)l; (void)note; (void)vel; (void)ms; }
/* what else texs.c would mix: nothing here */
struct side_ side;
void tune_around(int src, int q, void (*mix)(float *, float *, float *, float *), float *hl, float *hr, float *e, float *v) { (void)src; (void)q; (void)mix; (void)hl; (void)hr; (void)e; (void)v; }
#define NIL(n) void n(float *a, float *b, float *c, float *d) { (void)a; (void)b; (void)c; (void)d; }
NIL(room_mix) NIL(saws_mix) NIL(bells_mix)
void side_mix(float *a, float *b) { (void)a; (void)b; }
#include "../texs.c"
static int kind_ = -1; static float far_, g_;
static void notes_(void)
{
	for (int l = 6; l < 9; l++) { const lane_def *d = ld(l); if (!d->base) continue; int n[5]; for (int i = 0; i < npc; i++) { int x = pcs[i]; while (x < d->base) x += 12; while (x >= d->base + 12) x -= 12; int j = i; for (; j > 0 && n[j - 1] > x; j--) n[j] = n[j - 1]; n[j] = x; } if (npc) for (int s = 0; s < d->len; s++) { const int t = lp[l].tone[s]; vw.lane[l].note[s] = (uint8_t)(n[t % npc] + 12 * (t / npc)); } }
}
void cx_tex_chord(const int *pc, int n) { npc = n > 5 ? 5 : n; for (int i = 0; i < npc; i++) pcs[i] = pc[i]; if (kind_ >= 0) notes_(); }
void cx_tex_kind(int k, uint32_t seed)
{
	kind_ = k; vw.playing = 1; if (k < 0) { fs[2] = 0.0f; return; }
	dice = seed * 2654435761u | 1u; vw.preset[2] = (uint8_t)k;
	for (int l = 6; l < 9; l++) { const lane_def *d = ld(l); vw.lane[l].len = d->len; vw.lane[l].div = d->div; for (int s = 0; s < QD_MAXSTEPS; s++) { lp[l].tone[s] = (int8_t)(rf() * (d->span - 0.01f)); lp[l].when[s] = rf(); lp[l].odd[s] = rf(); } lp[l].phase = (uint32_t)(rf() * 4294967040.0f); }
	TEX[k].rolled(); notes_();
}
void cx_tex_level(float far, float gain__) { far_ = far; g_ = gain__; }
void cx_tex_step(uint32_t k, int from, int len, float ms)
{
	from_ = from; len_ = len; ms_ = ms; if (kind_ < 0) return;
	for (int l = 6; l < 9; l++) { const lane_def *d = ld(l); lp[l].phase += 4294967295u / (uint32_t)(d->cycles * d->len * d->div); const float x = (float)(int32_t)lp[l].phase * (1.0f / 2147483648.0f), a = x < 0.0f ? -x : x; vw.lane[l].lfo = 0.5f + 2.0f * x * (1.0f - a); vw.lane[l].level = ramp01(fs[2], d->enter, d->full); }
	TEX[kind_].step(k);
}
void cx_tex_ms(float *hl, float *hr, float *e, float *v)
{
	if (kind_ < 0 && !ng && !busy) return;
	const float to = kind_ < 0 ? 0.0f : g_ > 0.02f ? far_ : 0.0f; fs[2] += (to - fs[2]) * 0.004f; gain[2] += (g_ - gain[2]) * 0.01f; if (kind_ >= 0 && TEX[kind_].tick) TEX[kind_].tick(0); mix_own(hl, hr, e, v);
}
uint8_t saws_on, bells_on;
void box_rolled(void) {}
void box_step(uint32_t k) { (void)k; }
void box_tick(uint32_t i) { (void)i; }
void box_patch(float *c) { (void)c; }
const lane_def BOX[QD_LANES] = {{0}};            /* (its music box is not among them) */
