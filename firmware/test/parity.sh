#!/bin/sh
# Checks that the firmware behaves and draws exactly like the browser version.
set -e
cd "$(dirname "$0")"
out=$(mktemp -d)
c++ -std=c++17 -O2 -Wall -Wextra -ffp-contract=off -fsanitize=address,undefined parity.cpp ../src/sim.cpp ../src/scene.cpp -o "$out/parity"
compare() {
  node parity.js $1 > "$out/$1.js.txt" & js=$!
  "$out/parity" $1 > "$out/$1.cpp.txt" & cpp=$!
  wait $js && wait $cpp || return 1
  cmp "$out/$1.js.txt" "$out/$1.cpp.txt" || return 1
  echo "$1: identical ($(wc -l < "$out/$1.js.txt" | tr -d ' ') fingerprints)"
}
compare day & a=$!
compare pictures & b=$!
compare surprises & c=$!
ok=0
for p in $a $b $c; do wait $p || ok=1; done
exit $ok
