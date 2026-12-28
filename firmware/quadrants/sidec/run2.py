"""run.py ELF OUT: dev_cpu.py's model (its weights, unchanged) with the adding-up in C, so that whole minutes can be weighed."""
import ctypes, json, os, struct, subprocess, sys
import capstone as cs
import unicorn
from unicorn import UC_ARCH_ARM, UC_HOOK_BLOCK, UC_HOOK_MEM_WRITE, UC_MODE_MCLASS, UC_MODE_THUMB, Uc
from unicorn.arm_const import UC_ARM_REG_SP
HERE = os.path.dirname(os.path.abspath(__file__))
src = open('@TUNER@/firmware/living_lfo/tuner/../host/cpu/dev_cpu.py').read()
ns = {"cs": cs}
exec(src[src.index("BRANCHES ="):src.index("RAM0, RAMN")], ns)
weight, BR = ns["weight"], ns["BRANCHES"]
ELF, OUT = sys.argv[1], sys.argv[2]
T = "arm-none-eabi-"
syms = {p[2]: int(p[0], 16) for p in (l.split() for l in subprocess.check_output([T + "nm", ELF], text=True).splitlines()) if len(p) == 3}
img = subprocess.check_output([T + "objcopy", "-O", "binary", "-j", ".vectors", "-j", ".text", "-j", ".data", ELF, "/dev/stdout"])
md = cs.Cs(cs.CS_ARCH_ARM, cs.CS_MODE_THUMB | cs.CS_MODE_MCLASS)
mu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
mu.mem_map(0, 6 << 20)
mu.mem_map(0x20000000, 8 << 20)
mu.mem_map(0xE0000000, 1 << 20)
assert len(img) < 6 << 20
mu.mem_write(0, img)
mu.mem_write(0xE000ED88, struct.pack("<I", 0xF << 20))
lib = ctypes.CDLL('@TUNER@/firmware/living_lfo/tuner/build/fast.so')
W = ctypes.CFUNCTYPE(ctypes.c_double, ctypes.c_uint64, ctypes.c_uint32)
S = ctypes.CFUNCTYPE(ctypes.c_int)
@W
def weigh(a, n):
    c, last = 0, None
    for i in md.disasm(img[a & ~1:(a & ~1) + n], a):
        c += weight(i.mnemonic, i.op_str)
        last = i.mnemonic
    return c + (2 if last and last.split(".")[0] in BR else 0)
@S
def stop():
    mu.emu_stop()
    return 0
ctypes.c_void_p.in_dll(lib, "weigh").value = ctypes.cast(weigh, ctypes.c_void_p).value
ctypes.c_void_p.in_dll(lib, "stop").value = ctypes.cast(stop, ctypes.c_void_p).value
uclib = unicorn.unicorn_py3.unicorn.uclib if hasattr(unicorn, "unicorn_py3") else unicorn.unicorn._uc
def hook(kind, fn, a, b):
    hh = ctypes.c_size_t()
    r = uclib.uc_hook_add(mu._uch, ctypes.byref(hh), ctypes.c_int(kind), ctypes.cast(getattr(lib, fn), ctypes.c_void_p), None, ctypes.c_uint64(a), ctypes.c_uint64(b))
    assert r == 0, r
hook(UC_HOOK_BLOCK, "on_block", 1, 0)
hook(UC_HOOK_MEM_WRITE, "on_tick", syms["mark"], syms["mark"] + 3)
hook(UC_HOOK_MEM_WRITE, "on_mark", syms["lt_mk"], syms["lt_mk"] + 3)
sp, pc = struct.unpack("<II", img[:8])
mu.reg_write(UC_ARM_REG_SP, sp)
mu.emu_start(pc | 1, 0xFFFFFFFF)
U = lambda n: ctypes.c_uint64.in_dll(lib, n).value
n = ctypes.c_uint32.in_dll(lib, "ticks").value
cyc = (ctypes.c_uint64 * 64).in_dll(lib, "cyc")
per = (ctypes.c_uint32 * 65536).in_dll(lib, "per")
rd = lambda s, k: list(struct.unpack("<%df" % k, bytes(mu.mem_read(syms[s], 4 * k)))) if s in syms else None
json.dump({"ticks": n, "avg": U("tick_sum") / n / 1280, "worst": U("tick_top") / 1280, "by": {i: cyc[i] / n / 1280 for i in range(64) if cyc[i]},
    "act": rd("lt_act", 17), "per": [round(per[i] / 1280, 1) for i in range(min(n, 65536))]}, open(OUT, "w"))
print(OUT, "avg %.1f worst 2 ms %.1f" % (U("tick_sum") / n / 1280, U("tick_top") / 1280))
