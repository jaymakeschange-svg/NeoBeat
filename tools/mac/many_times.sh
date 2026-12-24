#!/bin/bash
# NeoBeat in Apple's own checker many times over, some of them at once: what goes wrong one time in ten shows here. Mostly the way
# pluginval asks for it at its strictest, "-stress 20", where several threads change and play the plug-in at the same time.
# usage: many_times.sh <times>       (NeoBeat has to be installed)
N="${1:-40}"; HERE="$(cd "$(dirname "$0")" && pwd)"; mkdir -p many; rm -rf many/*
one() { perl -e 'alarm shift; exec @ARGV or die' 180 auval $2 -v aumu Nb31 Mrbl > "many/$1.txt" 2>&1; r=$?; [ $r = 0 ] && grep -q "AU VALIDATION SUCCEEDED" "many/$1.txt" || { echo "time $1 ($2) ended with $r: $(grep -iE 'error|fail|libc|abi|terminat|malloc|abort' "many/$1.txt" | head -3 | tr '\n' ' ') last line: $(tail -1 "many/$1.txt")"; echo x >> many/bad; }; }
t0=$(date +%s)
for i in $(seq 1 $((N / 4))); do one a$i "-strict -stress 20"; done
for i in $(seq 1 $((N / 4))); do for k in 1 2 3; do one b$i$k "$([ $k = 2 ] || echo "-strict -stress 20")" & done; wait; done
echo "one of them took: $(grep -iE "stress|seconds|time:" many/a1.txt | head -6 | tr '\n' '|')"
echo "$N times in $(($(date +%s) - t0)) s; $(cat many/bad 2>/dev/null | wc -l | tr -d ' ') went wrong"
sleep 12; python3 "$HERE/crash.py" "auval|neobeat|pluginval" 6; [ ! -f many/bad ]
