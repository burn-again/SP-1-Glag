#!/bin/sh
# SPDX-License-Identifier: MIT
# measure.sh [OUTDIR] [places|ends|parts]: the instrument's cycles on a model of the SP-1's Cortex-M4F.
#   places (by default): the 16 harbors, the centre, eight places at sea, 14 homes with a slider or two pushed, four
#          ways into another harbor, and Everything with each
#          punch-in and two places with FFWD held; and the 16 harbors and the centre at the rocker's two ends, from
#          the visitor's first note on; and City pop's way down to noir, part by part; against the two limits.
#          Exits 1 when one is over: then it is not done.
#   ends:  only the rocker's ends.
#   parts: what each preset adds, for harbor.c's table, with that table's limit out of the way.
# Needs arm-none-eabi-gcc, and python3 with unicorn and capstone. Some minutes on 4 cores.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
F="-std=c99 -O2 -g -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fno-math-errno -ffp-contract=off -ffreestanding"
if [ "$1" = one ]; then              # (one NAME AT PINS SEED WARM MEAS [FLAGS], from xargs below)
	LL="$HERE/../../living_lfo/host/cpu"
	N=$2; AT=$3; PINS=$4; SEED=$5; WARM=$6; MEAS=$7
	shift 7
	Q="$HERE/.."
	arm-none-eabi-gcc $F -nostdlib -w "-DSCN_AT=$AT" "-DSCN_PINS=$PINS" -DSCN_SEED="$SEED" -DWARM="$WARM" -DMEAS="$MEAS" "$@" -T "$LL/link.ld" -o "$OUTDIR/$N.elf" \
		"$HERE/harness.c" $(for f in quadrants harbor char rocker panel drama arps percs texs pads room drums kits airs offworld noir side; do echo "$Q/$f.c"; done) "$OUTDIR/glag.o" -lgcc 2>"$OUTDIR/$N.err" || { cat "$OUTDIR/$N.err"; exit 1; }
	python3 "$LL/dev_cpu.py" "$OUTDIR/$N.elf" "$OUTDIR/$N.json" >/dev/null
	exit
fi
OUT=${1:-"$HERE/build"}
WHAT=${2:-places}
mkdir -p "$OUT"
rm -f "$OUT"/*.json
arm-none-eabi-gcc $F -w -c -o "$OUT/glag.o" "$HERE/../qd_glag.c"
{
	if [ "$WHAT" = parts ]; then
		N="4000 4000 -DLIMIT=999.0f"
		echo "rest 1,0,0,0 -1,-1,-1,-1 3 500 1000 -DLIMIT=999.0f -DSCN_STOP"
		for p in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16; do echo "arp$p 1,0,0,0 $p,-1,-1,-1 3 $N"; done
		for p in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18; do echo "kit$p 0,1,0,0 -1,$p,-1,-1 3 $N"; done
		for p in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17; do echo "pad$p 0,0,0.5f,0 -1,-1,-1,$p 3 $N"; done
		for p in 0 1 2 3 4; do echo "tex$p 1,1,1,0 0,4,$p,0 3 $N"; done
		echo "texbase 1,1,0.55f,0 0,4,1,0 3 $N"
	else
		for h in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do
			for n in -3 2; do
				[ $h = 14 ] && [ $n = -3 ] && continue           # (noir, below)
				printf 'h%02d%s %d,%d,%d,%d -1,-1,-1,-1 3 2500 5000 -DSCN_ROCK=%d\n' $h $([ $n = 2 ] && echo rush || echo drone) $((h >> 3 & 1)) $((h >> 2 & 1)) $((h >> 1 & 1)) $((h & 1)) $n
			done
		done
		noir() { n=$1; r=$2; p=$3; b=$4; l=$5; shift 5; echo "$n 1,1,1,0 -1,-1,-1,-1 3 500 $l -DSCN_ROCK=$r -DSCN_NOIR=$p -DSCN_BAR=$b${1:+ $*}"; }
		noir n1dub -1 1 1 4700
		noir n2drift -1 2 1 9100
		noir n3drift -1 2 7 9900
		noir n4half -1 3 1 12500
		noir n5quarter -2 3 1 12500
		noir n6eighth -3 2 7 12500
		noir n7up -1 3 5 6500 -DSCN_UP
		noir n8turn -1 2 4 6500 -DSCN_UP
		noir n10punch1 -1 3 1 2500 '-DSCN_HOLD=(128|1)'
		noir n10punch8 -1 3 1 2500 '-DSCN_HOLD=(128|8)'
		noir n9leave -1 3 4 6000 -DSCN_TO=1,1,1,1 -DSCN_SETTLE=0
		for h in 10 13 14 15; do printf 'h%02dx2 %d,%d,%d,%d -1,-1,-1,-1 3 2500 5000 -DSCN_ROCK=1\n' $h $((h >> 3 & 1)) $((h >> 2 & 1)) $((h >> 1 & 1)) $((h & 1)); done
		for n in -3 -2 1 2; do echo "centre$n 0.5f,0.5f,0.5f,0.5f -1,-1,-1,-1 3 2500 5000 -DSCN_ROCK=$n"; done
	fi
	if [ "$WHAT" = places ]; then
		for h in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do
			printf 'h%02d %d,%d,%d,%d -1,-1,-1,-1 3 4000 5000\n' $h $((h >> 3 & 1)) $((h >> 2 & 1)) $((h >> 1 & 1)) $((h & 1))
		done
		echo "centre 0.5f,0.5f,0.5f,0.5f -1,-1,-1,-1 3 4000 10000"
		for t in 1 2 4 8; do echo "punch$t 1,1,1,1 -1,-1,-1,-1 3 4000 2500 -DSCN_HOLD=(128|$t)"; done
		echo "build 1,1,1,0 -1,-1,-1,-1 3 4000 4000 -DSCN_HOLD=32"
		echo "build2 0.6f,0.6f,0.6f,0.6f -1,-1,-1,-1 3 4000 4000 -DSCN_HOLD=32"
		# home with one slider or two pushed: its own parts; and the four bars into another harbor
		own() { echo "own$1 $2 -1,-1,-1,-1 3 4000 4000 -DSCN_TO=$3 -DSCN_SETTLE=1500"; }
		own 0 0,0,0,0 0.9f,0.9f,0,0
		own 1 0,0,0,1 0.9f,0.9f,0,1
		own 2 0,0,1,0 0.9f,0.9f,1,0
		own 3 0,0,1,1 0.9f,0.9f,1,1
		own 4 0,1,0,0 0.9f,1,0.9f,0
		own 5 0,1,0,1 0.9f,1,0.9f,1
		own 6 0,1,1,0 0.9f,1,1,0.9f
		own 7 0,1,1,1 0.9f,1,1,1
		own 8 1,0,0,0 1,0.9f,0.9f,0
		own 9 1,0,0,1 1,0.9f,0.9f,1
		own 10 1,0,1,0 1,0.9f,1,0
		own 11 1,0,1,1 1,0.9f,1,1
		own 12 1,1,0,0 1,1,0.9f,0.9f
		own 13 1,1,0,1 1,1,0.9f,1
		into() { echo "into$1 $2 -1,-1,-1,-1 3 3000 5000 -DSCN_TO=$3 -DSCN_SETTLE=0"; }
		into 1 1,0,1,0 0,1,1,1
		into 2 0,1,1,1 1,1,1,0
		into 3 1,1,1,0 1,0,1,0
		into 4 0,1,0,1 1,1,1,1
		i=0
		for at in 0.8f,0.6f,0.7f,0.4f 0.3f,0.9f,0.8f,0.7f 0.6f,0.6f,0.9f,0.9f 0.9f,0.3f,0.6f,0.6f 0.55f,0.8f,0.45f,1.0f 0.2f,0.4f,0.7f,0.3f 0.7f,0.7f,0.3f,0.8f 0.45f,0.55f,1.0f,0.55f; do
			i=$((i + 1))
			echo "sea$i $at -1,-1,-1,-1 $((i + 3)) 4000 5000"
		done
	fi
} | OUTDIR="$OUT" xargs -P"$(nproc)" -L1 sh "$0" one
python3 - "$OUT" "$WHAT" <<'P'
import glob, json, os, sys
out, what = sys.argv[1:]
B = 64e6 * 96 / 48000 / 100          # cycles in one point: 1 % of a 2 ms block
AVG, WORST = 57.5, 67.0
R = {os.path.basename(f)[:-5]: json.load(open(f)) for f in glob.glob(out + "/*.json")}
if what == "parts":
    r = R["rest"]["avg"] / B
    print(f"space and output: {r:.1f}, worst 2 ms {R['rest']['worst'] / B:.1f}")
    for k in sorted(R):
        if k[:3] in ("arp", "kit", "pad"):
            print(f"{k}: {R[k]['avg'] / B - r:.1f} on top, worst {R[k]['worst'] / B:.1f}")
        elif k[:3] == "tex" and k != "texbase":
            print(f"{k}: {(R[k]['avg'] - R['texbase']['avg']) / B:.1f} on top, worst {R[k]['worst'] / B:.1f}")
    sys.exit()
bad = 0
for k in sorted(R):
    a, w = R[k]["avg"] / B, R[k]["worst"] / B
    good = a <= AVG and w <= WORST
    bad += not good
    print(f"{'pass' if good else 'OVER'}  {k:9s} {a:5.1f} average, {w:5.1f} worst 2 ms block, stack {R[k]['stack']} B")
print(f"limits {AVG} and {WORST}: " + ("all inside" if not bad else f"{bad} over"))
sys.exit(1 if bad else 0)
P
