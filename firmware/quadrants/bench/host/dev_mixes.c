/* what each place costs inside every mix: every other block weighs the places one by one, the others the whole. tag = (rig * 100 + place) << 4 */
#include <stdint.h>
volatile uint32_t mark; volatile int32_t tag, units;
static int on_, rig_;
#define MARK(slot, on) do { if (on_ && ((slot) == 99) == (on_ == 2)) { if (on) { tag = (rig_ * 100 + (slot)) << 4; mark = 1; } else { mark = 2; mark = 4; } } } while (0)
#include "lab.c"
static float l[N], r[N];
static const unsigned char J[] = {27, 28, 29, 30, 31, 32, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 96, 97, 98, 99, 100, 101, 102, 103};
int main(void)
{
	lab_init(); for (int j = FROM; j < (int)sizeof J; j += STEP) { rig_ = J[j]; on_ = 0; lab_load(rig_); for (int i = 0; i < 700; i++) lab_block(l, r); for (int i = 0; i < 1700; i++) { on_ = 1 + (i & 1); lab_block(l, r); } on_ = 0; }
	mark = 3; for (;;) ;
}
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
static void reset(void) { uint32_t *s = &_sidata, *d = &_sdata; while (d < &_edata) *d++ = *s++; for (d = &_sbss; d < &_ebss;) *d++ = 0; main(); }
__attribute__((used, section(".vectors"))) const void *vectors[2] = {&_estack, (void *)reset};
