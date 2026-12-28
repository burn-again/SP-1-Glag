/* what v23 plays in one harbor from one seed: every note, hit and chord, and what was dealt. host H SEED SECONDS > file */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lt_page.c"
int main(int c, char **v)
{
	const int h = atoi(v[1]), T = atoi(v[3]) * 100; (void)c;
	uint32_t seed = (uint32_t)atoi(v[2]);
	lc_look(0);
	for (int g = 0; g < 13; g++) lc_part(g, 0, 1.0f);
	for (int e = 0; e < 6; e++) lc_fx(e, 0);
	lw_time_set(1.0f);
	lc_init(seed); lc_quiet(1);
	static char was[400], now[400]; uint32_t cc = 0xffffffffu; int sec = -9, gl = -9;
	for (int i = 0; i < T; i++) {
		lw_faders((float)(h >> 3 & 1), (float)(h >> 2 & 1), (float)(h >> 1 & 1), (float)(h & 1));
		lc_tick();
		const ll_out *o = &E.out; const ll_deal *d = &E.d;
		snprintf(now, sizeof now, "src=%s shape=%d gap=%d spread=%d thr=%.2f loop=%d reg=%d kmove=%d mret=%.2f home=%.2f space=%.2f sparse=%.2f arc=%d ga=%d gb=%d adv=%.2f round=%d key=%d fam=%d mode=%d rolls=%u", LL_SOURCE_NAME[E.src_type], E.cfg.shape, E.cfg.gapgen, o->spread, (double)E.cfg.spread_threshold, o->pat_len, d->reg, d->kmove, (double)d->mret, (double)d->home_p, (double)d->space_k, (double)d->sparse_k, o->arc_shape, E.gprog_a, E.gprog_b, (double)o->adventure, E.v_loop, o->key, o->family, o->scale, o->rolls);
		const int eq = !strcmp(now, was);
		if (!eq) { printf("D %.2f %s\n", i * 0.01, now); strcpy(was, now); }
		if (o->chord_count != cc) { cc = o->chord_count; printf("C %.2f %d %d %d", i * 0.01, o->chord, o->chord_root, o->gchord ? o->chord_n : 0); for (int k = 0; k < 7; k++) printf(" %d", ll_midi(&E, o->chord + k)); printf(" %d\n", o->key); }
		if (o->section != sec || o->glue != gl) { sec = o->section; gl = o->glue; printf("S %.2f %d %d %d\n", i * 0.01, sec, gl, o->lift); }
		if (i % 100 == 0) printf("A %d %.2f %u %d %.3f\n", i / 100, (double)o->arc, (unsigned)E.step_n, o->bar_len, (double)o->phrase);
		for (int k = 0; k < lt_evn; k++) { const float *e = lt_ev + LT_EVW * k; const int kd = (int)e[1]; if (kd == LE_OFF) continue; printf("E %.3f %d %d %.2f %.3f %.2f %.0f %u\n", i * 0.01 + e[0] / 48000.0, kd, (int)e[2], (double)e[3], (double)e[4], (double)e[5], (double)e[8], (unsigned)E.step_n); if (kd == 4) printf("P %.3f %d %.0f %.0f %.0f %.0f %.0f\n", i * 0.01 + e[0] / 48000.0, (int)e[2], (double)e[3], (double)e[4], (double)e[5], (double)e[6], (double)e[7]); }
	}
	return 0;
}
