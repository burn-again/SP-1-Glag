"""mark.py IN OUT: ll_synth_c.c with a store at the head of each piece of the work, for run.py to tell them apart"""
import sys
s = open(sys.argv[1]).read()
def put(old, new, n=1):
    global s
    assert s.count(old) == n, (s.count(old), old)
    s = s.replace(old, new)
s = s.replace('#include "lt_in.h"', 'extern volatile uint32_t lt_mk;\n#define MK(x) (lt_mk = (uint32_t)(x))\n#include "lt_in.h"', 1)
put("			lt_now = lt_base + i;\n			control();\n			lt_ms();\n", "			lt_now = lt_base + i;\n			MK(21);\n			control();\n			lt_ms();\n			MK(22);\n")
put("				lt_now = lt_base + i;\n				lt_sleep();\n", "				lt_now = lt_base + i;\n				MK(21);\n				lt_sleep();\n				MK(22);\n")
# (a voice of Glag's is made in control(): its millisecond goes to its part)
put("		if (s->gv >= 0) {\n			/* v12: a Glag voice: its millisecond", "		MK(LT_OF[s->part]);\n		if (s->gv >= 0) {\n			/* v12: a Glag voice: its millisecond")
put("		/* drone */\n		const float body", "		/* drone */\n		MK(LG_PAD);\n		const float body")
put("		/* wind */\n", "		/* wind */\n		MK(LG_WIND);\n")
put("		/* v16: wind's rain as time speeds up", "		MK(22);\n		/* v16: wind's rain as time speeds up")
put("		/* v16: dripping's siren */\n", "		/* v16: dripping's siren */\n		MK(LG_SIREN);\n")
put("		/* v8: the hammer, far off:", "		MK(LG_HAMMER);\n		/* v8: the hammer, far off:")
put("		/* crackles, and the hats they became */\n", "		/* crackles, and the hats they became */\n		MK(LG_HATS);\n")
put("		/* notes */\n		vib_ph", "		/* notes */\n		MK(22);\n		vib_ph")
put("				s->wait--;\n				continue;\n			}\n			const float *w = s->w;\n			float y;\n", "				s->wait--;\n				continue;\n			}\n			MK(LT_OF[s->part]);\n			const float *w = s->w;\n			float y;\n")
put("		/* (v12b: the lead's and comping's declick in their own dry sum", "		MK(22);\n		/* (v12b: the lead's and comping's declick in their own dry sum")
put("		/* v6: the stutter: the lead's", "		MK(23);\n		/* v6: the stutter: the lead's")
put("		/* the kit */\n		if (dr_any)", "		/* the kit */\n		MK(LG_DRUMS);\n		if (dr_any)")
put("		/* chorus: two taps swaying", "		MK(24);\n		/* chorus: two taps swaying")
put("		/* delay: ping-pong, darkened", "		MK(25);\n		/* delay: ping-pong, darkened")
put("		/* reverb: a pre-delay, four", "		MK(26);\n		/* reverb: a pre-delay, four")
put("		/* tape: wow (0.55 Hz)", "		MK(27);\n		/* tape: wow (0.55 Hz)")
put("		/* v19: harbor 0001, the Glag engine's Lesnoto Brass, crossfaded in by its weight (equal\n", "		MK(28);\n		/* v19: harbor 0001, the Glag engine's Lesnoto Brass, crossfaded in by its weight (equal\n")
put("			lt_lesnoto(&L[i], &R[i]);\n", "			MK(28);\n			lt_lesnoto(&L[i], &R[i]);\n			MK(22);\n")
i = s.index("static void ls_core(float *L, float *R, int n)\n{") if "static void ls_core(float *L, float *R, int n)\n{" in s else -1
assert s.count("	lt_now = lt_base += n;\n}") == 1
put("	lt_now = lt_base += n;\n}", "	lt_now = lt_base += n;\n	MK(20);\n}")
put("		lt_now = lt_base += n;\n		return;\n", "		lt_now = lt_base += n;\n		MK(20);\n		return;\n")
open(sys.argv[2], "w").write(s)
