#include <stdio.h>
#include <stdlib.h>
extern int stepn_(void); extern float stepf_(void);
#define NOTED(c, m, v, s) printf("%.2f %d %.1f %.2f %.1f\n", stepn + stepf, c, (double)(m), (double)(v), (double)(s));
#include "lab.c"
int main(int c, char **v) { float l[N], r[N]; lab_seed(atoi(v[3])); lab_init(); lab_load(atoi(v[1])); for (int i = 4; i < c; i++) { int k; float x; if (sscanf(v[i], "%d=%f", &k, &x) == 2) { lab_set(k, x); lab_apply(); } } for (int i = 0; i < atof(v[2]) * 500; i++) lab_block(l, r); return 0; }
