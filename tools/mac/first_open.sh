#!/bin/bash
# What a tester meets when he opens the installer that came by mail or from the web, one window after the other: page 3 of the manual,
# done on this Mac by clicking what the page says (hand.swift). Every window's words and a picture of it go into the log.
# usage: first_open.sh [installer]     (without one a small empty one is made: macOS asks the same about it)
HERE="$(cd "$(dirname "$0")" && pwd)"; mkdir -p pics; swiftc -O "$HERE/hand.swift" -o hand 2>&1 | grep -i "error:"; ls -la hand; HAND="$PWD/hand"; S=pics/screen.png
show() { echo "PICTURE $1 $(sw_vers -productVersion)"; base64 -i "$2"; echo "END OF PICTURE"; }
look() { screencapture -x $S; }
note() { look; sips -s format jpeg -s formatOptions 60 -Z 1600 $S --out pics/screen.jpg > /dev/null 2>&1; echo "---- $1, the words on the screen:"; "$HAND" words $S; show "$1" pics/screen.jpg; }
# until <words> <seconds>: until they are on the screen
until_there() { for i in $(seq 1 $(($2 / 3))); do look; "$HAND" has $S "$1" && { echo "(\"$1\" is there after about $((i * 3)) s)"; return 0; }; sleep 2; done; echo "(\"$1\" did not come within $2 s)"; return 1; }
press() { look; "$HAND" click $S "$1" || { [ -n "${2:-}" ] && "$HAND" at $2; }; }
F="$HOME/Downloads/2 Install NeoBeat.pkg"; rm -f "$F"
if [ -n "${1:-}" ] && [ -f "$1" ]; then cp "$1" "$F"; else mkdir -p empty/tmp && pkgbuild --root empty --identifier com.marbelite.look --version 1 "$F" > /dev/null; fi
xattr -w com.apple.quarantine "0083;$(printf %x "$(date +%s)");Safari;$(uuidgen)" "$F"
# a password that is known, on this Mac that lives for a few minutes, to see the whole way through
sudo sysadminctl -resetPasswordFor "$(whoami)" -newPassword neobeat 2>&1 | tail -1

echo "== 1. double-click"; open "$F" > /dev/null 2>&1 &
until_there "Not Opened" 60; note 1_not_opened; press Done "$([ "$(sw_vers -productVersion | cut -d. -f1)" = 27 ] && echo "0.4994 0.516" || echo "0.4994 0.4311")"; sleep 3; note 1_after_done
echo "== 2. System Settings, Privacy & Security"; open "x-apple.systempreferences:com.apple.settings.PrivacySecurity.extension" > /dev/null 2>&1 &
until_there "Privacy & Security" 90; sleep 5; note 2_as_it_opens
for i in 1 2 3 4; do look; "$HAND" has $S "Open Anyway" && break; "$HAND" wheel -12; sleep 2; done; note 2_scrolled_down
echo "== 3. Open Anyway"; press "Open Anyway"; sleep 6; note 3_once_more; look; "$HAND" click $S "Open Anyway" first; sleep 6; note 3_password
"$HAND" type neobeat; "$HAND" key 36; sleep 10; note 3_after_password
echo "== 4. the installer"; until_there "Continue" 40; note 4_continue; press Continue; sleep 4; note 4_next; press Install; sleep 5; note 4_install
"$HAND" type neobeat; "$HAND" key 36; until_there "Close" 60; note 4_done; press Close; sleep 3; note 4_closed
ls -d "/Applications/NeoBeat 3.1.app" 2> /dev/null; ls "$F" 2> /dev/null; exit 0
