/* renders: nat OUT.f32 rig seconds [f0 f1 f2 f3 rock] */
#include <stdio.h>
#include <stdlib.h>
#include "lab.h"
int main(int c, char **v) { FILE *f = fopen(v[1], "wb"); lab_seed(c > 9 ? atoi(v[9]) : 77); lab_init(); lab_load(atoi(v[2])); if (c > 8) lab_rock(atoi(v[8])); for (int i = 0; i < 4 && c > 4 + i; i++) if (atof(v[4 + i]) >= 0) lab_fader(i, atof(v[4 + i])); float l[N], r[N], o[2 * N]; const int n = atof(v[3]) * 500; for (int b = 0; b < n; b++) { lab_block(l, r); for (int i = 0; i < N; i++) o[2 * i] = l[i], o[2 * i + 1] = r[i]; fwrite(o, 4, 2 * N, f); } fclose(f); return 0; }
