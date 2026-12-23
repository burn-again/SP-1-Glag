#!/bin/sh
# SPDX-License-Identifier: MIT
# measure.sh [OUTDIR]: the instrument's cycles on a model of the SP-1's Cortex-M4F, against the
# shares in budget.json. Exits 1 when a quadrant is over its share: then the preset is not done.
# Needs arm-none-eabi-gcc, and python3 with unicorn and capstone. A few minutes.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:-"$HERE/build"}
LL="$HERE/../../living_lfo/host/cpu"
mkdir -p "$OUT"
one() {
	arm-none-eabi-gcc -std=c99 -O2 -g -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 \
		-fno-math-errno -ffp-contract=off -ffreestanding -nostdlib -w \
		-DSCN_F1="$2" -DSCN_PLAY="$3" -DSCN_SEED="$4" -DWARM="$5" -DMEAS="$6" -T "$LL/link.ld" -o "$OUT/$1.elf" \
		"$HERE/harness.c" "$HERE/../quadrants.c" "$HERE/../qd_glag.c" -lgcc 2>"$OUT/$1.err" || { cat "$OUT/$1.err"; return 1; }
	python3 "$LL/dev_cpu.py" "$OUT/$1.elf" "$OUT/$1.json" >/dev/null
}
# (12.5 s at full: the first loop's slow wave comes round once. Four rolls: some are denser)
one rest 0.5f 0 7u 500 500 & one f0 0.0f 1 7u 1500 1500 & one f5 0.5f 1 7u 1500 1500 &
for s in 1 2 3 7; do one "full$s" 1.0f 1 "${s}u" 500 6250 & done
wait
python3 - "$OUT" "$HERE/budget.json" <<'P'
import json, sys
out, bud = sys.argv[1], json.load(open(sys.argv[2]))
B = 64e6 * 96 / 48000 / 100          # cycles in one point: 1 % of a 2 ms block
name = {"rest": "nothing playing", "f0": "arp, F1 at 0", "f5": "arp, F1 at half"}
name.update({f"full{s}": f"arp, F1 at full, roll {s}" for s in (1, 2, 3, 7)})
r = {k: json.load(open(f"{out}/{k}.json")) for k in name}
rest = r["rest"]["avg"] / B
for k, j in r.items():
    print(f"{name[k]:24} {j['avg']/B:5.1f} average, {j['worst']/B:5.1f} worst 2 ms block, the quadrant's own {j['avg']/B-rest:4.1f}; stack {j['stack']} B, RAM {j['bss_end']} B")
arp = max(j["avg"] for j in r.values()) / B - rest
ok = True
for what, have, share in (("space, output and composer", rest, bud["space and output"] + bud["composer"]), ("arps, the densest roll", arp, bud["arps"])):
    good = have <= share
    ok &= good
    print(f"{'PASS' if good else 'OVER'}: {what} {have:.1f} of {share:.1f}")
sys.exit(0 if ok else 1)
P
