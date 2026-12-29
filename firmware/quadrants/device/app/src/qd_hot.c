/* SPDX-License-Identifier: MIT
 * The code that runs every ms, copied to RAM before anything else starts (hot.ld, hot.overlay). From flash each line of it that isn't in the CPU's small
 * cache takes three more cycles, and so does each constant it reads. */
#include <string.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <cmsis_core.h>
extern char __hot_start[], __hot_end[], __hot_load[], __hot_room[];
static int hot_copy(void)
{
	memcpy(__hot_room, __hot_load, (size_t)(__hot_end - __hot_start));
	__DSB();
	__ISB();
	return 0;
}
/* (as data it is at 0x20000000, or the code that is called isn't what was copied) */
BUILD_ASSERT(CONFIG_SRAM_BASE_ADDRESS == 0x20000000);
SYS_INIT(hot_copy, PRE_KERNEL_1, 0);
