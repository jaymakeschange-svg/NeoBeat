#!/bin/bash
# Makes docs/manual/NeoBeat manual.pdf, on Linux, from start to finish:
#   tools/manual/make.sh <NeoBeatWalk> <a folder called "My sounds", with a couple of dozen one-shots in it>
# NeoBeatWalk is the tester's edition's (cmake -DNEOBEAT_TESTER=ON -DNEOBEAT_SNAPSHOT=ON, target NeoBeatWalk). It does every page's
# steps in the real window and takes the pictures; if a step doesn't go as it is written, there is no manual. "words" in place of the
# first argument keeps the pictures as they are and only sets the text again.
set -e; [ "$(uname)" = Linux ] || { echo "This runs on Linux."; exit 1; }
HERE="$(cd "$(dirname "$0")" && pwd)"; ROOT="$(cd "$HERE/../.." && pwd)"; PICS="$ROOT/docs/manual/pictures"
if [ "$1" != words ]; then
  # a home like a Mac's, for the names of folders that can be read in the pictures (on a Mac, NeoBeat keeps your work in Music)
  WALK="$(realpath "$1")"; SOUNDS="$(realpath "$2")"; W=/Users/you; rm -rf /Users/you; mkdir -p "$W/Music" "$W/.config" "$PICS"; cp -r "$SOUNDS" "$W/Music/My sounds"; echo "XDG_DOCUMENTS_DIR=\"$W/Music\"" > "$W/.config/user-dirs.dirs"
  (cd "$W" && HOME="$W" xvfb-run -a -s "-screen 0 1600x1000x24" "$WALK" out < "$HERE/steps.txt") | tee "$W/log.txt" | grep -E "NOT AS WRITTEN|steps did not|Everything went" || true
  grep -q "Everything went as it is written" "$W/log.txt"
  cp "$W"/out/*.png "$PICS/"; rm -rf "$W"
fi
python3 "$HERE/make_manual.py"
