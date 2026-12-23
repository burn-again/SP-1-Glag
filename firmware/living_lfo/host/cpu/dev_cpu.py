#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The whole device build (engine, lean synth, 0001's glue, Glag) on the SP-1's nRF52840
(Cortex-M4F, 64 MHz), estimated, with where the cycles go.

Runs dev_harness.elf under the Unicorn emulator and weighs every executed instruction by its
Cortex-M4 cycle count, as gv_cpu.py and Glag's host/cpu/cpu_count.py do (TRM figures: loads and
stores 2, VMLA/VFMA 3, VDIV/VSQRT 14, a taken branch that ends a block +2). No flash wait
states, cache or interrupts: a floor (real SP-1s ran at 1.25-1.65x its model
where Glag calibrated it, on Plaits).
Each block's cycles go to the innermost function its first instruction belongs to (inlined
code included, by the debug info), so a piece inlined into a loop is still counted as itself.
The stack's deepest reach is read from a pattern painted under it.

usage: dev_cpu.py dev_harness.elf OUT.json [TOOLPREFIX]
"""
import collections
import functools
import json
import struct
import subprocess
import sys

import capstone as cs
from unicorn import UC_ARCH_ARM, UC_HOOK_BLOCK, UC_HOOK_MEM_WRITE, UC_MODE_MCLASS, UC_MODE_THUMB, Uc
from unicorn.arm_const import UC_ARM_REG_SP

ELF, OUT = sys.argv[1], sys.argv[2]
TOOL = sys.argv[3] if len(sys.argv) > 3 else "arm-none-eabi-"

LEAF = ("ll_sin_turns",)            # (small functions left uninlined: their cycles go to the call site)
leaf = []
for line in subprocess.check_output([TOOL + "nm", "-S", ELF], text=True).splitlines():
    p = line.split()
    if len(p) == 4 and p[3] in LEAF:
        leaf.append((int(p[0], 16) & ~1, (int(p[0], 16) & ~1) + int(p[1], 16)))
syms = {}
for line in subprocess.check_output([TOOL + "nm", ELF], text=True).splitlines():
    p = line.split()
    if len(p) == 3:
        syms[p[2]] = int(p[0], 16)
img = subprocess.check_output([TOOL + "objcopy", "-O", "binary", "-j", ".vectors", "-j", ".text", "-j", ".data", ELF, "/dev/stdout"])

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


RAM0, RAMN = 0x20000000, 256 << 10
mu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
mu.mem_map(0x0, 1 << 20)
mu.mem_map(RAM0, RAMN)
mu.mem_map(0xE0000000, 1 << 20)
mu.mem_write(0, img[: 1 << 20])
mu.mem_write(0xE000ED88, struct.pack("<I", 0xF << 20))   # CPACR: the FPU on
ebss, estack = syms["_ebss"], syms["_estack"]
mu.mem_write(ebss, b"\xa5" * (estack - ebss))            # the stack's paint


@functools.lru_cache(maxsize=None)
def block_cost(addr, size):
    c, last = 0, None
    for ins in md.disasm(bytes(mu.mem_read(addr, size)), addr):
        c += weight(ins.mnemonic, ins.op_str)
        last = ins.mnemonic
    if last and last.split(".")[0] in BRANCHES:
        c += 2
    return c


st = {"on": False, "cyc": 0, "start": 0, "ticks": []}
by_addr = collections.Counter()


from unicorn.arm_const import UC_ARM_REG_LR


def in_leaf(addr):
    for a, b in leaf:
        if a <= addr < b:
            return (a, b)
    return None


st["leaf"] = None


def on_block(uc, addr, size, _):
    c = block_cost(addr, size)
    st["cyc"] += c
    if not st["on"]:
        return
    lf = in_leaf(addr)
    if lf:
        if addr == lf[0]:
            st["leaf"] = (uc.reg_read(UC_ARM_REG_LR) & ~1) - 4
        if st["leaf"] is not None:
            by_addr[st["leaf"]] += c
            return
    by_addr[addr] += c


def on_mark(uc, access, addr, size, value, _):
    if value == 1:
        st["on"] = True
        st["start"] = st["cyc"]
    elif value == 2:
        st["on"] = False
        st["ticks"].append(st["cyc"] - st["start"])
    elif value == 3:
        uc.emu_stop()


mu.hook_add(UC_HOOK_BLOCK, on_block)
mu.hook_add(UC_HOOK_MEM_WRITE, on_mark, begin=syms["mark"], end=syms["mark"] + 3)
sp, pc = struct.unpack("<II", img[:8])
mu.reg_write(UC_ARM_REG_SP, sp)
mu.emu_start(pc | 1, 0xFFFFFFFF, count=0)

paint = bytes(mu.mem_read(ebss, estack - ebss))
i = 0
while i < len(paint) and paint[i] == 0xA5:
    i += 1
stack = len(paint) - i

addrs = sorted(by_addr)
res = subprocess.run([TOOL + "addr2line", "-a", "-f", "-i", "-e", ELF] + ["0x%x" % a for a in addrs],
                     capture_output=True, text=True).stdout.splitlines()
chain, cur, buf = {}, None, []      # (-a: each address on its own line, then function / file:line pairs, innermost first)
for line in res:
    if line.startswith("0x"):
        cur = int(line, 16)
        chain[cur] = buf = []
    else:
        buf.append(line.split("/")[-1].split(" ")[0])
by_chain = collections.Counter()
for a, c in by_addr.items():
    ch = chain.get(a, ["?", "?"])
    by_chain[" < ".join("%s@%s" % (ch[k], ch[k + 1]) for k in range(0, len(ch) - 1, 2))] += c
t = st["ticks"]
json.dump({"ticks": len(t), "avg": sum(t) / len(t), "worst": max(t), "stack": stack,
           "bss_end": ebss - RAM0, "by_chain": dict(by_chain.most_common())}, open(OUT, "w"), indent=0)
print("%s: avg %.1f%%, worst 10 ms %.1f%%, stack %d B" % (OUT, sum(t) / len(t) / 640000 * 100,
      max(t) / 640000 * 100, stack))
