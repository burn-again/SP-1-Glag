# every part at the ends of its faders and at every stop, under the sanitizers
for i in $(seq 0 32); do for f in "0 0 0 0 -3" "1 1 1 1 3" "0 1 0 1 -2" "1 0 1 0 2" "1 1 0 0 -1" "0 0 1 1 1"; do echo "$i $f"; done; done | xargs -P2 -L1 sh -c './san /dev/null $0 3 $1 $2 $3 $4 $5 2>&1 | grep -E "runtime|ERROR" | head -2 | sed "s/^/$0 $1 $2 $3 $4 $5: /"'
