#!/usr/bin/env python3
"""The manual for NeoBeat on the Mac: docs/manual/NeoBeat manual.pdf.

It is written for someone with ADHD (the user, 23 December 2026), so every page keeps to these:
  - one page is one thing to do, and all of it is on one screen: nothing to scroll, nothing to remember from another page;
  - the title says what you will do, the corner how long it takes, and the dots how far you are;
  - five steps at most, one action in each, in the words that stand in the window, with a box to tick;
  - the picture shows only the part that matters: the rest is dimmed, and the numbers in it are the steps' numbers;
  - every page ends the same way: how you know that it worked, and the one thing to do when it did not.
They follow the W3C's advice on writing for people with cognitive and learning disabilities (w3.org/TR/coga-usable: separate each
instruction, keep text succinct, make each step clear, use white spacing, limit interruptions, provide human help).

The pictures are made by tools/Walk.cpp, which does each page's steps in the real window (steps.txt), so a step that does not work
cannot be in here with a picture. The words are in pages.py. Run: tools/manual/make.sh"""
import html, json, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE)); PICS = os.path.join(ROOT, 'docs', 'manual', 'pictures')
OUT = os.path.join(ROOT, 'docs', 'manual', 'NeoBeat manual.pdf'); TMP = '/tmp/neobeat_manual'
sys.path.insert(0, HERE)
from pages import PAGES, FIRST, MORE, TEST, KEEP, VERSION          # the words

W, H = 320.0, 200.0                                                # a page, in millimetres

def inline(t):
    """**strong**, `a word on the screen`, [[id|text]] a jump to another page"""
    t = html.escape(t, quote=False); t = re.sub(r'\*\*(.+?)\*\*', r'<b>\1</b>', t); t = re.sub(r'`(.+?)`', lambda m: f'<span class="word{" long" if len(m[1]) > 22 else ""}">{m[1]}</span>', t)
    return re.sub(r'\[\[(\w+)\|(.+?)\]\]', r'<a class="jump" href="#\1">\2</a>', t)
def plain(t): return re.sub(r'\[\[\w+\|(.+?)\]\]', r'\1', re.sub(r'[*`]', '', t))

# ------------------------------------------------------------------ pictures
def cropped(name, crop):
    """the part of a picture that is shown, as a file of its own: small enough to send, sharp enough to read"""
    from PIL import Image
    x, y, w, h = crop; src = os.path.join(PICS, name + '.png'); os.makedirs(TMP, exist_ok=True); out = os.path.join(TMP, f'{name}_{x}_{y}_{w}_{h}.jpg')
    im = Image.open(src).convert('RGB'); k = im.width / 1440.0; im = im.crop((round(x * k), round(y * k), round((x + w) * k), round((y + h) * k)))
    if im.width > 1900: im = im.resize((1900, round(im.height * 1900 / im.width)), Image.LANCZOS)
    im.save(out, quality=88, subsampling=0); return 'file://' + out

def picture(p, ident):
    """p: file, crop (x, y, w, h in a window of 1440 x 900), marks [(number, x, y, w, h)] and, if its number would cover a word, 'over' or
    'under', dim, share (its width, of the column's)"""
    x, y, w, h = p.get('crop', (0, 0, 1440, 900)); share = p.get('share', 1.0); marks = [(*m, '')[:6] for m in p.get('marks', [])]; dim = p.get('dim', 0.36 if marks else 0); s = w / (1000.0 * share)
    out = [f'<div class="picture" style="aspect-ratio:{w}/{h};width:{100 * share:.1f}%">', f'<img src="{cropped(p["file"], (x, y, w, h))}" alt="">', f'<svg viewBox="{x} {y} {w} {h}" preserveAspectRatio="none">']
    if dim:
        holes = ''.join(f'<rect x="{a}" y="{b}" width="{c}" height="{d}" rx="{min(12, c / 2, d / 2)}" fill="#000"/>' for _, a, b, c, d, _ in marks)
        out.append(f'<mask id="m{ident}"><rect x="{x}" y="{y}" width="{w}" height="{h}" fill="#fff"/>{holes}</mask><rect x="{x}" y="{y}" width="{w}" height="{h}" fill="#000" opacity="{dim}" mask="url(#m{ident})"/>')
    r = 20 * s
    for n, a, b, c, d, _ in marks: out.append(f'<rect x="{a}" y="{b}" width="{c}" height="{d}" rx="{min(12, c / 2, d / 2)}" fill="none" stroke="#ffb27a" stroke-width="{3.0 * s}"/>')
    if 'file_at' in p:          # a sound on its way from the Finder to a name
        fx, fy, name, tx, ty = p['file_at']
        out.append(f'<path d="M{fx + 10} {fy - 34} C {fx - 10} {fy - 90}, {tx + 60} {ty + 60}, {tx} {ty + 4}" fill="none" stroke="#ffb27a" stroke-width="{3.4 * s}" stroke-dasharray="{9 * s} {7 * s}"/><path d="M{tx - 3 * s} {ty + 16 * s} L{tx} {ty + 2 * s} L{tx + 15 * s} {ty + 9 * s}" fill="none" stroke="#ffb27a" stroke-width="{3.4 * s}" stroke-linejoin="round"/>')
        out.append(f'<g transform="translate({fx - 28} {fy - 34})"><path d="M0 4 a4 4 0 0 1 4 -4 H40 L56 16 V68 a4 4 0 0 1 -4 4 H4 a4 4 0 0 1 -4 -4 Z" fill="#fff"/><path d="M40 0 L56 16 H44 a4 4 0 0 1 -4 -4 Z" fill="#c9d3ce"/>' + ''.join(f'<rect x="{9 + 5 * i}" y="{44 - v}" width="3" height="{2 * v}" fill="#1e6b4d"/>' for i, v in enumerate([16, 13, 11, 8, 6, 4, 3, 2])) + f'</g><rect x="{fx - 48}" y="{fy + 44}" width="96" height="20" rx="5" fill="#fff"/><text x="{fx}" y="{fy + 58.5}" font-family="Sans" font-size="13.5" fill="#17211c" text-anchor="middle">{name}</text>')
    for n, a, b, c, d, where in marks:
        if not n: continue
        # the number stands beside a low mark, to its left, and at the upper left corner of a high one, so that it covers no word
        low = d < 2.6 * r; cx, cy = (a + c / 2, b - 0.8 * r) if where == 'over' else (a + c / 2, b + d + 0.8 * r) if where == 'under' else (a - 0.75 * r, b + d / 2) if low else (a - 0.3 * r, b - 0.1 * r)
        cx = min(max(cx, x + r + 3 * s), x + w - r - 3 * s); cy = min(max(cy, y + r + 3 * s), y + h - r - 3 * s)
        out.append(f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="#b4541a" stroke="#fff" stroke-width="{2.4 * s}"/><text x="{cx}" y="{cy + 8.2 * s}" font-family="Display" font-size="{24 * s}" fill="#fff" text-anchor="middle">{n}</text>')
    out.append('</svg></div>'); return ''.join(out)

def pictures(p):
    ps = p['picture'] if isinstance(p['picture'], list) else [p['picture']]
    return '<div class="pictures">' + ''.join(picture(q, f'{p["id"]}{i}') for i, q in enumerate(ps)) + '</div>'

DRAWN = {'install': '''<div class="windows">
<div class="beside"><div class="win"><p><b>&ldquo;2 Install NeoBeat.pkg&rdquo; Not Opened</b></p><p>Apple could not verify it is free of malware &hellip;</p><div class="buttons"><span class="btn">Move to Trash</span><span class="btn here"><u>1</u>Done</span></div></div><p class="why"><b>Why does it say no?</b><br>Your Mac does that with every program that isn&rsquo;t registered with Apple. This test version isn&rsquo;t, yet.</p></div>
<div class="win wide"><p class="path">System Settings &rsaquo; Privacy &amp; Security &rsaquo; <b>Security</b></p><div class="line"><span>&ldquo;2 Install NeoBeat.pkg&rdquo; was blocked to protect your Mac.</span><span class="btn here"><u>3</u>Open Anyway</span></div></div>
<div class="win wide"><p class="path"><b>Install NeoBeat 3.1</b></p><div class="line"><span>Welcome</span><span class="btn here"><u>4</u>Continue</span></div></div></div>''', 'remove': '''<div class="drawn"><div class="tree"><p>Library &rsaquo; Audio &rsaquo; <b>Plug-Ins</b></p><ul><li><u>2</u>Components<i>NeoBeat 3.1.component</i></li><li><u>3</u>VST3<i>NeoBeat 3.1.vst3</i></li></ul><p><b>Applications</b></p><ul><li><u>4</u>NeoBeat 3.1</li></ul></div></div>'''}

# ------------------------------------------------------------------ the parts of a page
def top(p):
    i, n = p.get('of', (0, 0)); dots = '<span class="dots">' + ''.join(f'<i class="{"done" if j < i else "now" if j == i else ""}"></i>' for j in range(1, n + 1)) + '</span>' if n else ''
    return f'<div class="top"><span class="part">{p["part"]}</span>{dots}' + (f'<span class="time">{p["time"]}</span>' if p.get('time') else '') + '</div>'
def base(p, k):
    at = FIRST.index(p['id']) + 1 if p['id'] in FIRST else 0; on = f'<a class="next" href="#{FIRST[at]}">Next: {plain(BY[FIRST[at]]["title"])} &rarr;</a>' if 0 < at < len(FIRST) else ''
    return '<div class="base">' + ('<span></span>' if p['id'] == 'pages' else '<a href="#pages">&larr; The list of pages</a>') + f'{on}<span>{k}</span></div>'
def foot(p):
    if not (p.get('hear') or p.get('help')): return ''
    a = f'<div class="hear"><b>{p.get("hear_title", "It worked when")}</b>{inline(p["hear"])}</div>' if p.get('hear') else '<div style="visibility:hidden"></div>'
    b = f'<div class="help"><b>{p.get("help_title", "Not like that?")}</b>{inline(p["help"])}</div>' if p.get('help') else ''
    return f'<div class="foot">{a}{b}</div>'
def tick(field, say): return f'<span class="tick" data-field="{field}" data-kind="tick" data-say="{html.escape(plain(say))}"></span>'
def box(field, say, mm, lines=True): return f'<div class="field" data-field="{field}" data-kind="{"text" if lines else "line"}" data-say="{html.escape(say)}" style="height:{mm}mm"></div>'

def steps(p, ticks=True):
    out = []
    for i, s in enumerate(p['steps'], 1):
        t, small = s if isinstance(s, tuple) else (s, '')
        out.append(f'<li><span class="num">{i}</span><span class="say">{inline(t)}' + (f'<small>{inline(small)}</small>' if small else '') + '</span>' + (tick(f'{p["id"]}_{i}', t) if ticks else '<span></span>') + '</li>')
    return f'<ol class="steps{"" if ticks else " look"}">' + ''.join(out) + '</ol>'

def columns(p):
    out = []
    for c, (name, st, small) in enumerate(p['columns']):
        out.append(f'<div class="card"><h2>{name}</h2><ol class="steps">' + ''.join(f'<li><span class="num">{i}</span><span class="say">{inline(t)}</span>{tick(f"{p["id"]}_{c}_{i}", name + ": " + t)}</li>' for i, t in enumerate(st, 1)) + f'</ol><p class="under">{inline(small)}</p></div>')
    return '<div class="cards">' + ''.join(out) + '</div>'
def rounds(p):
    return '<div class="cards rounds">' + ''.join(f'<div class="card"><h2>{name}</h2><ul>' + ''.join(f'<li>{tick(f"{p["id"]}_{r}_{i}", t)}<span>{inline(t)}</span></li>' for i, t in enumerate(ts, 1)) + '</ul></div>' for r, (name, ts) in enumerate(p['rounds'])) + '</div>'
def report(p):
    f = p['id']
    return f'''<div class="report"><div>
<label>What did you do?</label>{box(f + "_did", "What did you do?", 27)}
<label>What happened?</label>{box(f + "_happened", "What happened?", 27)}
<label>What did you expect?</label>{box(f + "_expected", "What did you expect?", 19)}</div><div>
<label>Does it happen again?</label><div class="again">{tick(f + "_always", "It happens every time")}<span>every time</span>{tick(f + "_sometimes", "It happens sometimes")}<span>sometimes</span>{tick(f + "_once", "It happened once")}<span>only once</span></div>
<label>Your Mac, and its macOS <small>Apple menu, About This Mac</small></label>{box(f + "_mac", "Your Mac and its macOS", 10, False)}
<label>Your music program <small>or: on its own</small></label>{box(f + "_program", "Your music program", 10, False)}
<div class="help crash"><b>It closed by itself?</b>{inline("Open the app `Console`. Click `Crash Reports`. Choose the newest one with NeoBeat’s name or your music program’s, click `Share`, and send it along.")}</div></div></div>'''
def sheet(p):
    def table(name, rows): return f'<h2>{name}</h2><table>' + ''.join(f'<tr><td><b>{inline(a)}</b></td><td>{inline(b)}</td></tr>' for a, b in rows) + '</table>'
    return f'<div class="two"><div>{table("With the mouse", p["mouse"])}</div><div>{table("With the keys", p["keys"])}<div style="height:4mm"></div>{table("Words", p["words"])}</div></div>'

def page(p, k):
    kind = p.get('kind', 'steps')
    if kind == 'cover': return f'<section class="page cover" id="{p["id"]}"><div class="in"><h1>{inline(p["title"])}</h1>' + ''.join(f'<p>{inline(t)}</p>' for t in p['text']) + f'<a class="go" href="#pages">{p["go"]}</a><p class="version">NeoBeat {VERSION} for the Mac</p></div>{picture(p["picture"], "cover")}</section>'
    if kind in ('steps', 'look'):
        side = DRAWN[p['draw']] if 'draw' in p else pictures(p); body = f'<div class="work">{steps(p, kind == "steps")}<div>{side}' + (f'<div class="under">{inline(p["under"])}</div>' if p.get('under') else '') + '</div></div>'
    else: body = {'list': listed, 'columns': columns, 'rounds': rounds, 'report': report, 'sheet': sheet}[kind](p)
    return f'<section class="page" id="{p["id"]}">{top(p)}<h1>{inline(p["title"])}</h1>' + (f'<p class="lead">{inline(p["lead"])}</p>' if p.get('lead') else '') + f'<div class="body">{body}</div>{foot(p)}{base(p, k)}</section>'

NUM = {p['id']: i for i, p in enumerate(PAGES, 1)}; BY = {p['id']: p for p in PAGES}
def rows(ids): return ''.join(f'<a href="#{i}"><u>{NUM[i]}</u><span>{inline(BY[i]["title"])}</span><i>{BY[i].get("time", "").replace("minutes", "min").replace("minute", "min")}</i></a>' for i in ids)
def listed(p):
    half = (len(MORE) + 1) // 2
    return f'<div class="map"><div><div class="first"><h2>Start here, in this order</h2>{rows(FIRST)}</div><div class="last"><h2>To test, and to keep</h2>{rows(TEST + KEEP)}</div></div><div><h2>Then whatever you like</h2>{rows(MORE[:half])}</div><div><h2>&nbsp;</h2>{rows(MORE[half:])}</div></div>'

# ------------------------------------------------------------------ the file
PROBE = '''<script>addEventListener("load", () => document.fonts.ready.then(() => {
  const mm = document.querySelector(".page").getBoundingClientRect().width / 320, out = { fields: [], tight: [] };
  document.querySelectorAll(".page").forEach((pg, i) => {
    const o = pg.getBoundingClientRect(), at = r => [(r.left - o.left) / mm, (r.top - o.top) / mm, r.width / mm, r.height / mm];
    pg.querySelectorAll("[data-field]").forEach(f => out.fields.push({ page: i, name: f.dataset.field, kind: f.dataset.kind, say: f.dataset.say, box: at(f.getBoundingClientRect()) }));
    const foot = pg.querySelector(".foot") || pg.querySelector(".base"), body = pg.querySelector(".body");
    if (foot && body) { let low = 0; body.querySelectorAll("*").forEach(e => low = Math.max(low, e.getBoundingClientRect().bottom)); const room = (foot.getBoundingClientRect().top - low) / mm; out.tight.push([pg.id, Math.round(room * 10) / 10]); }
    pg.querySelectorAll("*").forEach(e => { const r = e.getBoundingClientRect(); if (!pg.classList.contains("cover") && r.right > o.right - 8 * mm) out.tight.push([pg.id + " " + e.className + " runs out of the page", -99]); });
  });
  const pre = document.createElement("pre"); pre.id = "probe"; pre.textContent = JSON.stringify(out); document.body.appendChild(pre);
}));</script>'''

def chrome(*args):
    exe = next(e for e in ('google-chrome', 'google-chrome-stable', 'chromium', 'chromium-browser') if subprocess.run(['which', e], capture_output=True).returncode == 0)
    return subprocess.run([exe, '--headless=new', '--no-sandbox', '--disable-gpu', '--allow-file-access-from-files', '--virtual-time-budget=20000', *args], capture_output=True, text=True, timeout=300)

def finish(raw, fields):
    """the boxes to tick and to type in, the list of pages in the sidebar, and what the file is called"""
    import pikepdf
    from pikepdf import Name, Dictionary, Array, String
    pdf = pikepdf.open(raw); mm = 72 / 25.4; all_fields = []
    helv = pdf.make_indirect(Dictionary(Type=Name.Font, Subtype=Name.Type1, BaseFont=Name.Helvetica, Encoding=Name.WinAnsiEncoding)); zadb = pdf.make_indirect(Dictionary(Type=Name.Font, Subtype=Name.Type1, BaseFont=Name.ZapfDingbats))
    for f in fields:
        pg = pdf.pages[f['page']]; x, y, w, h = f['box']
        if f['kind'] != 'tick': x, y, w, h = x + 1.4, y + 0.8, w - 2.8, h - 1.6          # (what is typed keeps clear of the box's line)
        high = float(pg.mediabox[3]); r = [x * mm, high - (y + h) * mm, (x + w) * mm, high - y * mm]; bw, bh = r[2] - r[0], r[3] - r[1]
        d = Dictionary(Type=Name.Annot, Subtype=Name.Widget, Rect=Array([round(v, 2) for v in r]), T=String(f['name']), TU=String(f['say']), F=4, P=pg.obj)
        if f['kind'] == 'tick':
            def form(ops): s = pdf.make_stream(ops.encode()); s.Type = Name.XObject; s.Subtype = Name.Form; s.BBox = Array([0, 0, round(bw, 2), round(bh, 2)]); s.Resources = Dictionary(); return s
            yes = form(f'q 0.118 0.42 0.302 RG {bw * 0.15:.2f} w 1 J 1 j {bw * 0.2:.2f} {bh * 0.5:.2f} m {bw * 0.42:.2f} {bh * 0.26:.2f} l {bw * 0.82:.2f} {bh * 0.78:.2f} l S Q')
            d.FT = Name.Btn; d.V = Name.Off; d.AS = Name.Off; d.AP = Dictionary(N=Dictionary(Yes=yes, Off=form(''))); d.MK = Dictionary(CA=String('4')); d.DA = String('/ZaDb 0 Tf 0.118 0.42 0.302 rg')
        else:
            d.FT = Name.Tx; d.DA = String('/Helv 13 Tf 0.09 0.13 0.11 rg'); d.V = String(''); d.Ff = 4096 if f['kind'] == 'text' else 0; d.MK = Dictionary()
        d = pdf.make_indirect(d); all_fields.append(d)
        if '/Annots' not in pg: pg.Annots = Array([])
        pg.Annots.append(d)
    pdf.Root.AcroForm = pdf.make_indirect(Dictionary(Fields=Array(all_fields), DR=Dictionary(Font=Dictionary(Helv=helv, ZaDb=zadb)), DA=String('/Helv 13 Tf 0 g')))
    with pdf.open_outline() as o:
        o.root.clear(); part = None
        for i, p in enumerate(PAGES):
            if p.get('part') in (None, 'The list of pages'): o.root.append(pikepdf.OutlineItem(plain(p['title']), i)); continue
            if part is None or part.title != p['part']: part = pikepdf.OutlineItem(p['part'], i); part.is_closed = False; o.root.append(part)
            part.children.append(pikepdf.OutlineItem(plain(p['title']), i))
    pdf.Root.ViewerPreferences = Dictionary(FitWindow=True, DisplayDocTitle=True); pdf.Root.PageLayout = Name.SinglePage; pdf.Root.PageMode = Name.UseNone
    pdf.Root.OpenAction = Array([pdf.pages[0].obj, Name.Fit])
    with pdf.open_metadata() as m: m['dc:title'] = f'NeoBeat {VERSION}: the manual'; m['dc:language'] = ['en']
    for k in list(pdf.docinfo.keys()): del pdf.docinfo[k]
    pdf.docinfo['/Title'] = f'NeoBeat {VERSION}: the manual'
    os.makedirs(os.path.dirname(OUT), exist_ok=True); pdf.save(OUT, compress_streams=True, object_stream_mode=pikepdf.ObjectStreamMode.generate, linearize=True)

def main():
    # the installer's last page sends the reader on by name
    after = plain(BY[FIRST[FIRST.index('install') + 1]]['title']); assert f'<b>{after}</b>' in open(os.path.join(ROOT, 'tools', 'mac', 'pages', 'done.html'), encoding='utf-8').read(), 'the installer names another page than ' + after
    os.makedirs(TMP, exist_ok=True); page_html = os.path.join(TMP, 'manual.html'); raw = os.path.join(TMP, 'raw.pdf')
    doc = lambda probe: f'<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><title>NeoBeat {VERSION}: the manual</title><link rel="stylesheet" href="file://{HERE}/look.css">{probe}</head><body>' + ''.join(page(p, i) for i, p in enumerate(PAGES, 1)) + '</body></html>'
    open(page_html, 'w', encoding='utf-8').write(doc(PROBE)); seen = chrome('--window-size=1600,1000', '--dump-dom', 'file://' + page_html).stdout
    probe = json.loads(html.unescape(re.search(r'<pre id="probe">(.*?)</pre>', seen, re.S).group(1)))
    bad = [t for t in probe['tight'] if t[1] < 1.5]
    for t in bad: print('  too full:', t[0], t[1], 'mm')
    open(page_html, 'w', encoding='utf-8').write(doc('')); chrome('--no-pdf-header-footer', '--print-to-pdf=' + raw, 'file://' + page_html)
    finish(raw, probe['fields'])
    print(f'{len(PAGES)} pages, {len(probe["fields"])} boxes, {os.path.getsize(OUT) / 1e6:.1f} MB -> {OUT}'); return 1 if bad else 0

if __name__ == '__main__': sys.exit(main())
