#!/bin/sh
# the parts too rare or too slow to be caught in the first half minute at x1
cd "$(dirname "$0")/.."
while [ ! -f build/after.res ]; do sleep 2; done
printf '%s\n' "30 0 7 4 e0_7" "30 14 7 0.125 e14_7" "60 4 4 0.25 e4_4" "60 9 4 2 e9_4" "60 11 4 2 e11_4" "90 12 4 1 e12_4" "60 14 4 1 e14_4" | xargs -P4 -L1 sh -c './build/match $0 $1 $2 $3 > build/$4.json'
echo done > build/extra.res
