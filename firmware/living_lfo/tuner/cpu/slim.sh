#!/bin/sh
# every harbor with everything slim (z), with v23's own effects told apart (x), and Glag's effects (g): sh cpu/slim.sh z|x|g
cd "$(dirname "$0")/.."
H="5 14 15 9 11 13 8 3 4 12 7 6 10 2 0"
case $1 in
z) for h in $H; do echo "z$h $h 1.0 300 400 0 8191 1 1 1 1 1 1"; done;;
x) for h in $H; do echo "x$h $h 1.0 300 200 0 0 0 0 0 0 0 0"; done;;
g) echo "gS 5 1.0 100 100 0 1023 2 2 6 1 6 1"; echo "g2 5 1.0 100 100 0 1023 2 2 2 1 2 1"; echo "g3 5 1.0 100 100 0 1023 2 2 3 1 3 1"; echo "g4 5 1.0 100 100 0 1023 2 2 4 1 4 1"; echo "g5 5 1.0 100 100 0 1023 2 2 5 1 5 1";;
esac > build/jobs_$1
# (what they share is made by the first one, alone)
[ -f build/cpu_p/done ] || sh cpu/one.sh warm 2 1.0 10 10 0 0 > /dev/null 2>&1
xargs -P4 -L1 sh cpu/one.sh < build/jobs_$1 > build/cyc_$1.log 2>&1
