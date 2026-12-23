#!/bin/bash
# What it looks like on this Mac, written into the log as text (base64), since that is all that can be read from outside:
# the program on the screen, and what the tester meets when he opens an installer that came by mail or from the web.
# usage: pictures.sh [build folder]
show() { echo "PICTURE $1 $(sw_vers -productVersion)"; base64 -i "$2"; echo "END OF PICTURE"; }
small() { sips -s format jpeg -s formatOptions 60 -Z "${3:-1400}" "$1" --out "$2" > /dev/null 2>&1; }
screen() { screencapture -x pics/screen.png && small pics/screen.png pics/screen.jpg 1600 && show "$1" pics/screen.jpg; }
mkdir -p pics
if [ -n "${1:-}" ]; then "$1/NeoBeatSnapshot_artefacts/Release/NeoBeatSnapshot" pics/shots 00 01 > /dev/null 2>&1; ls pics/shots | head; for p in pics/shots/00_*.png pics/shots/01_*.png; do [ -f "$p" ] && small "$p" pics/s.jpg && show "$(basename "$p" .png)" pics/s.jpg; done; fi
APP="/Applications/NeoBeat 3.1.app"; REPORTS="$HOME/Library/Logs/DiagnosticReports"; bad=0
if [ -d "$APP" ]; then
    open "$APP"; sleep 12; pgrep -fl "NeoBeat 3.1.app" | head -3 || { echo "It did not open"; bad=1; }
    screen app_on_screen
    # it has to end by itself, without "quit unexpectedly"
    perl -e 'alarm 60; exec @ARGV' osascript -e 'tell application "NeoBeat 3.1" to quit'; for i in 1 2 3 4 5 6 7 8 9 10; do pgrep -f "NeoBeat 3.1.app" > /dev/null || break; sleep 1; done
    if pgrep -f "NeoBeat 3.1.app" > /dev/null; then echo "It did not quit when asked"; screen would_not_quit; pkill -f "NeoBeat 3.1.app"; else echo "It quit when asked"; fi
fi
sleep 8; if ls "$REPORTS" 2> /dev/null | grep -iE "neobeat|pluginval|auval"; then
    echo "SOMETHING CRASHED:"; bad=1; for r in $(ls -t "$REPORTS" | grep -iE "neobeat|pluginval|auval" | tr ' ' '?' | head -3); do echo "== $r"; head -c 9000 "$REPORTS"/$r; echo; done
else echo "No crash report of NeoBeat, auval or pluginval"; fi
PKG="dist/2 Install NeoBeat.pkg"
if [ -f "$PKG" ]; then
    echo "Gatekeeper: $(spctl --status 2>&1)"; cp "$PKG" "$HOME/Downloads/Install NeoBeat.pkg"; xattr -w com.apple.quarantine "0083;$(printf %x "$(date +%s)");Safari;$(uuidgen)" "$HOME/Downloads/Install NeoBeat.pkg"
    # (open comes back only when the question it leads to has been answered)
    open "$HOME/Downloads/Install NeoBeat.pkg" > /dev/null 2>&1 & sleep 10; screen installer_opened
    perl -e 'alarm 30; exec @ARGV' osascript -e 'tell application "System Events" to key code 53' > /dev/null 2>&1; sleep 3; screen after_escape
    pkill -x open; pkill -x Installer; open "x-apple.systempreferences:com.apple.settings.PrivacySecurity.extension?Security" > /dev/null 2>&1 & sleep 10; screen privacy_and_security
    perl -e 'alarm 30; exec @ARGV' osascript -e 'tell application "System Events" to key code 119' > /dev/null 2>&1; sleep 3; screen privacy_and_security_end
fi
exit $bad
