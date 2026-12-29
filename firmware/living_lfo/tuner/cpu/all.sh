#!/bin/sh
# after the loudness runs: every harbor at x1, at x1/8 and x8, and with everything let go
cd "$(dirname "$0")/.."
while pgrep -x match >/dev/null; do sleep 2; done
for h in 5 14 15 9 11 13 8 3 4 12 7 6 10 2 0 1; do echo "c$h $h 1.0 800 2000 0"; done > build/jobs
for h in 5 14 15 9 11 13 8 3 4 12 7 6 10 2 0 1; do echo "n$h $h 1.0 300 1500 131071"; done >> build/jobs
for h in 5 14 15 9 11 13 8 3 4 12 7 6 10 2 0 1; do echo "s$h $h 0.125 1200 800 0"; echo "f$h $h 8.0 400 800 0"; done >> build/jobs
xargs -P4 -L1 sh cpu/one.sh < build/jobs > build/cyc.log 2>&1
