#!/bin/sh
# sidec/ways.h anew: sh host/ways.sh DIR, with the host's objects (QD_SIDEC, QD_OPEN) in DIR
cd "$(dirname "$0")/.." || exit 1
D=$1
gcc -std=gnu99 -O2 -DQD_SIDEC -DQD_OPEN -DSIDEC_NOTES="\"$PWD/sidec/notes.bin\"" -I. -I../living_lfo/glag host/ways.c $(ls "$D"/*.o | grep -v sidec.o) -lm -o "$D/ways" || exit 1
for p in 0 1 2 3 4 5 6 7 8 9 10 11; do for s in 0 1 2 3; do echo $p $s; done; done | xargs -P 4 -L 1 "$D/ways" 2> "$D/ways.log" | sort -n -k1,1 -k2,2 > "$D/ways.txt"
[ "$(wc -l < "$D/ways.txt")" = 48 ] || exit 1
{
	echo '/* made by host/ways.c: not to be changed by hand */'
	echo 'static const uint8_t OW_TRIM[12][4][12] = {'
	awk '{ s = ""; for (i = 3; i <= NF; i++) s = s (i > 3 ? ", " : "") $i; printf "%s{%s}%s", $2 == 0 ? "\t{" : " ", s, $2 == 3 ? "},\n" : "," }' "$D/ways.txt"
	echo '};'
} > sidec/ways.h
