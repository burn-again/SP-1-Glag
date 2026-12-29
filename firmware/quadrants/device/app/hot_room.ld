/* the first 20 KB of RAM, for the code in hot.ld */
SECTION_PROLOGUE(.hot_room, (NOLOAD),)
{
	__hot_room = .;
	. = . + 20K;
} GROUP_LINK_IN(RAMABLE_REGION)
