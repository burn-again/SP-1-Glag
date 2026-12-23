#!/bin/sh
# SPDX-License-Identifier: MIT
# measure.sh [OUTDIR] [PRESETS]: the instrument's cycles on a model of the SP-1's Cortex-M4F,
# against the shares in budget.json. PRESETS: which arp presets, "1 2 3 4" by default. Exits 1
# when one is over its quadrant's share: then it is not done.
# Needs arm-none-eabi-gcc, and python3 with unicorn and capstone. About 25 s a preset on 4 cores.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:-"$HERE/build"}
PRE=${2:-1 2 3 4}
if [ "$1" = one ]; then              # (one NAME PRESET F1 PLAY SEED WARM MEAS, from xargs below)
	OUT=$OUTDIR; shift
	LL="$HERE/../../living_lfo/host/cpu"
	arm-none-eabi-gcc -std=c99 -O2 -g -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 \
		-fno-math-errno -ffp-contract=off -ffreestanding -nostdlib -w -DSCN_PRESET="$2" \
		-DSCN_F1="$3" -DSCN_PLAY="$4" -DSCN_SEED="$5" -DWARM="$6" -DMEAS="$7" -T "$LL/link.ld" -o "$OUT/$1.elf" \
		"$HERE/harness.c" "$HERE/../quadrants.c" "$HERE/../arps.c" "$OUT/glag.o" -lgcc 2>"$OUT/$1.err" || { cat "$OUT/$1.err"; exit 1; }
	python3 "$LL/dev_cpu.py" "$OUT/$1.elf" "$OUT/$1.json" >/dev/null
	exit
fi
mkdir -p "$OUT"
rm -f "$OUT"/*.json
arm-none-eabi-gcc -std=c99 -O2 -g -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 \
	-fno-math-errno -ffp-contract=off -ffreestanding -w -c -o "$OUT/glag.o" "$HERE/../qd_glag.c"
# 10 s each at half and full, two rolls at full: some are denser
{
	echo "rest 0 0.5f 0 7u 500 500"
	for p in $PRE; do
		i=$((p - 1))
		echo "p$p-full2 $i 1.0f 1 2u 500 5000"
		echo "p$p-full3 $i 1.0f 1 3u 500 5000"
		echo "p$p-half7 $i 0.5f 1 7u 500 5000"
	done
} | OUTDIR="$OUT" xargs -P"$(nproc)" -L1 sh "$0" one
python3 - "$OUT" "$HERE/budget.json" $PRE <<'P'
import json, sys
out, bud = sys.argv[1], json.load(open(sys.argv[2]))
B = 64e6 * 96 / 48000 / 100          # cycles in one point: 1 % of a 2 ms block
get = lambda k: json.load(open(f"{out}/{k}.json"))
NAME = {"1": "clashing loops", "2": "two players", "3": "bouncing", "4": "slow strums"}
r = get("rest")
rest, base = r["avg"] / B, bud["space and output"] + bud["composer"]
print(f"nothing playing: {rest:.1f} average, {r['worst']/B:.1f} worst 2 ms block")
ok = rest <= base
print(f"{'PASS' if ok else 'OVER'}: space, output and composer {rest:.1f} of {base:.1f}")
for p in sys.argv[3:]:
    q = {k: get(f"p{p}-{k}") for k in ("half7", "full2", "full3")}
    top = max(j["avg"] for j in q.values()) / B - rest
    good = top <= bud["arps"]
    ok &= good
    print(f"{'PASS' if good else 'OVER'}: arp {p}, {NAME[p]}: {top:.1f} of {bud['arps']:.1f}; at half {q['half7']['avg']/B-rest:.1f}, at full {q['full2']['avg']/B-rest:.1f} and {q['full3']['avg']/B-rest:.1f}; "
          f"all in {max(j['avg'] for j in q.values())/B:.1f}, worst 2 ms block {max(j['worst'] for j in q.values())/B:.1f}, stack {max(j['stack'] for j in q.values())} B")
sys.exit(0 if ok else 1)
P
