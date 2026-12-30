/* renders: mk OUT.f32 rig seconds seed id=value ...   (several buses: MKB=1 writes l r and the four taps) */
#include <stdio.h>
#include <stdlib.h>
#include "lab.h"
int main(int c, char **v) { FILE *f = fopen(v[1], "wb"); lab_seed(atoi(v[4])); lab_init(); lab_load(atoi(v[2])); for (int i = 5; i < c; i++) { int k; float x; if (sscanf(v[i], "%d=%f", &k, &x) == 2) { lab_set(k, x); lab_apply(); } } float l[N], r[N]; const int n = atof(v[3]) * 500, all = getenv("MKB") != 0; for (int b = 0; b < n; b++) { lab_block(l, r); for (int i = 0; i < N; i++) { float o[6] = {l[i], r[i], lab_bus(0)[i], lab_bus(1)[i], lab_bus(2)[i], lab_bus(3)[i]}; fwrite(o, 4, all ? 6 : 2, f); } } fclose(f); return 0; }
