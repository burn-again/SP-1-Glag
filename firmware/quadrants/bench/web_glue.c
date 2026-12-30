/* SPDX-License-Identifier: MIT */
#include "lab.h"
static float l[N], r[N];
float *lab_l(void) { return l; }
float *lab_r(void) { return r; }
void lab_run(void) { lab_block(l, r); }
