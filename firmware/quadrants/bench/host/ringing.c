/* what one ringing note, bubble or drum costs. Two programs: with -DHOST the engine counts what rings, on the chip model the same blocks are weighed.
 * Jobs 0-19 are the voices in the starting harbor, 20-31 kits of twelve makes, 32-34 bubbles; the host also counts the mixes */
#include <stdint.h>
volatile uint32_t mark; volatile int32_t tag, units;
static int on_, rig_;
#define MARK(slot, on) do { if (on_ && ((slot) == 99) == (on_ == 2)) { if (on) { tag = (rig_ * 100 + (slot)) << 4; mark = 1; } else { mark = 2; mark = 4; } } } while (0)
#include "lab.c"
static float l[N], r[N];
static const unsigned char J_[] = {27, 28, 29, 30, 31, 32, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 96, 97, 98, 99, 100, 101, 102, 103};
/* 0-19 each voice in the starting harbor, 20-31 kits of twelve makes, 32-34 bubbles thin, usual, thick */
static const unsigned char KT[12][4] = {{1, 15, 25, 34}, {2, 16, 26, 38}, {5, 20, 28, 24}, {4, 21, 29, 40}, {9, 12, 33, 10}, {13, 14, 30, 11}, {7, 17, 31, 36}, {8, 23, 32, 39}, {3, 18, 27, 37}, {6, 22, 35, 34}, {10, 13, 32, 23}, {14, 19, 25, 35}};
static void job(int j) { lab_load(75); if (j < 20) lab_set(2, j + 1); else if (j < 32) { lab_set(3, 5); lab_apply(); for (int q = 0; q < 4; q++) lab_set(104 + q, KT[j - 20][q]); } else { lab_set(4, 2); lab_apply(); lab_set(18 + 4 * 4, 0.2f + 0.25f * (j - 32)); } lab_apply(); }
#ifndef HOST
int main(void) { lab_init(); for (int j = FROM; j < 35; j += 4) { on_ = 0; rig_ = j; job(j); for (int i = 0; i < 700; i++) lab_block(l, r); on_ = 1; for (int i = 0; i < 1700; i++) lab_block(l, r); } mark = 3; for (;;) ; }
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
static void reset(void) { uint32_t *s = &_sidata, *d = &_sdata; while (d < &_edata) *d++ = *s++; for (d = &_sbss; d < &_ebss;) *d++ = 0; main(); }
__attribute__((used, section(".vectors"))) const void *vectors[2] = {&_estack, (void *)reset};

#else
#include <stdio.h>
int main(void) { static const unsigned char M[] = {27, 28, 29, 30, 31, 32, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 96, 97, 98, 99, 100, 101, 102, 103};
	lab_init(); for (int j = 0; j < 69; j++) { if (j < 35) job(j); else lab_load(M[j - 35]); for (int i = 0; i < 700; i++) lab_block(l, r); lab_tally(-1); for (int i = 0; i < 1700; i++) lab_block(l, r); printf("%d %d %d", j < 35 ? j : 1000 + M[j - 35], (int)lab_get(2), (int)lab_get(6)); for (int k = 0; k < 10; k++) printf(" %.4f", lab_tally(k) / 1700.0); puts(""); } return 0; }
#endif
