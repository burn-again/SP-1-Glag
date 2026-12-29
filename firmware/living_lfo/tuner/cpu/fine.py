"""fine.py: control() and lt_sleep() with a mark at the head of each piece: build/fine.c, build/fine.json"""
import re, json, subprocess
subprocess.check_call(["python3", "cpu/mark.py", "ll_synth_c.c", "build/fine.c"])
s = open("build/fine.c").read().replace('#include "lt_ms.h"\n', open("lt_ms.h").read())
names, n = {}, 30
def marks(s, head, tail):
    global n
    a = s.index(head); b = s.index(tail, a); d = 0; out = []
    for l in s[a:b].split("\n"):
        if d == 1 and (l.startswith("\t/* ") or l.startswith("\tfor") or l.startswith("\tif (") or l.startswith("\t{")) and n < 63:
            out.append("\tMK(%d);" % n); names[n] = l.strip()[:90]; n += 1
        out.append(l); c = re.sub(r"/\*.*?\*/", "", l); d += c.count("{") - c.count("}")
    return s[:a] + "\n".join(out) + s[b:]
import sys
if sys.argv[1] == "sleep":
    s = marks(s, "static void lt_ms(void)\n{", "\n}\n"); s = marks(s, "static void lt_sleep(void)\n{", "\n}\n")
    s = s.replace("	control();\n	lt_zz = 0;\n", "	MK(21);\n	control();\n	MK(63);\n	lt_zz = 0;\n")
else:
    s = marks(s, "static void control(void)\n{\n#ifdef", "static inline float rd_frac")
open("build/fine.c", "w").write(s); json.dump(names, open("build/fine.json", "w"))
