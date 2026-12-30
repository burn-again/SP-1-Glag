/* every note as it is played: notes RIG SECONDS SEED id=value ... ; prints step, who, midi, velocity, length, in scale or in the chord */
#include <stdio.h>
#include <stdlib.h>
static void noted_(int c, float m, float v, float s);
#define NOTED(c, m, v, s) noted_(c, m, v, s)
#include "lab.c"
static int blk;
static void noted_(int c, float m, float v, float s) { const signed char *q = SC[cs_]; int p = ((int)(m + 0.5f) - G.root - chs->semi * 0 + 1200) % 12, in = 0, ch = 0; for (int i = 0; i < q[0]; i++) if (q[1 + i] == p) in = 1; for (int k = 0; k < 4; k++) { const int t = (int)(chs->t[2] ? G.root + chs->semi + chs->t[k] : deg2m(cdeg + (q[0] == 7 ? 2 * k : k))); if ((t - (int)(m + 0.5f) + 1200) % 12 == 0) ch = 1; } printf("%.3f %d %.2f %.2f %.1f %d %d %d\n", stepn + stepf, c, m, v, s, in, ch, own_ & 4 ? 1 : c == 2); }
int main(int c, char **v) { lab_seed(atoi(v[3])); lab_init(); lab_load(atoi(v[1])); for (int i = 4; i < c; i++) { int k; float x; if (sscanf(v[i], "%d=%f", &k, &x) == 2) { lab_set(k, x); lab_apply(); } } float l[N], r[N]; const int n = atof(v[2]) * 500; for (blk = 0; blk < n; blk++) lab_block(l, r); return 0; }
