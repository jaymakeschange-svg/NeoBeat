#!/bin/bash
# Installs NeoBeat with its own installer, looks at what is there, and lets the checkers go over it.
# usage: check_installed.sh <installer> <how many times pluginval goes over each>
set -uo pipefail; PKG="$1"; TIMES="${2:-1}"; bad=0
[ -f "$PKG" ] || { echo "There is no installer: $PKG"; exit 1; }
within() { perl -e 'alarm shift; exec @ARGV or die' "$@"; }        # within <seconds> <program ...>: what hangs is stopped
echo "== the installer"; pkgutil --check-signature "$PKG" | head -3; sudo installer -pkg "$PKG" -target / -verboseR 2>&1 | grep -iE "installer:|error|fail" | tail -4
VST="/Library/Audio/Plug-Ins/VST3/NeoBeat 3.1.vst3"; AU="/Library/Audio/Plug-Ins/Components/NeoBeat 3.1.component"; APP="/Applications/NeoBeat 3.1.app"
for b in "$VST" "$AU" "$APP"; do if [ -d "$b" ]; then echo "there: $b ($(stat -f '%Su %Sp' "$b"))"; codesign --verify --strict "$b" || bad=1; xattr -lr "$b" | grep -i quarantine; else echo "MISSING: $b"; bad=1; fi; done
echo "== Apple's checker (auval)"; sleep 3
for try in 1 2 3; do within 600 auval -v aumu Nb31 Mrbl > auval.txt 2>&1; r=$?; [ $r = 0 ] && break; grep -q "didn't find the component" auval.txt || break; sleep 10; done
grep -E "AU VALIDATION|VERSION|Open Times|^COLD|^WARM|WARNING|ERROR|FAIL" auval.txt | head -30; [ $r = 0 ] || { bad=1; tail -40 auval.txt; }
if [ "$(uname -m)" = arm64 ] && arch -x86_64 /usr/bin/true 2> /dev/null; then echo "== and its Intel half, through Rosetta"; within 900 arch -x86_64 auval -v aumu Nb31 Mrbl 2>&1 | grep -E "AU VALIDATION|ERROR|FAIL" | head; fi
echo "== pluginval"; curl -sSLo pluginval.zip https://github.com/Tracktion/pluginval/releases/latest/download/pluginval_macOS.zip && unzip -qo pluginval.zip
for b in "$VST" "$AU"; do for ((i = 0; i < TIMES; ++i)); do
    seed=$((RANDOM * 32768 + RANDOM + 1)); s=$(date +%s)
    within 900 pluginval.app/Contents/MacOS/pluginval --strictness-level 10 --validate-in-process --random-seed $seed --timeout-ms 600000 "$b" > pv.txt 2>&1; r=$?
    echo "$(basename "$b"), seed $seed: $([ $r = 0 ] && echo SUCCESS || echo "FAILED ($r)") in $(($(date +%s) - s)) s"; [ $r = 0 ] || { bad=1; grep -nE "\*\*\*|FAILED|!!!" pv.txt | head; tail -60 pv.txt; }
done; done
exit $bad
