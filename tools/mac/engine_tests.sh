#!/bin/bash
# The sound engine's own tests, one after the other. usage: engine_tests.sh <folder with the programs>
cd "$1" || exit 1; bad=0; mkdir -p out
for t in test_sequencer test_livefx test_analysis test_workstation test_jack test_fx test_chain test_tabfx test_design; do
    s=$(date +%s); ./$t > out/$t.txt 2>&1; r=$?; echo "$t: $([ $r = 0 ] && echo passed || echo "FAILED ($r)") in $(($(date +%s) - s)) s, $(tail -1 out/$t.txt | cut -c1-160)"
    if [ $r != 0 ]; then bad=1; grep -iE "fail|not |wrong" out/$t.txt | head -20; tail -15 out/$t.txt; fi
done
./neobeat_cli preset 0 out/swingbeat.wav 2 | tail -1
exit $bad
