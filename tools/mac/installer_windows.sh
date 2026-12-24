#!/bin/bash
# The windows of the installer itself, one after the other, as a tester sees them: made from the same description (distribution.xml, pages)
# around an empty package, so nothing has to be built. Their words and a picture of each go into the log.
# usage: installer_windows.sh [another distribution.xml ...]
HERE="$(cd "$(dirname "$0")" && pwd)"; mkdir -p pics work; swiftc -O "$HERE/hand.swift" -o hand 2>&1 | grep -i "error:"; HAND="$PWD/hand"; S=pics/screen.png
look() { screencapture -x $S; }
note() { look; sips -s format jpeg -s formatOptions 60 -Z 1600 $S --out pics/screen.jpg > /dev/null 2>&1; echo "---- $1, the words on the screen:"; "$HAND" words $S 2> /dev/null; echo "PICTURE $1 $(sw_vers -productVersion)"; base64 -i pics/screen.jpg; echo "END OF PICTURE"; }
until_there() { for i in $(seq 1 $(($2 / 3))); do look; "$HAND" has $S "$1" 2> /dev/null && return 0; sleep 2; done; echo "(\"$1\" did not come within $2 s)"; return 1; }
mkdir -p empty/tmp; pkgbuild --root empty --identifier com.marbelite.neobeat31.installer --version 1 work/NeoBeat.pkg > /dev/null
k=0; for d in "$HERE/distribution.xml" "$@"; do k=$((k + 1)); echo "==== $k. $(grep -E '<options|<domains' "$d" | tr -s ' ' | tr '\n' ' ')"
    sed 's/@VERSION@/1/' "$d" > work/d.xml; productbuild --distribution work/d.xml --resources "$HERE/pages" --package-path work "work/$k.pkg" > /dev/null || continue
    open "work/$k.pkg" > /dev/null 2>&1 & until_there "Continue" 60; sleep 2; note "$k-first"; look; "$HAND" click $S Continue 2> /dev/null; sleep 5; note "$k-second"; pkill -x Installer; sleep 3
done; exit 0
