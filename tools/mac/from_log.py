# The pictures that first_open.sh, installer_windows.sh and pictures.sh write into a job's log, back as files. A chat's workspace
# can read the log of a job that has ended, but not its artifacts:
#   gh api repos/<owner>/<repo>/actions/jobs/<job id>/logs > job.txt; python3 -I tools/mac/from_log.py job.txt <folder>
import base64, os, re, sys

lines = [re.sub(r'^\ufeff?\d{4}-\d\d-\d\dT[\d:.]+Z ', '', x) for x in open(sys.argv[1], encoding='utf-8', errors='replace').read().split('\n')]
folder = sys.argv[2]; os.makedirs(folder, exist_ok=True); i = 0
while i < len(lines):
    name = re.match(r'^PICTURE ([\w.-]+) ([\w.-]+)$', lines[i])
    if name:
        i += 1; text = ''
        while i < len(lines) and not lines[i].startswith('END OF PICTURE'): text += lines[i].strip(); i += 1
        text = re.sub(r'[^A-Za-z0-9+/]', '', text); text += '=' * (-len(text) % 4)
        path = os.path.join(folder, name.group(1) + '_' + name.group(2) + '.jpg')
        with open(path, 'wb') as f: f.write(base64.b64decode(text))
        print(path)
    i += 1
