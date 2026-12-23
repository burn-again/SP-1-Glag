#!/bin/sh
# SPDX-License-Identifier: MIT
# measure.sh [OUTDIR] [ARPS] [PERCS]: the instrument's cycles on a model of the SP-1's Cortex-M4F,
# against the shares in budget.json. ARPS, PERCS: which presets, "1 2 3 4" by default. Exits 1
# when one is over its quadrant's share: then it is not done.
# Needs arm-none-eabi-gcc, and python3 with unicorn and capstone. About 20 s a preset on 4 cores.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:-"$HERE/build"}
if [ "$1" = one ]; then              # (one NAME ARP F1 PERC F2 PLAY SEED WARM MEAS, from xargs below)
	OUT=$OUTDIR; shift
	LL="$HERE/../../living_lfo/host/cpu"
	arm-none-eabi-gcc -std=c99 -O2 -g -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 \
		-fno-math-errno -ffp-contract=off -ffreestanding -nostdlib -w -DSCN_PRESET="$2" -DSCN_F1="$3" \
		-DSCN_PERC="$4" -DSCN_F2="$5" -DSCN_PLAY="$6" -DSCN_SEED="$7" -DWARM="$8" -DMEAS="$9" -T "$LL/link.ld" -o "$OUT/$1.elf" \
		"$HERE/harness.c" "$HERE/../quadrants.c" "$HERE/../arps.c" "$HERE/../percs.c" "$OUT/glag.o" -lgcc 2>"$OUT/$1.err" || { cat "$OUT/$1.err"; exit 1; }
	python3 "$LL/dev_cpu.py" "$OUT/$1.elf" "$OUT/$1.json" >/dev/null
	exit
fi
ARPS=${2-1 2 3 4}
PERCS=${3-1 2 3 4}
mkdir -p "$OUT"
rm -f "$OUT"/*.json
arm-none-eabi-gcc -std=c99 -O2 -g -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 \
	-fno-math-errno -ffp-contract=off -ffreestanding -w -c -o "$OUT/glag.o" "$HERE/../qd_glag.c"
# 10 s each at half and full, two rolls at full: some are denser. The percussion's cost is what it
# adds to the same arp, Slow strums (the heaviest) at full
{
	echo "rest 0 0.5f 0 0.0f 0 7u 500 500"
	for p in $ARPS; do
		i=$((p - 1))
		echo "a$p-full2 $i 1.0f 0 0.0f 1 2u 500 5000"
		echo "a$p-full3 $i 1.0f 0 0.0f 1 3u 500 5000"
		echo "a$p-half7 $i 0.5f 0 0.0f 1 7u 500 5000"
	done
	if [ -n "$PERCS" ]; then
		echo "none2 3 1.0f 0 0.0f 1 2u 500 5000"
		echo "none3 3 1.0f 0 0.0f 1 3u 500 5000"
		echo "none7 3 1.0f 0 0.0f 1 7u 500 5000"
	fi
	for p in $PERCS; do
		i=$((p - 1))
		echo "p$p-full2 3 1.0f $i 1.0f 1 2u 500 5000"
		echo "p$p-full3 3 1.0f $i 1.0f 1 3u 500 5000"
		echo "p$p-half7 3 1.0f $i 0.5f 1 7u 500 5000"
	done
} | OUTDIR="$OUT" xargs -P"$(nproc)" -L1 sh "$0" one
python3 - "$OUT" "$HERE/budget.json" "$ARPS" "$PERCS" <<'P'
import json, sys
out, bud = sys.argv[1], json.load(open(sys.argv[2]))
B = 64e6 * 96 / 48000 / 100          # cycles in one point: 1 % of a 2 ms block
get = lambda k: json.load(open(f"{out}/{k}.json"))
NAME = {"a": ["clashing loops", "two players", "bouncing", "slow strums"],
        "p": ["ratchets and zaps", "tissue and clank", "sparse gongs", "chaotic clicks"]}
r = get("rest")
rest, base = r["avg"] / B, bud["space and output"] + bud["composer"]
print(f"nothing playing: {rest:.1f} average, {r['worst']/B:.1f} worst 2 ms block")
ok = rest <= base
print(f"{'PASS' if ok else 'OVER'}: space, output and composer {rest:.1f} of {base:.1f}")
for kind, which, share in (("a", sys.argv[3], "arps"), ("p", sys.argv[4], "percussion")):
    for p in which.split():
        q = {k: get(f"{kind}{p}-{k}") for k in ("half7", "full2", "full3")}
        d = {k: (j["avg"] - (get("none" + k[-1])["avg"] if kind == "p" else r["avg"])) / B for k, j in q.items()}
        top = max(d.values())
        good = top <= bud[share]
        ok &= good
        print(f"{'PASS' if good else 'OVER'}: {share} {p}, {NAME[kind][int(p) - 1]}: {top:.1f} of {bud[share]:.1f}; at half {d['half7']:.1f}, at full {d['full2']:.1f} and {d['full3']:.1f}; "
              f"all in {max(j['avg'] for j in q.values())/B:.1f}, worst 2 ms block {max(j['worst'] for j in q.values())/B:.1f}, stack {max(j['stack'] for j in q.values())} B")
sys.exit(0 if ok else 1)
P
