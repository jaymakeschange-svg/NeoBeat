# The board's artwork: R silver (bare metal), G copper under the mask, B printing, A gold. And the glass's frosting.
import cairocffi as cairo, numpy as np, math, random, json
from PIL import Image, ImageFilter
from lay import *

S = 3
def surf():
    s = cairo.ImageSurface(cairo.FORMAT_A8, W * S, H * S)
    c = cairo.Context(s); c.scale(S, S); c.set_line_cap(cairo.LINE_CAP_ROUND); c.set_line_join(cairo.LINE_JOIN_ROUND)
    c.set_antialias(cairo.ANTIALIAS_BEST)
    return s, c
def arr(s):
    s.flush()
    return np.frombuffer(s.get_data(), np.uint8).reshape(H * S, s.get_stride())[:, :W * S].copy()

sM, M = surf(); sC, C = surf(); sK, K = surf(); sG, G = surf()

def line(c, pts, w, a=1.0):
    c.set_source_rgba(1, 1, 1, a); c.set_line_width(w); c.new_path(); c.move_to(*pts[0])
    for p in pts[1:]: c.line_to(*p)
    c.stroke()
def dot(c, x, y, r, a=1.0): c.set_source_rgba(1, 1, 1, a); c.new_path(); c.arc(x, y, r, 0, 7); c.fill()
def via(x, y, r=1.7):
    dot(M, x, y, r); M.set_operator(cairo.OPERATOR_CLEAR); M.new_path(); M.arc(x, y, r * .5, 0, 7); M.fill(); M.set_operator(cairo.OPERATOR_OVER)
def rect(c, x, y, w, h, a=1.0): c.set_source_rgba(1, 1, 1, a); c.new_path(); c.rectangle(x, y, w, h); c.fill()
def text(s, x, y, size, a=.9, anchor=0, rot=0, face="FunnelSansBoard", track=.6):
    K.save(); K.new_path(); K.select_font_face(face); K.set_font_size(size); K.translate(x, y); K.rotate(rot)
    w = sum(K.text_extents(ch)[4] + track for ch in s) - track; cx = -w * anchor
    K.set_source_rgba(1, 1, 1, a)
    for ch in s: K.move_to(cx, 0); K.show_text(ch); cx += K.text_extents(ch)[4] + track
    K.restore(); K.new_path()
def bend(pts, r, n=14):
    """A line through corner points, every corner rounded with radius r."""
    out = [pts[0]]
    for a, b, c in zip(pts, pts[1:], pts[2:]):
        ua = math.hypot(a[0] - b[0], a[1] - b[1]); uc = math.hypot(c[0] - b[0], c[1] - b[1]); q = min(r, ua * .49, uc * .49)
        p0 = (b[0] + (a[0] - b[0]) / ua * q, b[1] + (a[1] - b[1]) / ua * q); p1 = (b[0] + (c[0] - b[0]) / uc * q, b[1] + (c[1] - b[1]) / uc * q)
        for k in range(n + 1):
            t = k / n; out.append(tuple((1 - t) ** 2 * p0[j] + 2 * t * (1 - t) * b[j] + t * t * p1[j] for j in (0, 1)))
    return out + [pts[-1]]

# ---- the sixteen lanes: from each light, through its chip, sweeping into the main chip
for i in range(16):
    line(M, lane_path(i), 1.55)
    y = lane_y(i)
    line(C, [(LED_X, y), (1098, y)], 1.5, 1)                       # and across the grid, under the mask: the lane itself
    for b in range(8): via(426 + 84 * b, y, 2.0 if b % 4 == 0 else 1.5)
    dot(M, 1098, y, 1.2)
    rect(M, LED_X - 5, y - 3.4, 3, 6.8); rect(M, LED_X + 2, y - 3.4, 3, 6.8)
# ---- the pair: main chip > chain > master
for o in (-1, 1):
    for p in pair_path(o): line(M, p, 2.0)
for name, x in CHAIN:
    text(name, x, CHAIN_Y + 26, 4.7, .85, .5)
    for k in range(5):
        for sx, sy, w, h in ((-19, -8 + 4 * k - .9, 6, 1.8), (13, -8 + 4 * k - .9, 6, 1.8)): rect(M, x + sx, CHAIN_Y + sy, w, h)
        for sy in (-19, 13): rect(M, x - 8 + 4 * k - .9, CHAIN_Y + sy, 1.8, 6)
M.set_source_rgba(1, 1, 1, 1); M.set_line_width(3); M.new_path(); M.arc(PLAY[0], PLAY[1], PLAY[2] + 1, 0, 7); M.stroke()
# ---- the main chip's pads, and the quiet buses to it
x0, y0, x1, y1 = CHIP
def pad(k): return 5.25 + k * 4.71
for k in range(20):
    p, q = x0 + pad(k), y0 + pad(k)
    rect(M, p - .95, y1 - 1, 1.9, 8.5); rect(M, p - .95, y0 - 7.5, 1.9, 8.5)
    rect(M, x0 - 7.5, q - .95, 8.5, 1.9); rect(M, x1 - 1, q - .95, 8.5, 1.9)
for k in range(6):                                                    # left, up: the layers' bus
    q = y0 + pad(3 + k); xx = 68 + 4 * (5 - k)
    line(M, bend([(x0 - 6, q), (xx, q), (xx, 118 - 3 * k)], 10 + 2 * k), .95)
    via(xx, 118 - 3 * k, 1.6)
for k in range(8):                                                    # left, down: to the levers and the keys
    q = y0 + pad(17 - k); xx = 66 + 4 * (7 - k)
    line(M, bend([(x0 - 6, q), (xx, q), (xx, 728)], 10 + 2 * k), .95); via(xx, 728, 1.6)
# ---- small parts (their pads; the parts themselves are in the scene)
SMALL = []
def small(x, y, vert=False, kind=0):
    SMALL.append((x, y, vert, kind)); a, b = (3.0, 0) if not vert else (0, 3.0)
    for s in (-1, 1): rect(M, x + a * s - (1.7 if not vert else 1.8), y + b * s - (1.8 if not vert else 1.7), 3.4 if not vert else 3.6, 3.6 if not vert else 3.4)
for k in range(3): small(236, 280 + 11 * k, False, k % 2)
for k in range(3): small(236, 340 + 11 * k, False, (k + 1) % 2)
for j in range(6): small(846.5 + 57 * j, CHAIN_Y - 11, True, 0); small(846.5 + 57 * j, CHAIN_Y + 11, True, 1)
# ---- the right side, behind the frosting: one chip, and every knob wired down to it
RIGHT = [] if ROOM else [(1240, 662, 64)]
for (cx, cy, s) in RIGHT:
    n = int(s / 5)
    for k in range(n):
        p = -s / 2 + (k + .5) * s / n
        for a in (-1, 1): rect(M, cx + p - 1, cy + a * (s / 2 + 3) - 3.5, 2, 7); rect(M, cx + a * (s / 2 + 3) - 3.5, cy + p - 1, 7, 2)
# every knob is wired round the outside of the panel, in the free strip under its cap: nothing runs behind the lettering
LW, RW = 0, 0
for y, xs in () if ROOM else ((318, (1144, 1208, 1272, 1336)), (446, (1144, 1208, 1272, 1336)), (574, (1138, 1189, 1240, 1291, 1342))):
    left = [x for x in xs if x <= 1240]; right = [x for x in xs if x > 1240]
    for k, x in enumerate(reversed(left)):              # the farthest runs lowest
        m = 1105.2 + 1.95 * LW; yy = y + 30.5 - 3 * k; line(M, bend([(x, y + 14), (x, yy), (m, yy), (m, 648 + 5.02 * (6 - LW)), (1204, 648 + 5.02 * (6 - LW))], 5), .8, .95); LW += 1
    for k, x in enumerate(right):
        m = 1376.4 - 1.95 * RW; yy = y + 30.5 - 3 * k; line(M, bend([(x, y + 14), (x, yy), (m, yy), (m, 648 + 5.02 * (5 - RW)), (1276, 648 + 5.02 * (5 - RW))], 5), .8, .95); RW += 1
# ---- the buses under the mask: bundles of parallel lines with 45 degree corners, a shade lighter than the board
def bundle(corners, n, pitch=4.6, w=1.35, a_=1.0, ends=True):
    """n parallel lines along a path of corners; each line keeps its place in the bundle round every corner."""
    for k in range(n):
        o = (k - (n - 1) / 2) * pitch; q = []
        for i, p in enumerate(corners):
            def nrm(u, v): L = math.hypot(v[0] - u[0], v[1] - u[1]); return ((v[1] - u[1]) / L, -(v[0] - u[0]) / L)
            if i == 0: m = nrm(corners[0], corners[1]); s = 1
            elif i == len(corners) - 1: m = nrm(corners[-2], corners[-1]); s = 1
            else:
                n1, n2 = nrm(corners[i - 1], p), nrm(p, corners[i + 1]); mx, my = n1[0] + n2[0], n1[1] + n2[1]; L = math.hypot(mx, my); m = (mx / L, my / L); s = 1 / max(.3, m[0] * n1[0] + m[1] * n1[1])
            q.append((p[0] + m[0] * o * s, p[1] + m[1] * o * s))
        line(C, bend(q, 3, 5), w, a_)
        if ends:
            for e in (q[0], q[-1]): dot(C, e[0], e[1], 1.9, a_)
bundle([(96, 100), (120, 76), (560, 76), (572, 64), (742, 64)], 7)                       # the header
bundle([(150, 250), (150, 214), (196, 168), (196, 108)], 9)                               # up from the main chip
if ROOM:
    bundle([(1122, 726), (1240, 726), (1262, 704), (1358, 704)], 6)
else:
    bundle([(250, 352), (276, 362), (1080, 362), (1092, 350)], 5)                         # between the display and the lanes
    bundle([(1222, 706), (1222, 730), (1120, 730)], 4)
    bundle([(1258, 706), (1258, 730), (1360, 730)], 4)
# ---- the board's edge: stitching, corner marks, print
bx0, by0, bx1, by1, _ = BOARD
for x in range(int(bx0) + 22, int(bx1) - 14, 13): via(x, by1 - 4, 1.3)
# ---- the lower board: under every key a small gold contact, in two halves
def contact(cx, cy, r):
    dot(G, cx, cy, r); G.set_source_rgba(1, 1, 1, 1); G.set_line_width(.8); G.new_path(); G.arc(cx, cy, r + 2.8, 0, 7); G.stroke()
for n, black, a, b in keys():
    c = (a + b) / 2
    if not black: contact(c, 828, 3.6); line(M, [(c, 821), (c, 753)], .8, .85); line(C, [(c, 835), (c, 846)], 1.5)
    else: dot(M, c, 798, 2.2)
for x in LEVER_X:
    for y in (760, 822): dot(M, x, y, 4.2)
    for k in range(5): rect(K, x + 8, 767 + 12 * k - .35, 4 if k % 2 == 0 else 2.6, .7, .55)

import cv2
m, cu, g_ = arr(sM), arr(sC), arr(sG)
solid_ = np.maximum(np.maximum(m, cu), g_)
clear_ = cv2.GaussianBlur(cv2.dilate(solid_, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (13, 13))), (3, 3), 0)          # a gap of 2 px round everything
pour = np.full_like(m, 0); q = cairo.ImageSurface(cairo.FORMAT_A8, W * S, H * S); qc = cairo.Context(q); qc.scale(S, S); qc.set_source_rgba(1, 1, 1, 1)
for B in (BOARD, KEYBOARD):
    qc.new_path()
    for p in rr(B[0] + 9, B[1] + 9, B[2] - 9, B[3] - 9, 8): qc.line_to(*p)
    qc.close_path(); qc.fill()
pour = arr(q)
cu = np.maximum(cu, cv2.multiply(pour, 255 - clear_, scale=1 / 255.0 * .62))
# the same four, as plain pictures: a picture with alpha would be premultiplied on its way into the renderer
Image.fromarray(np.dstack([m, cu, arr(sK)]), 'RGB').save('board_rgb.png', compress_level=1)
Image.fromarray(arr(sG), 'L').save('board_gold.png', compress_level=1)

# ---- the frosting: 0 clear, 255 frosted; soft at its edges, as if sprayed
Image.fromarray(np.zeros((H // 4, W // 4), np.uint8), 'L').save('frost_none.png')
f = cairo.ImageSurface(cairo.FORMAT_A8, W * 2, H * 2); c = cairo.Context(f); c.scale(2, 2); c.set_source_rgba(1, 1, 1, 1); c.paint(); c.set_operator(cairo.OPERATOR_CLEAR); c.new_path()
for p in rr(SCREEN[0], SCREEN[1], SCREEN[2], SCREEN[3], SCREEN[4]): c.line_to(*p)
c.close_path(); c.fill(); f.flush()
Image.fromarray(np.frombuffer(f.get_data(), np.uint8).reshape(H * 2, f.get_stride())[:, :W * 2].copy(), 'L').filter(ImageFilter.GaussianBlur(.8)).save('frost_all.png')
json.dump({"small": SMALL, "right": RIGHT}, open('parts.json', 'w'))

a = np.dstack([m, cu, arr(sK), g_])[::2, ::2].astype(np.float32) / 255
o = np.zeros(a.shape[:2] + (3,), np.float32) + np.array([10, 34, 22.], np.float32)
o += a[..., 1:2] * np.array([14, 26, 20.], np.float32)
for ch, col in ((0, [222, 176, 96]), (2, [190, 200, 190]), (3, [222, 176, 96])): o = o * (1 - a[..., ch:ch + 1]) + a[..., ch:ch + 1] * np.array(col, np.float32)
Image.fromarray(o.clip(0, 255).astype('uint8')).save('board_prev.png')
print('ok')
