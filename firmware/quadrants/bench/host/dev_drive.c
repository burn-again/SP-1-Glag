/* what the driving costs: the same mix with four silent lanes that move nothing, then with more and more of it. tag = case << 4 */
#include <stdint.h>
volatile uint32_t mark; volatile int32_t tag, units;
static int on_, cs__;
#define MARK(slot, on) do { if (on_ && (slot) >= 24 && (slot) < 26) { if (on) { tag = (cs__ + 100 * ((slot) - 23)) << 4; mark = 1; } else { mark = 2; mark = 4; } } } while (0)
#include "lab.c"
static float l[N], r[N];
static void put(int i, float v) { lab_set(i, v); lab_apply(); }
static void lane(int q, int k, float v) { put(I_DRIVE + 1 + q * NW + k, v); }
int main(void)
{
	static const unsigned char RIG[2] = {96, 70};
	lab_init(); for (int c = FROM; c < 10; c += 2) for (int g = 0; g < 2; g++) {
		lab_load(RIG[g]); for (int q = 0; q < 4; q++) { lane(q, W_SEND, 1); lane(q, W_SRC, 1 + q); }
		static const signed char T[8] = {1, 14, 5, 15, 4, 3, 16, 17};
		if (c == 1) lane(0, W_T1, 1);
		if (c == 2) for (int q = 0; q < 4; q++) { lane(q, W_T1, T[2 * q]); lane(q, W_T2, T[2 * q + 1]); }
		if (c == 3) lane(0, W_T1, M_BRI);
		if (c == 4) { lane(0, W_T1, M_ECHO); lane(0, W_T2, M_ROOM); }
		if (c == 5) { lane(1, W_WHO, 1); lane(1, W_MOT, 5); }
		if (c == 6) { lane(1, W_WHO, 1); lane(1, W_ARP, 1); lane(1, W_RANGE, 2); }
		if (c == 7) for (int q = 0; q < 4; q++) lane(q, W_SRC, 0);
		if (c == 8) for (int q = 0; q < 4; q++) { lane(q, W_SRC, 0); lane(q, W_SEND, 0); }
		if (c == 9) for (int q = 0; q < 4; q++) { lane(q, W_SRC, 12 + (q & 1) * 2); lane(q, W_T1, 1 + q); }
		for (int i = 0; i < 500; i++) lab_block(l, r); for (int i = 0; i < 1500; i++) { on_ = i & 1; cs__ = c * 10 + g; if (!on_) { tag = cs__ << 4; mark = 1; } lab_block(l, r); if (!on_) { mark = 2; mark = 4; } on_ = 0; }
	}
	mark = 3; for (;;) ;
}
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
static void reset(void) { uint32_t *s = &_sidata, *d = &_sdata; while (d < &_edata) *d++ = *s++; for (d = &_sbss; d < &_ebss;) *d++ = 0; main(); }
__attribute__((used, section(".vectors"))) const void *vectors[2] = {&_estack, (void *)reset};
