cd "$(dirname "$0")/.."
# the pads by themselves, each at a stop where it is heard; after the rest
while pgrep -x match >/dev/null || pgrep -f cpu/all.sh >/dev/null; do sleep 2; done
printf '%s\n' "0 1" "2 1" "8 1" "9 1" "10 1" "11 1" "13 1" "4 0.125" "15 0.125" | xargs -P4 -L1 sh -c './build/match2 36 $0 0 $1 > build/p$0.json'
