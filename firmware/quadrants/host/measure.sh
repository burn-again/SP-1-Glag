#!/bin/sh
# SPDX-License-Identifier: MIT
# measure.sh [OUTDIR] [ARPS] [PERCS] [TEXS]: the instrument's cycles on a model of the SP-1's Cortex-M4F,
# against the shares in budget.json. ARPS, PERCS, TEXS: which presets, "1 2 3 4" by default. Exits 1
# when one is over its quadrant's share: then it is not done.
# Needs arm-none-eabi-gcc, and python3 with unicorn and capstone. About 20 s a preset on 4 cores.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:-"$HERE/build"}
if [ "$1" = one ]; then              # (one NAME ARP F1 PERC F2 TEX F3 PLAY SEED WARM MEAS, from xargs below)
	OUT=$OUTDIR; shift
	LL="$HERE/../../living_lfo/host/cpu"
	arm-none-eabi-gcc -std=c99 -O2 -g -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 \
		-fno-math-errno -ffp-contract=off -ffreestanding -nostdlib -w -DSCN_PRESET="$2" -DSCN_F1="$3" \
		-DSCN_PERC="$4" -DSCN_F2="$5" -DSCN_TEX="$6" -DSCN_F3="$7" -DSCN_PLAY="$8" -DSCN_SEED="$9" -DWARM="${10}" -DMEAS="${11}" -T "$LL/link.ld" -o "$OUT/$1.elf" \
		"$HERE/harness.c" "$HERE/../quadrants.c" "$HERE/../arps.c" "$HERE/../percs.c" "$HERE/../texs.c" "$OUT/glag.o" -lgcc 2>"$OUT/$1.err" || { cat "$OUT/$1.err"; exit 1; }
	python3 "$LL/dev_cpu.py" "$OUT/$1.elf" "$OUT/$1.json" >/dev/null
	exit
fi
ARPS=${2-1 2 3 4}
PERCS=${3-1 2 3 4}
TEXS=${4-1 2 3 4}
mkdir -p "$OUT"
rm -f "$OUT"/*.json
arm-none-eabi-gcc -std=c99 -O2 -g -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 \
	-fno-math-errno -ffp-contract=off -ffreestanding -w -c -o "$OUT/glag.o" "$HERE/../qd_glag.c"
# 10 s each at half and full, two rolls at full: some are denser. The percussion's cost is what it
# adds to the heaviest arp, Slow strums at full; the textures' what they add to that and Ratchets
runs() {                             # NAME ARP PERC F2 TEX F3full F3half: the three runs
	echo "$1-full2 $2 1.0f $3 $4 $5 $6 1 2u 500 5000"
	echo "$1-full3 $2 1.0f $3 $4 $5 $6 1 3u 500 5000"
	echo "$1-half7 $2 $7 $3 $8 $5 $9 1 7u 500 5000"
}
{
	echo "rest 0 0.5f 0 0.0f 0 0.0f 0 7u 500 500"
	for p in $ARPS; do runs a$p $((p - 1)) 0 0.0f 0 0.0f 0.5f 0.0f 0.0f; done
	[ -z "$PERCS" ] || runs base0 3 0 0.0f 0 0.0f 1.0f 0.0f 0.0f
	for p in $PERCS; do runs p$p 3 $((p - 1)) 1.0f 0 0.0f 1.0f 0.5f 0.0f; done
	[ -z "$TEXS" ] || runs base1 3 0 1.0f 0 0.0f 1.0f 1.0f 0.0f
	for p in $TEXS; do runs t$p 3 0 1.0f $((p - 1)) 1.0f 1.0f 1.0f 0.5f; done
} | OUTDIR="$OUT" xargs -P"$(nproc)" -L1 sh "$0" one
python3 - "$OUT" "$HERE/budget.json" "$ARPS" "$PERCS" "$TEXS" <<'P'
import json, sys
out, bud = sys.argv[1], json.load(open(sys.argv[2]))
B = 64e6 * 96 / 48000 / 100          # cycles in one point: 1 % of a 2 ms block
get = lambda k: json.load(open(f"{out}/{k}.json"))
NAME = {"a": ["clashing loops", "two players", "bouncing", "slow strums"],
        "p": ["ratchets and zaps", "tissue and clank", "sparse gongs", "chaotic clicks"],
        "t": ["grains", "tape haze", "tuned rain", "frozen chords"]}
r = get("rest")
rest, base = r["avg"] / B, bud["space and output"] + bud["composer"]
print(f"nothing playing: {rest:.1f} average, {r['worst']/B:.1f} worst 2 ms block")
ok = rest <= base
print(f"{'PASS' if ok else 'OVER'}: space, output and composer {rest:.1f} of {base:.1f}")
for kind, which, share, under in (("a", sys.argv[3], "arps", 0), ("p", sys.argv[4], "percussion", "base0"), ("t", sys.argv[5], "textures", "base1")):
    for p in which.split():
        q = {k: get(f"{kind}{p}-{k}") for k in ("half7", "full2", "full3")}
        d = {k: (j["avg"] - (get(under + "-" + k)["avg"] if under else r["avg"])) / B for k, j in q.items()}
        top = max(d.values())
        good = top <= bud[share]
        ok &= good
        print(f"{'PASS' if good else 'OVER'}: {share} {p}, {NAME[kind][int(p) - 1]}: {top:.1f} of {bud[share]:.1f}; at half {d['half7']:.1f}, at full {d['full2']:.1f} and {d['full3']:.1f}; "
              f"all in {max(j['avg'] for j in q.values())/B:.1f}, worst 2 ms block {max(j['worst'] for j in q.values())/B:.1f}, stack {max(j['stack'] for j in q.values())} B")
sys.exit(0 if ok else 1)
P
