#!/bin/bash
# Null tests for NeoBeat's Airwindows ports (Source/dsp/airwindows): each original, compiled unchanged,
# runs beside its port on the same sound and every output sample must match.
#
#   tools/airwindows/null_test.sh [airwindows checkout]
#
# Without a checkout, the plugins are fetched beside this repository at the commit the ports were
# made from (a sparse, partial clone). Both sides are compiled with the same compiler and flags, without
# -march=native, so neither may fuse operations the other does not.
set -euo pipefail
repo="$(cd "$(dirname "$0")/../.." && pwd)"
top="$(dirname "$repo")"
aw="${1:-$top/airwindows}"
commit=6d87013e5091dbc907af7d62ab9451c0afb44b6e
plugins="BussColors4 Logical4 Point Stonefire ClipOnly2 CloudCoat ClearCoat CrunchCoat Galactic3 Verbity2 Infinity2 kCathedral5 kPlate140 kWoodRoom TapeDelay2 PitchDelay PurestEcho Echojam"

if [ ! -d "$aw/plugins/LinuxVST/src/Echojam" ]; then
    echo "Fetching the Airwindows plugins at ${commit:0:8}..."
    git init -q "$aw"
    git -C "$aw" remote add origin https://github.com/airwindows/airwindows.git 2>/dev/null || true
    git -C "$aw" sparse-checkout set --no-cone $(for p in $plugins; do echo "/plugins/LinuxVST/src/$p/"; done) /LICENSE
    git -C "$aw" fetch -q --filter=blob:none origin master
    git -C "$aw" checkout -q "$commit"
fi

out="$(mktemp -d)"
failed=0
for entry in "BussColors4 1 4 1" "Logical4 2 5 1" "Point 3 3 1" "Stonefire 4 4 1" "ClipOnly2 5 0 0" \
    "CloudCoat 6 3 1" "ClearCoat 7 2 1" "CrunchCoat 8 4 1" "Galactic3 9 6 1" "Verbity2 10 4 1" "Infinity2 11 6 1" "kCathedral5 12 6 1" \
    "kPlate140 13 5 1" "kWoodRoom 14 6 1" "TapeDelay2 15 6 1" "PitchDelay 16 6 1" "PurestEcho 17 5 1" "Echojam 18 4 1"; do
    set -- $entry
    name=$1; src="$aw/plugins/LinuxVST/src/$name"
    g++ -std=c++17 -O2 -w -I "$repo/tools/airwindows/vst_shim" -I "$src" -I "$repo/Source" \
        -DAW_PURESTECHO_SAMPLES=65535 -DPLUGIN="$name" -DPLUGIN_ID="$2" -DNUM_PARAMS="$3" -DHAS_FPD="$4" \
        -DORIGINAL_HEADER="\"$name.h\"" -DPORT_HEADER="\"dsp/airwindows/$name.h\"" \
        "$repo/tools/airwindows/null_test.cpp" "$src/$name.cpp" "$src/${name}Proc.cpp" -o "$out/null_$name"
    "$out/null_$name" || failed=1
done
rm -rf "$out"
exit $failed
