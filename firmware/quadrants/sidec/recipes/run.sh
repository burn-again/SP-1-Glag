#!/bin/sh
# Every note of each tuned harbor from its own deal (seed 7 + harbor, 20 min) and from eleven others (4 min each), into r/HARBOR_SEED.txt.
# In a tree set up as firmware/living_lfo/tuner/README.md says, after `sh firmware/living_lfo/tuner/mk.sh`. T= that tuner folder.
# Then: python3 an.py 0 2 3   (harbors by number; what stays, what differs, how busy)
set -e
cd "$(dirname "$0")"; T=${T:-../../../living_lfo/tuner}; mkdir -p r
cc -O1 -w -I$T -I$T/.. -I$T/../web -I$T/../glag -DGL_DEMO_PIECES host.c $T/build/lt_glag.o $T/build/lt_synth.o $T/build/ll_glag.o $T/build/ll.o $T/build/lt_gspace.o -o host -lm -ldl
for h in 0 2 3 4 5 6 7 8 9 10 11 12 15; do
	echo "$h $((7 + h)) 1200"
	for s in 101 102 103 104 105 106 107 108 109 110 111; do echo "$h $s 240"; done
done | xargs -P4 -L1 sh -c './host $0 $1 $2 > r/$0_$1.txt'
