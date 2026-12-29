#!/bin/sh
# Exports every part as an STL, ready to slice.
cd "$(dirname "$0")" || exit 1
scad=${OPENSCAD:-/Applications/OpenSCAD.app/Contents/MacOS/OpenSCAD}
mkdir -p stl
for p in front rear head hat eyes pupils moustache hands belt bum trousers boots pins badge base radio fit_test; do
  "$scad" -q --backend Manifold -D "part=\"$p\"" -o "stl/$p.stl" clockworker_case.scad || exit 1
done
