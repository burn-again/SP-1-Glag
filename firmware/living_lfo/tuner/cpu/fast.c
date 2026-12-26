/* the cycle model's block hook, in C (dev_cpu.py weighs a block once; this adds it up): by the group that was last marked */
#include <stdint.h>
typedef double (*weigh_t)(uint64_t addr, uint32_t size);
static uint16_t tab[1 << 20];
static uint32_t len[1 << 20];
weigh_t weigh;
uint64_t cyc[64], total, start, tick_sum, tick_top;
uint32_t ticks, on, grp, ntop;
uint32_t per[1 << 16];
void on_block(void *uc, uint64_t a, uint32_t size, void *u)
{
	(void)uc; (void)u;
	const uint32_t k = (uint32_t)(a >> 1) & 0xFFFFF;
	if (!tab[k] || len[k] != size) {
		tab[k] = (uint16_t)weigh(a, size);
		len[k] = size;
	}
	if (grp != 60)                          /* (the page's own work is not the SP-1's) */
		total += tab[k];
	if (on)
		cyc[grp & 63] += tab[k];
}
void on_mark(void *uc, int type, uint64_t a, int size, int64_t v, void *u)
{
	(void)uc; (void)type; (void)size; (void)u;
	(void)a;
	grp = (uint32_t)v;
}
int (*stop)(void);
void on_tick(void *uc, int type, uint64_t a, int size, int64_t v, void *u)
{
	(void)uc; (void)type; (void)size; (void)u; (void)a;
	if (v == 1) {
		on = 1;
		start = total;
	} else if (v == 2) {
		on = 0;
		const uint64_t d = total - start;
		tick_sum += d;
		tick_top = d > tick_top ? d : tick_top;
		if (ticks < (1u << 16)) per[ticks] = (uint32_t)d;
		ticks++;
	} else if (v == 3)
		stop();
}
