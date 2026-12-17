#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The page's Glag voices (web/ll_gv.h) on the SP-1's nRF52840 (Cortex-M4F, 64 MHz), estimated.

Runs gv_harness.elf (the voices cross-compiled for the real CPU) under the Unicorn emulator
and weighs every executed instruction by its Cortex-M4 cycle count, the same way Glag's
host/cpu/cpu_count.py does (TRM figures: loads and stores 2, VMLA/VFMA 3, VDIV/VSQRT 14,
a taken branch that ends a block +2). No flash wait states, cache or interrupts: a floor.
Glag calibrated its model against Plaits on real SP-1s: hardware ran 1.25-1.65x the model.

usage: gv_cpu.py gv_harness.elf [TOOLPREFIX]      (needs: pip install unicorn capstone)
"""
import functools
import struct
import subprocess
import sys

import capstone as cs
from unicorn import UC_ARCH_ARM, UC_HOOK_BLOCK, UC_HOOK_MEM_WRITE, UC_MODE_MCLASS, UC_MODE_THUMB, Uc
from unicorn.arm_const import UC_ARM_REG_SP

ELF = sys.argv[1]
TOOL = sys.argv[2] if len(sys.argv) > 2 else "arm-none-eabi-"
SCN = ["music box", "breath", "flute", "ribbon", "shimmer", "organ (comping)", "funk (bass)",
       "upright (bass)"]
TICK_HZ = 1000.0                  # (one control step a millisecond)
CPU_HZ = 64e6

syms = {}
for line in subprocess.check_output([TOOL + "nm", ELF], text=True).splitlines():
    p = line.split()
    if len(p) == 3:
        syms[p[2]] = int(p[0], 16)
img = subprocess.check_output([TOOL + "objcopy", "-O", "binary", "-j", ".text", "-j", ".data", ELF, "/dev/stdout"])

md = cs.Cs(cs.CS_ARCH_ARM, cs.CS_MODE_THUMB | cs.CS_MODE_MCLASS)
BRANCHES = ("b", "beq", "bne", "bgt", "blt", "bge", "ble", "bhi", "bls", "bcs", "bcc", "bmi", "bpl",
            "cbz", "cbnz", "bhs", "blo", "bvs", "bvc")


def weight(mn, op):
    m = mn.split(".")[0]
    if m in ("vdiv", "vsqrt"):
        return 14
    if m in ("sdiv", "udiv"):
        return 7
    if m in ("vmla", "vmls", "vfma", "vfms", "vnmla", "vnmls", "vfnma", "vfnms"):
        return 3
    if m in ("ldm", "ldmia", "ldmdb", "pop", "stm", "stmia", "stmdb", "push", "vpush", "vpop",
             "vldm", "vstm", "vldmia", "vstmia", "vstmdb"):
        return 1 + op.count(",") + 1 + (3 if "pc" in op else 0)
    if m.startswith(("ldr", "str", "vldr", "vstr")):
        return 2
    if m in ("bl", "blx"):
        return 4
    if m == "bx":
        return 3
    return 1


mu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
mu.mem_map(0x0, 1 << 20)
mu.mem_map(0x20000000, 256 << 10)
mu.mem_map(0xE0000000, 1 << 20)
mu.mem_write(0, img[: 1 << 20])
mu.mem_write(0xE000ED88, struct.pack("<I", 0xF << 20))   # CPACR: the FPU on


@functools.lru_cache(maxsize=None)
def block_cost(addr, size):
    c, last = 0, None
    for ins in md.disasm(bytes(mu.mem_read(addr, size)), addr):
        c += weight(ins.mnemonic, ins.op_str)
        last = ins.mnemonic
    if last and last.split(".")[0] in BRANCHES:
        c += 2
    return c


st = {"cyc": 0, "start": 0, "scn": -1, "ticks": {}}


def on_block(uc, addr, size, _):
    st["cyc"] += block_cost(addr, size)


def on_mark(uc, access, addr, size, value, _):
    if value >= 0x100 or value == 3:
        if st["scn"] >= 0:
            st.setdefault("notes", {})[st["scn"]] = struct.unpack("<I", uc.mem_read(syms["notes_ms"], 4))[0]
    if value >= 0x100:
        st["scn"] = value - 0x100
        st["ticks"][st["scn"]] = []
    elif value == 1:
        st["start"] = st["cyc"]
    elif value == 2:
        st["ticks"][st["scn"]].append(st["cyc"] - st["start"])
    elif value == 3:
        uc.emu_stop()


mu.hook_add(UC_HOOK_BLOCK, on_block)
mu.hook_add(UC_HOOK_MEM_WRITE, on_mark, begin=syms["mark"], end=syms["mark"] + 3)
sp, pc = struct.unpack("<II", img[:8])
mu.reg_write(UC_ARM_REG_SP, sp)
mu.emu_start(pc | 1, 0xFFFFFFFF, count=0)

print("The page's Glag voices on a Cortex-M4F at 64 MHz (model); a note every 0.4 s, up to 4 ringing")
print("%-18s %10s %10s %12s %14s %8s %12s" % ("", "avg cyc/ms", "worst cyc", "points avg", "points worst", "notes", "pts a note"))
for s, name in enumerate(SCN):
    t = st["ticks"][s]
    avg, worst = sum(t) / len(t), max(t)
    nn = st["notes"][s] / len(t)
    print("%-18s %10.0f %10d %12.2f %14.2f %8.2f %12.2f" % (name, avg, worst, avg * TICK_HZ / CPU_HZ * 100,
        worst * TICK_HZ / CPU_HZ * 100, nn, avg * TICK_HZ / CPU_HZ * 100 / nn))
