#!/bin/bash
# What a tester meets when he opens the installer that came by mail or from the web, one window after the other: page 3 of the manual,
# done on this Mac by clicking what the page says. Every window's own words and a picture of it go into the log.
# usage: first_open.sh [installer]     (without one a small empty one is made: macOS asks the same about it)
show() { echo "PICTURE $1 $(sw_vers -productVersion)"; base64 -i "$2"; echo "END OF PICTURE"; }
screen() { screencapture -x pics/screen.png && sips -s format jpeg -s formatOptions 60 -Z 1600 pics/screen.png --out pics/screen.jpg > /dev/null 2>&1 && show "$1" pics/screen.jpg; }
within() { perl -e 'alarm shift; exec @ARGV or die' "$@"; }
# every word and every button in a program's windows
words() { echo "WINDOWS OF $1:"; within 40 osascript -e "tell application \"System Events\" to tell process \"$1\"
set out to \"\"
repeat with w in windows
set out to out & \"[window \" & (name of w as text) & \"]\" & linefeed
repeat with e in (entire contents of w)
try
set r to role of e
if r is in {\"AXButton\", \"AXStaticText\", \"AXHeading\", \"AXTextField\", \"AXSecureTextField\"} then
set n to \"\"
try
set n to name of e as text
end try
set v to \"\"
try
set v to value of e as text
end try
set d to \"\"
try
set d to description of e as text
end try
set out to out & r & \" | \" & n & \" | \" & v & \" | \" & d & linefeed
end if
end try
end repeat
end repeat
return out
end tell" 2>&1 | grep -v "missing value | missing value" | head -${2:-60}; }
# clicks a button by its name, wherever it is in a program's windows
click() { within 40 osascript -e "tell application \"System Events\" to tell process \"$1\"
repeat with w in windows
repeat with e in (entire contents of w)
try
if role of e is \"AXButton\" and ((name of e as text) is \"$2\" or (description of e as text) is \"$2\") then
click e
return \"clicked $2\"
end if
end try
end repeat
end repeat
return \"NO BUTTON CALLED $2\"
end tell" 2>&1; }
running() { pgrep -x "$1" > /dev/null; }
mkdir -p pics; F="$HOME/Downloads/2 Install NeoBeat.pkg"; rm -f "$F"
if [ -n "${1:-}" ] && [ -f "$1" ]; then cp "$1" "$F"; else mkdir -p empty/tmp && pkgbuild --root empty --identifier com.marbelite.look --version 1 "$F" > /dev/null; fi
xattr -w com.apple.quarantine "0083;$(printf %x "$(date +%s)");Safari;$(uuidgen)" "$F"
# a password that is known, on this Mac that lives for an hour, to see the whole way through
sudo sysadminctl -resetPasswordFor "$(whoami)" -newPassword neobeat 2>&1 | tail -1

echo "== 1. double-click"; open "$F" > /dev/null 2>&1 &
for i in $(seq 1 12); do sleep 5; within 10 osascript -e 'tell application "System Events" to count windows of process "CoreServicesUIAgent"' 2> /dev/null | grep -q '[1-9]' && break; done; echo "it came after about $((i * 5)) s"
screen 1_not_opened; words CoreServicesUIAgent; click CoreServicesUIAgent Done; sleep 2

echo "== 2. System Settings, Privacy & Security"; open "x-apple.systempreferences:com.apple.settings.PrivacySecurity.extension" > /dev/null 2>&1 & sleep 12; screen 2_as_it_opens
within 30 osascript -e 'tell application "System Settings" to activate' -e 'tell application "System Events" to key code 119'; sleep 3; screen 2_scrolled_down; words "System Settings" 90 | grep -iE "NeoBeat|Open|Security|blocked|allow|window" | head -20
echo "== 3. Open Anyway"; click "System Settings" "Open Anyway"; sleep 6; screen 3_once_more; for p in CoreServicesUIAgent SecurityAgent "System Settings"; do running "$p" && [ "$p" != "System Settings" ] && words "$p"; done
click CoreServicesUIAgent "Open Anyway"; sleep 6; screen 3_password; for p in CoreServicesUIAgent SecurityAgent; do running "$p" && words "$p"; done
within 20 osascript -e 'tell application "System Events" to keystroke "neobeat"' -e 'delay 1' -e 'tell application "System Events" to key code 36'; sleep 10; screen 3_after_password
echo "== 4. the installer"; running Installer && words Installer; click Installer Continue; sleep 3; screen 4_continue; words Installer 30 | grep AXButton; click Installer Continue; sleep 2; click Installer Install; sleep 5; screen 4_install
within 20 osascript -e 'tell application "System Events" to keystroke "neobeat"' -e 'delay 1' -e 'tell application "System Events" to key code 36'; sleep 20; screen 4_done; words Installer 30; click Installer Close; sleep 3; screen 4_closed
ls -d "/Applications/NeoBeat 3.1.app" 2> /dev/null; ls "$F" 2> /dev/null; exit 0
