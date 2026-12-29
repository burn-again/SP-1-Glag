#!/bin/sh
# everything let go, with the note engine tightened (its own objects); 0001 with only the synth's parts let go; then the loudness runs again
cd "$(dirname "$0")/.."
while pgrep -f cpu/one.sh >/dev/null; do sleep 2; done
(for a in 0 1; do ./build/same_t 20 $a 2 > build/same_t$a.txt & done; wait)
cat build/same_t0.txt build/same_t1.txt | cmp - build/same_o.txt && echo SAME > build/same.res || echo DIFFERS > build/same.res
rm -rf build/cpu_o2; sh cpu/two.sh nn0 0 1.0 300 1000 131071
(for h in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do echo "nn$h $h 1.0 300 1000 131071"; done; echo "z1 1 1.0 800 1500 8191") | xargs -P4 -L1 sh cpu/two.sh
sh t/match.sh
echo done > build/after.res
