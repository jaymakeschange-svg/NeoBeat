#!/bin/bash
# Packs a Mac build into one installer: the VST3, the Audio Unit and the program, each where macOS looks for it.
# usage: make_installer.sh <build folder> <folder to put it in> <version>
#
# There is no Apple developer account behind it, so it is signed without a name (an Apple chip runs nothing unsigned) and macOS asks
# the tester once whether to open it: the manual shows how. What an installer puts in place is not asked about again, which is why
# this is an installer and not a folder to copy: copied by hand, every plug-in would be held back on its own.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"; BUILT="$1/NeoBeat_artefacts/Release"; OUT="$2"; VERSION="$3"; WORK="$(mktemp -d)"
[ -d "$BUILT" ] || BUILT="$1/NeoBeat_artefacts"
ROOT="$WORK/root"; mkdir -p "$OUT" "$ROOT/Library/Audio/Plug-Ins/VST3" "$ROOT/Library/Audio/Plug-Ins/Components" "$ROOT/Applications"
PARTS=("VST3/NeoBeat 3.1.vst3|Library/Audio/Plug-Ins/VST3" "AU/NeoBeat 3.1.component|Library/Audio/Plug-Ins/Components" "Standalone/NeoBeat 3.1.app|Applications")
for p in "${PARTS[@]}"; do
    from="$BUILT/${p%%|*}"; to="$ROOT/${p##*|}/$(basename "${p%%|*}")"
    ditto "$from" "$to"; xattr -cr "$to"
    codesign --force --sign - --timestamp=none "$to"; codesign --verify --strict "$to"
    exe="$to/Contents/MacOS/$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$to/Contents/Info.plist")"
    echo "$(basename "$to"): $(lipo -archs "$exe"), macOS $(vtool -show-build "$exe" | awk '/minos/ {print $2}' | sort -u | tr '\n' ' ')and later, $(du -sh "$to" | cut -f1)"
done
# every part goes where it says here, also when an older copy lies somewhere else
pkgbuild --analyze --root "$ROOT" "$WORK/parts.plist" > /dev/null
i=0; while /usr/libexec/PlistBuddy -c "Print :$i" "$WORK/parts.plist" > /dev/null 2>&1; do
    for k in BundleIsRelocatable BundleIsVersionChecked; do        # (macOS 26 leaves out what it would say "no" to anyway)
        /usr/libexec/PlistBuddy -c "Set :$i:$k false" "$WORK/parts.plist" 2> /dev/null || /usr/libexec/PlistBuddy -c "Add :$i:$k bool false" "$WORK/parts.plist"; done
    i=$((i + 1)); done
pkgbuild --root "$ROOT" --component-plist "$WORK/parts.plist" --scripts "$HERE/scripts" --identifier com.marbelite.neobeat31.installer --version "$VERSION" --install-location / "$WORK/NeoBeat.pkg" > /dev/null
sed "s/@VERSION@/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" --resources "$HERE/pages" "$OUT/2 Install NeoBeat.pkg" > /dev/null
rm -rf "$WORK"; ls -la "$OUT"
