#!/bin/bash
# Null tests for NeoBeat's Airwindows ports (Source/dsp/airwindows): each original, compiled unchanged,
# runs beside its port on the same sound and every output sample must match.
#
#   tools/airwindows/null_test.sh [airwindows checkout]
#
# Without a checkout, the five plugins are fetched beside this repository at the commit the ports were
# made from (a sparse, partial clone). Both sides are compiled with the same compiler and flags, without
# -march=native, so neither may fuse operations the other does not.
set -euo pipefail
repo="$(cd "$(dirname "$0")/../.." && pwd)"
top="$(dirname "$repo")"
aw="${1:-$top/airwindows}"
commit=6d87013e5091dbc907af7d62ab9451c0afb44b6e
plugins="BussColors4 Logical4 Point Stonefire ClipOnly2"

if [ ! -d "$aw/plugins/LinuxVST/src/ClipOnly2" ]; then
    echo "Fetching the five Airwindows plugins at ${commit:0:8}..."
    git init -q "$aw"
    git -C "$aw" remote add origin https://github.com/airwindows/airwindows.git 2>/dev/null || true
    git -C "$aw" sparse-checkout set --no-cone $(for p in $plugins; do echo "/plugins/LinuxVST/src/$p/"; done) /LICENSE
    git -C "$aw" fetch -q --filter=blob:none origin master
    git -C "$aw" checkout -q "$commit"
fi

out="$(mktemp -d)"
failed=0
for entry in "BussColors4 1 4 1" "Logical4 2 5 1" "Point 3 3 1" "Stonefire 4 4 1" "ClipOnly2 5 0 0"; do
    set -- $entry
    name=$1; src="$aw/plugins/LinuxVST/src/$name"
    g++ -std=c++17 -O2 -w -I "$repo/tools/airwindows/vst_shim" -I "$src" -I "$repo/Source" \
        -DPLUGIN="$name" -DPLUGIN_ID="$2" -DNUM_PARAMS="$3" -DHAS_FPD="$4" \
        -DORIGINAL_HEADER="\"$name.h\"" -DPORT_HEADER="\"dsp/airwindows/$name.h\"" \
        "$repo/tools/airwindows/null_test.cpp" "$src/$name.cpp" "$src/${name}Proc.cpp" -o "$out/null_$name"
    "$out/null_$name" || failed=1
done
rm -rf "$out"
exit $failed
