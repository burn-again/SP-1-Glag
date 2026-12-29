/* What runs every ms (GL_HOT, HOT): kept in flash, copied to RAM as the SP-1 starts (src/qd_hot.c), and run from there */
.hot : ALIGN(4)
{
	__hot_start = .;
	*(.hot.*)
	. = ALIGN(4);
	__hot_end = .;
} > HOTCODE AT > FLASH
__hot_load = LOADADDR(.hot);
ASSERT(__hot_room == 0x20000000, "the code in RAM is not where it is called")
