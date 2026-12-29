cd "$(dirname "$0")/.."
# every harbor's parts at x1; the pads of 0100 and 1111 at x1/8, where they are heard. The long ones first
printf '%s\n' "15 -1 1 m15" "9 -1 1 m9" "14 -1 1 m14" "13 -1 1 m13" "4 -1 1 m4" "5 -1 1 m5" "8 -1 1 m8" "11 -1 1 m11" "12 -1 1 m12" "1 -1 1 m1" "3 -1 1 m3" "7 -1 1 m7" "10 -1 1 m10" "6 -1 1 m6" "2 -1 1 m2" "0 -1 1 m0" "4 0 0.125 p4" "15 0 0.125 p15" | xargs -P4 -L1 sh -c './build/match 30 $0 $1 $2 > build/$3.json'
