# Writes out where a program crashed, from the reports macOS keeps (~/Library/Logs/DiagnosticReports): what stopped it, the thread it
# happened in from the top down, and what the other threads were doing.
# usage: crash.py <words in the file's name, with a | between them> [how many]
import glob, json, os, re, sys
kinds = re.compile (sys.argv[1], re.I); most = int (sys.argv[2]) if len (sys.argv) > 2 else 3
files = [f for f in glob.glob (os.path.expanduser ('~/Library/Logs/DiagnosticReports/*.ips')) if kinds.search (os.path.basename (f))]
files.sort (key=os.path.getmtime); seen = {}
def line (r, f):
    im = r['usedImages'][f['imageIndex']] if f.get ('imageIndex', -1) < len (r['usedImages']) else {}
    return f"{im.get ('name', '?'):<28.28} {f.get ('symbol', '?')[:150]} + {f.get ('symbolLocation', f.get ('imageOffset', 0))}"
for f in files:
    try: r = json.loads (open (f).read().split ('\n', 1)[1])
    except Exception as e: print ('not readable:', os.path.basename (f), e); continue
    k = r.get ('faultingThread', 0); t = r['threads'][k]; where = [line (r, x) for x in t['frames']]
    key = '|'.join (where[:14]); seen[key] = seen.get (key, 0) + 1
    if seen[key] > 1 or len (seen) > most: continue
    print (f"== {os.path.basename (f)}: {r.get ('exception', {}).get ('type')} {r.get ('exception', {}).get ('signal', '')} | {json.dumps (r.get ('asi', {}))[:600]}")
    print (f"   lived from {r.get ('procLaunch')} to {r.get ('captureTime')}, started by {r.get ('parentProc')}")
    print (f"   thread {k} {t.get ('name', '')} {t.get ('queue', '')}"); [print ('     ', w) for w in where[:40]]
    for i, o in enumerate (r['threads']):
        if i != k: print (f"   thread {i} {o.get ('name', '')} {o.get ('queue', '')}"); [print ('        ', line (r, x)) for x in o['frames'][:(30 if i == 0 else 9)]]
print (f"{len (files)} crash reports, {len (seen)} different places: {sorted (seen.values(), reverse=True)}")
