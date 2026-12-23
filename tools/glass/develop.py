# The renders of the glass box, turned into the pictures the plugin holds (Resources/glass).
#   python develop.py <out>/drums <out>/room <out>/full <where the pictures go>
# Each box is there four ways: night and day, clear and frosted. Beside them: how many panes of plastic the light has crossed
# (that is what a colour of glass is laid over the picture by), the small things of glass - a knob's cap, a layer's plate, the
# levers' beads - as what they add and what they let through, and the lights, each as what it adds to the unlit box.
import sys, os, cv2, numpy as np
from look import load, dev
A, B, OLD, OUT = sys.argv[1:5]; os.makedirs(OUT, exist_ok=True); W, H = 1440, 900
EV = dict(night_clear=0.0, night_frost=0.0, day_clear=0.0, day_frost=0.2)
KEY = dict(night_clear='nc', night_frost='nf', day_clear='dc', day_frost='df')
total = 0
def put(name, a, q=None):
    global total
    p = os.path.join(OUT, name); a = (np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)
    cv2.imwrite(p, a, [cv2.IMWRITE_JPEG_QUALITY, q, cv2.IMWRITE_JPEG_OPTIMIZE, 1] if q else [cv2.IMWRITE_PNG_COMPRESSION, 9]); total += os.path.getsize(p); print('%-18s %-16s %4d kB' % (name, a.shape, os.path.getsize(p) // 1024))
def panes(path):
    n = np.log(np.clip(load(path).mean(-1), 3e-3, 1)) / np.log(.8); n[n < .35] = 0; return np.minimum(n, 9) / 9

for box, d in (('drums', A), ('room', B)):
    for look, k in KEY.items():
        f = os.path.join(d, look + '.exr')
        if os.path.exists(f): put('%s_%s.jpg' % (box, k), dev(load(f), EV[look]), 88)
    f = os.path.join(d, 'count.exr')
    if os.path.exists(f): put(box + '_panes.jpg', panes(f), 92)

# what a thing adds and what it lets through, from its picture and the empty glass's over a dark card and a light one
sp = os.path.join(A, '..', 'sp')
def solve(thing, empty, look):
    k = [dev(load(os.path.join(sp, '%s_%s_%d.exr' % (thing, look, j))), EV[look]) for j in (0, 1)]; n = [dev(load(os.path.join(sp, '%s_%s_%d.exr' % (empty, look, j))), EV[look]) for j in (0, 1)]
    t = np.clip((k[1] - k[0]) / np.maximum(n[1] - n[0], .02), 0, 1); s = np.clip(k[0] - t * n[0], 0, 1); return s, t
def tidy(s, t, m):
    # nothing added and all let through at the very edge, so that a thing never shows the square it was cut from
    h, w = s.shape[:2]; x = np.clip(np.minimum(np.arange(w), np.arange(w)[::-1]) / m, 0, 1); y = np.clip(np.minimum(np.arange(h), np.arange(h)[::-1]) / m, 0, 1); f = (x[None, :] * y[:, None])[..., None].astype(np.float32); return s * f, 1 - (1 - t) * f
def crop(path, x0, y0, x1, y1, w, h):
    a = panes(path); k = a.shape[1] / W; M = np.float32([[(x1 - x0) * k / w, 0, x0 * k], [0, (y1 - y0) * k / h, y0 * k]]); return cv2.warpAffine(a.astype(np.float32), M, (w, h), flags=cv2.INTER_LINEAR | cv2.WARP_INVERSE_MAP)
def three(s, t, all_, under): return np.concatenate([s, t, np.dstack([under * 0, under, all_])], 1)          # blue, green, red: the panes are read from red and green
have = os.path.exists(os.path.join(sp, 'bare_day_frost_1.exr'))
if have:
    # (the cap was rendered at 1240, 446, where no knob stands; the panes are counted at the one below it, which stands at 1240, 574)
    cx, cy = 1240 + (1240 - 720) * .0078, 574 + (574 - 450) * .0078; full, plain = os.path.join(OLD, 'count.exr'), os.path.join(A, 'count.exr')
    ka, ku = crop(full, cx - 36, cy - 36, cx + 36, cy + 36, 216, 216), crop(plain, cx - 36, cy - 36, cx + 36, cy + 36, 216, 216)
    yy, xx = np.mgrid[0:216, 0:216] + .5; near = np.hypot(xx - 108, yy - 108) < 74; ka = np.where(near, ka, ku)          # not its neighbours
    pl = os.path.join(OLD, 'count_plates.exr'); sa, su = crop(pl, 60, 88, 250, 168, 285, 120), crop(plain, 60, 88, 250, 168, 285, 120)
    for look, k in KEY.items():
        s, t = tidy(*solve('knob', 'none', look), 18); put('knob_%s.png' % k, three(s, t, ka, ku))
        s, t = tidy(*solve('slab', 'bare', look), 6); put('slab_%s.png' % k, three(s, t, sa, su))

# the levers' beads: round cuts of the picture, each a little darker or lighter where it stands
for look, k in KEY.items():
    a = dev(load(os.path.join(OLD, look + '_beads.exr')), EV[look]); q = a.shape[1] / 300.0; row = []; under = []
    for i in range(8):
        cx, cy = 65.9 + 37.114 * i + 10, 782.1 + 10; M = np.float32([[24 * q / 48, 0, (cx - 12 - 56) * q], [0, 24 * q / 48, (cy - 12 - 768) * q]]); row.append(cv2.warpAffine(a.astype(np.float32), M, (48, 48), flags=cv2.INTER_LINEAR | cv2.WARP_INVERSE_MAP))
        under.append(crop(os.path.join(A, 'count.exr') if os.path.exists(os.path.join(A, 'count.exr')) else os.path.join(OLD, 'count.exr'), cx - 12, cy - 12, cx + 12, cy + 12, 48, 48))
    yy, xx = np.mgrid[0:48, 0:48] + .5; m = np.clip((9.6 * 2 - np.hypot(xx - 24, yy - 24)) + .5, 0, 1)[..., None].astype(np.float32); m = np.concatenate([m] * 8, 1); s = np.concatenate(row, 1) * m; u = np.concatenate(under, 1); put('beads_%s.png' % k, three(s, np.repeat(1 - m, 3, 2), u, u))

# the lights: what each lamp adds to the unlit night
base = load(os.path.join(OLD, 'night_clear.exr')); q = base.shape[1] / W
def adds(light, x0, y0, x1, y1): b = cv2.resize(base[max(0, int(round(y0 * q))):int(round(y1 * q)), max(0, int(round(x0 * q))):int(round(x1 * q))], (light.shape[1], light.shape[0]), interpolation=cv2.INTER_AREA); return np.clip(dev(b + light) - dev(b), 0, 1)
def fade(a, m): h, w = a.shape[:2]; x = np.minimum(1, np.minimum(np.arange(w), np.arange(w)[::-1]) / m); y = np.minimum(1, np.minimum(np.arange(h), np.arange(h)[::-1]) / m); return a * (x[None, :, None] * y[:, None, None]).astype(np.float32)
put('lit_rim.jpg', cv2.resize(adds(load(os.path.join(OLD, 'rim.exr')), 0, 0, W, H).astype(np.float32), (960, 600), interpolation=cv2.INTER_AREA), 84)
put('lit_play.jpg', fade(adds(load(os.path.join(OLD, 'play.exr')), 1290, 10, 1386, 108), 6), 88)
r = adds(load(os.path.join(OLD, 'platerim.exr')), 44, 80, 260, 404); put('lit_slab.jpg', fade(r[12:12 + 120, 24:24 + 285], 3), 88)
put('lit_keys.jpg', adds(load(os.path.join(OLD, 'keyrim.exr')), 364, 746, 1388, 852), 84)
sheet = np.zeros((1440, 840, 3), np.float32)
for i in range(16):
    a = cv2.resize(load(os.path.join(OLD, 'led%02d.exr' % i)), (420, 180), interpolation=cv2.INTER_AREA); y = 389 + 22 * i; sheet[(i // 2) * 180:(i // 2) * 180 + 180, (i % 2) * 420:(i % 2) * 420 + 420] = fade(adds(a, 74, y - 90, 494, y + 90), 24)
put('lit_lanes.jpg', sheet, 84)
print('all of it: %d kB' % (total // 1024))
