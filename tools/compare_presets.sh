#!/bin/bash
# Renders every factory preset with two builds of NeoBeat and compares them, preset by preset: the
# check after every build step that the sound changed only where the step meant it to (fix N1).
#
#   tools/compare_presets.sh <before-commit> [bars]
#
# The 'before' commit is checked out into a worktree beside this repository and built there; this
# working tree is the 'after'. Only NeoBeatRender is built (Linux, -DNEOBEAT_SNAPSHOT=ON), in
# build-render-before and build-render-after beside the repository. JUCE comes from JUCE_DIR when it is
# set (a checkout of the tag in CMakeLists.txt), otherwise CMake fetches it; ccache is used when present.
# The renders go to renders/before-<commit> and renders/after, then tools/compare_renders.py prints the
# result. Exit code: 0 nothing changed, 1 something did, 2 a render is missing.
set -euo pipefail

before="${1:?usage: tools/compare_presets.sh <before-commit> [bars]}"
bars="${2:-4}"
repo="$(cd "$(dirname "$0")/.." && pwd)"
top="$(dirname "$repo")"
commit="$(git -C "$repo" rev-parse --short "$before")"
wt="$top/wt-render-$commit"

if ! git -C "$repo" cat-file -e "$commit:tools/RenderPresets.cpp" 2>/dev/null; then
    echo "$commit has no tools/RenderPresets.cpp (it came in with build step 1), so it cannot render its presets." >&2
    exit 2
fi
[ -d "$wt" ] || git -C "$repo" worktree add --detach "$wt" "$commit" >/dev/null

args=(-DCMAKE_BUILD_TYPE=Release -DNEOBEAT_SNAPSHOT=ON)
[ -n "${JUCE_DIR:-}" ] && args+=(-DJUCE_DIR="$JUCE_DIR")
command -v ccache >/dev/null && args+=(-DCMAKE_CXX_COMPILER_LAUNCHER=ccache -DCMAKE_C_COMPILER_LAUNCHER=ccache)
jobs="$(nproc)"

build () {   # <source> <build folder>
    cmake -S "$1" -B "$2" "${args[@]}" >/dev/null
    cmake --build "$2" --target NeoBeatRender -j"$jobs" >/dev/null
}
echo "Building the renderer at $commit and in this working tree..."
build "$wt" "$top/build-render-before"
build "$repo" "$top/build-render-after"

mkdir -p "$top/renders"
rm -rf "$top/renders/before-$commit" "$top/renders/after"
echo "Rendering every factory preset, $bars bars each, with both builds..."
( cd "$top/renders" && "$top/build-render-before/NeoBeatRender_artefacts/Release/NeoBeatRender" "before-$commit" "$bars" >/dev/null )
( cd "$top/renders" && "$top/build-render-after/NeoBeatRender_artefacts/Release/NeoBeatRender" after "$bars" >/dev/null )
python3 "$repo/tools/compare_renders.py" "$top/renders/before-$commit" "$top/renders/after"
