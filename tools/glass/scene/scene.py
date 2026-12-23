# The NeoBeat glass box as a 3D scene. Sizes are the window's pixels; 100 of them are one Blender unit.
# build() makes it once; shot() lights it one way and renders it.
import bpy, math, json, os, sys, time
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from lay import *

D, U, T, IOR = 2806.0, .01, 13.0, 1.49           # the eye's distance; the unit; the front's thickness
DEEP, BOARD_D, SCREEN_D = 128.0, 84.0, 30.0       # how far back: the box's back, the board, the display's face

def scale(d):                                     # how much bigger a thing must be, d behind the front, to be seen in its place
    e = d - T * (1 - 1 / IOR) if d >= T else d
    return (D + e) / D
def at(x, y, d=0, h=0):
    s = scale(d); return ((x - 720) * s * U, -(y - 450) * s * U, (h - d) * U)

# ---------------------------------------------------------------- shapes
def shape_rr(x0, y0, x1, y1, r, n=12):
    def f(a):
        q = max(.01, r - a); return rr(x0 + a, y0 + a, x1 - a, y1 - a, q, n)
    nor = [(math.cos(math.radians(a0 + 90 * k / n)), math.sin(math.radians(a0 + 90 * k / n))) for a0 in (-90, 0, 90, 180) for k in range(n + 1)]
    return f, nor
def shape_c(cx, cy, r, n=64):
    return (lambda a: circle(cx, cy, max(.001, r - a), n)), [(math.cos(2 * math.pi * k / n), math.sin(2 * math.pi * k / n)) for k in range(n)]
def circle(cx, cy, r, n): return [(cx + r * math.cos(2 * math.pi * k / n), cy + r * math.sin(2 * math.pi * k / n)) for k in range(n)]

def fillet(top, bottom, ft, fb, n=6):
    """The side of a slab, top to bottom: (inset, height, the way it faces: 0 the viewer, 90 sideways, 180 away)."""
    p = []
    if ft > 0: p += [(ft * (1 - math.sin(math.radians(90 * k / n))), top - ft * (1 - math.cos(math.radians(90 * k / n))), 90 * k / n) for k in range(n + 1)]
    else: p += [(0, top, 0), (0, top, 90)]
    if fb > 0: p += [(fb * (1 - math.cos(math.radians(90 * k / n))), bottom + fb * (1 - math.sin(math.radians(90 * k / n))), 90 + 90 * k / n) for k in range(n + 1)]
    else: p += [(0, bottom, 90), (0, bottom, 180)]
    return p

def add(name, verts, faces, mat, nors=None, uvs=None, col=None):
    me = bpy.data.meshes.new(name); me.from_pydata(verts, [], faces)
    if uvs:
        l = me.uv_layers.new(name="u"); l.data.foreach_set("uv", [c for f in faces for i in f for c in uvs[i]])
    me.update()
    if nors:
        me.polygons.foreach_set("use_smooth", [True] * len(faces)); me.normals_split_custom_set(nors)
    if mat: me.materials.append(mat)
    ob = bpy.data.objects.new(name, me); (col or bpy.context.scene.collection).objects.link(ob); return ob

def solid(name, shape, prof, mat, d=0, inward=False, uv=False, caps=(1, 1), col=None):
    """A slab with any outline, its side given by prof; d: the depth it is placed for. inward: a hollow, seen from inside."""
    f, nor = shape; s = scale(d); V, uvs, rings = [], [], []
    for a, z, ang in prof:
        rings.append(len(V))
        for x, y in f(a): V.append(((x - 720) * s * U, -(y - 450) * s * U, (z - d) * U)); uvs.append((x / W, 1 - y / H))
    n = len(nor); F, N = [], []
    def nrm(k, i):
        a = math.radians(prof[k][2]); return (math.sin(a) * nor[i][0], -math.sin(a) * nor[i][1], math.cos(a))
    if caps[0]: F.append([rings[0] + i for i in reversed(range(n))]); N += [(0, 0, 1)] * n
    for k in range(len(prof) - 1):
        if abs(prof[k][0] - prof[k + 1][0]) + abs(prof[k][1] - prof[k + 1][1]) < 1e-6: continue
        for i in range(n):
            j = (i + 1) % n
            F.append([rings[k] + i, rings[k] + j, rings[k + 1] + j, rings[k + 1] + i]); N += [nrm(k, i), nrm(k, j), nrm(k + 1, j), nrm(k + 1, i)]
    if caps[1]: F.append([rings[-1] + i for i in range(n)]); N += [(0, 0, -1)] * n
    if inward:
        F2, N2, p = [], [], 0
        for q in F: F2.append(q[::-1]); N2 += [tuple(-c for c in v) for v in N[p:p + len(q)][::-1]]; p += len(q)
        F, N = F2, N2
    return add(name, V, F, mat, N, uvs if uv else None, col)

def ring(name, cx, cy, r1, r0, z0, z1, mat, n=96, col=None):
    """A flat ring: r1 outside, r0 inside, from height z0 up to z1, its top edges a little rounded."""
    f = min(.6, (z1 - z0) / 2); prof = [(r1, z0), (r1, z1 - f), (r1 - f, z1), (r0 + f, z1), (r0, z1 - f), (r0, z0)]
    V = [at(cx + r * math.cos(2 * math.pi * k / n), cy + r * math.sin(2 * math.pi * k / n), 0, z) for r, z in prof for k in range(n)]
    F = [[q * n + k, q * n + (k + 1) % n, (q + 1) * n + (k + 1) % n, (q + 1) * n + k] for q in range(len(prof) - 1) for k in range(n)]
    o = add(name, V, F, mat, None, None, col); return o

def boxes(name, L, d, mat, col=None):
    """Many plain blocks in one: (x0, y0, x1, y1, bottom, top) above depth d."""
    V, F = [], []
    for x0, y0, x1, y1, a, b in L:
        o = len(V); V += [at(x, y, d, h) for h in (a, b) for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]
        F += [[o + q for q in f] for f in ((0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0))]
    return add(name, V, F, mat, None, None, col)

def words(s, x, y, size, d, h, mat, face="FunnelSansBoard", align='CENTER', rot=0, track=1.0, col=None):
    c = bpy.data.curves.new("t", 'FONT'); c.body = s; c.font = fonts[face]; c.size = size * U * scale(d); c.align_x = align; c.align_y = 'CENTER'; c.space_character = track
    o = bpy.data.objects.new("t", c); o.location = at(x, y, d, h); o.rotation_euler[2] = rot; c.materials.append(mat); (col or bpy.context.scene.collection).objects.link(o); return o

# ---------------------------------------------------------------- what things are made of
def material(name):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear(); return m, nt
def node(nt, kind, **kw):
    n = nt.nodes.new(kind)
    for k, v in kw.items():
        if k.startswith('i_'): n.inputs[k[2:].replace('_', ' ')].default_value = v
        else: setattr(n, k, v)
    return n
def out(nt, sock): o = nt.nodes.new('ShaderNodeOutputMaterial'); nt.links.new(sock, o.inputs[0])

def plain(name, base, rough=.5, metal=0, coat=0, coat_rough=.05, spec=.5):
    m, nt = material(name); p = node(nt, 'ShaderNodeBsdfPrincipled'); p.inputs['Base Color'].default_value = (*base, 1); p.inputs['Roughness'].default_value = rough; p.inputs['Metallic'].default_value = metal
    p.inputs['Coat Weight'].default_value = coat; p.inputs['Coat Roughness'].default_value = coat_rough; p.inputs['Specular IOR Level'].default_value = spec; out(nt, p.outputs[0]); return m

def glow(name, colour=(1, 1, 1)):
    m, nt = material(name); e = node(nt, 'ShaderNodeEmission'); e.inputs[0].default_value = (*colour, 1); e.inputs[1].default_value = 0; out(nt, e.outputs[0]); m['e'] = 1; glows[name] = e.inputs[1]; return m

def lens(name):
    m, nt = material(name); p = node(nt, 'ShaderNodeBsdfPrincipled'); p.inputs['Base Color'].default_value = (.13, .13, .155, 1); p.inputs['Roughness'].default_value = .16; e = node(nt, 'ShaderNodeEmission'); e.inputs[1].default_value = 0; glows[name] = e.inputs[1]
    a = node(nt, 'ShaderNodeAddShader'); nt.links.new(p.outputs[0], a.inputs[0]); nt.links.new(e.outputs[0], a.inputs[1]); out(nt, a.outputs[0]); return m

def dial(nt, name, v=0.0):
    """A number that shot() can turn: the same dial in every material that names it."""
    n = node(nt, 'ShaderNodeValue'); n.outputs[0].default_value = v; dials.setdefault(name, []).append(n.outputs[0]); return n.outputs[0]

def milky(nt, top, name):
    """Frosted plastic also scatters: some of it is simply a pale surface that the room lights."""
    df = node(nt, 'ShaderNodeBsdfDiffuse'); df.inputs[0].default_value = (.90, .90, .885, 1); tl = node(nt, 'ShaderNodeBsdfTranslucent'); tl.inputs[0].default_value = (.90, .90, .885, 1); hf = node(nt, 'ShaderNodeMixShader'); hf.inputs[0].default_value = .35; nt.links.new(df.outputs[0], hf.inputs[1]); nt.links.new(tl.outputs[0], hf.inputs[2])
    mx = node(nt, 'ShaderNodeMixShader'); nt.links.new(dial(nt, name), mx.inputs[0]); nt.links.new(top, mx.inputs[1]); nt.links.new(hf.outputs[0], mx.inputs[2]); return mx.outputs[0]

def acrylic(name, tint=(1, 1, 1), rough=0.0, frost=None, veil=0.0, deep=.62, lit=None, colour=(1, 1, 1), even=.3, cap=None):
    """Clear plastic. Light on its way to a lamp goes straight through, so the inside is lit without noise. cap: the dials for its frosting."""
    m, nt = material(name); L = nt.links
    g = node(nt, 'ShaderNodeBsdfGlass'); g.inputs['Color'].default_value = (*tint, 1); g.inputs['IOR'].default_value = IOR; g.inputs['Roughness'].default_value = rough
    top = g.outputs[0]
    if cap: L.new(dial(nt, cap + " rough"), g.inputs['Roughness']); top = milky(nt, top, cap + " veil")
    if frost:
        tc = node(nt, 'ShaderNodeUVMap'); tc.uv_map = "u"; im = node(nt, 'ShaderNodeTexImage'); im.image = frost; im.image.colorspace_settings.name = 'Non-Color'; im.extension = 'EXTEND'; L.new(tc.outputs[0], im.inputs[0])
        r = node(nt, 'ShaderNodeMath', operation='MULTIPLY'); r.inputs[1].default_value = deep; L.new(im.outputs[0], r.inputs[0]); L.new(r.outputs[0], g.inputs['Roughness'])
        if veil:
            df = node(nt, 'ShaderNodeBsdfDiffuse'); df.inputs[0].default_value = (.86, .85, .95, 1); v = node(nt, 'ShaderNodeMath', operation='MULTIPLY'); v.inputs[1].default_value = veil; L.new(im.outputs[0], v.inputs[0])
            mx = node(nt, 'ShaderNodeMixShader'); L.new(v.outputs[0], mx.inputs[0]); L.new(top, mx.inputs[1]); L.new(df.outputs[0], mx.inputs[2]); top = mx.outputs[0]
    if lit:      # brighter towards the upper left and the lower right
        em = node(nt, 'ShaderNodeEmission'); em.inputs[0].default_value = (*colour, 1); ge = node(nt, 'ShaderNodeNewGeometry'); sx = node(nt, 'ShaderNodeSeparateXYZ'); L.new(ge.outputs['Position'], sx.inputs[0])
        q = node(nt, 'ShaderNodeMath', operation='MULTIPLY_ADD'); L.new(sx.outputs[0], q.inputs[0]); q.inputs[1].default_value = -1 / 11.0; y = node(nt, 'ShaderNodeMath', operation='MULTIPLY'); L.new(sx.outputs[1], y.inputs[0]); y.inputs[1].default_value = 1 / 9.0; L.new(y.outputs[0], q.inputs[2])
        ab = node(nt, 'ShaderNodeMath', operation='ABSOLUTE'); L.new(q.outputs[0], ab.inputs[0]); r = node(nt, 'ShaderNodeMapRange', interpolation_type='SMOOTHSTEP'); L.new(ab.outputs[0], r.inputs[0]); r.inputs[1].default_value = .12; r.inputs[2].default_value = 1.12; r.inputs[3].default_value = even; r.inputs[4].default_value = 1
        nz = node(nt, 'ShaderNodeSeparateXYZ'); L.new(ge.outputs['Normal'], nz.inputs[0]); z = node(nt, 'ShaderNodeMath', operation='ABSOLUTE'); L.new(nz.outputs[2], z.inputs[0]); o1 = node(nt, 'ShaderNodeMath', operation='SUBTRACT'); o1.inputs[0].default_value = 1; L.new(z.outputs[0], o1.inputs[1])
        p1 = node(nt, 'ShaderNodeMath', operation='MULTIPLY'); L.new(z.outputs[0], p1.inputs[0]); L.new(o1.outputs[0], p1.inputs[1]); p2 = node(nt, 'ShaderNodeMath', operation='MULTIPLY'); L.new(p1.outputs[0], p2.inputs[0]); p2.inputs[1].default_value = 4; p3 = node(nt, 'ShaderNodeMath', operation='POWER'); L.new(p2.outputs[0], p3.inputs[0]); p3.inputs[1].default_value = 2.2
        p4 = node(nt, 'ShaderNodeMath', operation='MULTIPLY'); L.new(p3.outputs[0], p4.inputs[0]); L.new(r.outputs[0], p4.inputs[1])
        s = node(nt, 'ShaderNodeMath', operation='MULTIPLY'); L.new(p4.outputs[0], s.inputs[0]); s.inputs[1].default_value = 0; glows[lit] = s.inputs[1]; L.new(s.outputs[0], em.inputs[1]); ad = node(nt, 'ShaderNodeAddShader'); L.new(top, ad.inputs[0]); L.new(em.outputs[0], ad.inputs[1]); top = ad.outputs[0]
    lp = node(nt, 'ShaderNodeLightPath'); mxr = node(nt, 'ShaderNodeMath', operation='MAXIMUM'); L.new(lp.outputs['Is Shadow Ray'], mxr.inputs[0]); L.new(lp.outputs['Is Diffuse Ray'], mxr.inputs[1])
    tr = node(nt, 'ShaderNodeBsdfTransparent'); tr.inputs[0].default_value = (*[.5 + .5 * c for c in tint], 1); mx = node(nt, 'ShaderNodeMixShader'); L.new(mxr.outputs[0], mx.inputs[0]); L.new(top, mx.inputs[1]); L.new(tr.outputs[0], mx.inputs[2])
    out(nt, mx.outputs[0]); return m

def pane(name, k=.5, rough=0.0, frost=None, deep=.42, tint=(1, 1, 1)):
    """A flat face of clear plastic seen square on: it bends light like the rest, mirrors k of what it would, and may be frosted.
    The frosting only blurs. Left to itself it would also catch every lamp in the room and go grey."""
    m, nt = material(name); L = nt.links
    r = node(nt, 'ShaderNodeBsdfRefraction'); r.inputs['Color'].default_value = (*tint, 1); r.inputs['IOR'].default_value = IOR; r.inputs['Roughness'].default_value = rough
    if frost:
        tc = node(nt, 'ShaderNodeUVMap'); tc.uv_map = "u"; im = node(nt, 'ShaderNodeTexImage'); im.image = frost; im.image.colorspace_settings.name = 'Non-Color'; im.extension = 'EXTEND'; L.new(tc.outputs[0], im.inputs[0])
        q = node(nt, 'ShaderNodeMath', operation='MULTIPLY'); L.new(dial(nt, "front rough", deep), q.inputs[1]); L.new(im.outputs[0], q.inputs[0]); L.new(q.outputs[0], r.inputs['Roughness'])
    g = node(nt, 'ShaderNodeBsdfAnisotropic'); g.inputs['Roughness'].default_value = 0; f = node(nt, 'ShaderNodeFresnel'); f.inputs[0].default_value = IOR
    w = node(nt, 'ShaderNodeMath', operation='MULTIPLY'); w.inputs[1].default_value = k; L.new(f.outputs[0], w.inputs[0]); mx0 = node(nt, 'ShaderNodeMixShader'); L.new(w.outputs[0], mx0.inputs[0]); L.new(r.outputs[0], mx0.inputs[1]); L.new(g.outputs[0], mx0.inputs[2]); top = mx0.outputs[0]
    if frost:
        v = node(nt, 'ShaderNodeMath', operation='MULTIPLY'); L.new(dial(nt, "front veil"), v.inputs[1]); L.new(im.outputs[0], v.inputs[0])
        df = node(nt, 'ShaderNodeBsdfDiffuse'); df.inputs[0].default_value = (.90, .90, .885, 1); tl = node(nt, 'ShaderNodeBsdfTranslucent'); tl.inputs[0].default_value = (.90, .90, .885, 1); hf = node(nt, 'ShaderNodeMixShader'); hf.inputs[0].default_value = .35; L.new(df.outputs[0], hf.inputs[1]); L.new(tl.outputs[0], hf.inputs[2])
        mv = node(nt, 'ShaderNodeMixShader'); L.new(v.outputs[0], mv.inputs[0]); L.new(top, mv.inputs[1]); L.new(hf.outputs[0], mv.inputs[2]); top = mv.outputs[0]
    lp = node(nt, 'ShaderNodeLightPath'); mxr = node(nt, 'ShaderNodeMath', operation='MAXIMUM'); L.new(lp.outputs['Is Shadow Ray'], mxr.inputs[0]); L.new(lp.outputs['Is Diffuse Ray'], mxr.inputs[1])
    tr = node(nt, 'ShaderNodeBsdfTransparent'); tr.inputs[0].default_value = (1, 1, 1, 1); mx = node(nt, 'ShaderNodeMixShader'); L.new(mxr.outputs[0], mx.inputs[0]); L.new(top, mx.inputs[1]); L.new(tr.outputs[0], mx.inputs[2])
    out(nt, mx.outputs[0]); return m

def board_mat(img, gold):
    m, nt = material("board"); L = nt.links
    uv = node(nt, 'ShaderNodeUVMap'); uv.uv_map = "u"
    t = node(nt, 'ShaderNodeTexImage'); t.image = img; img.colorspace_settings.name = 'Non-Color'; t.interpolation = 'Cubic'; L.new(uv.outputs[0], t.inputs[0])
    t2 = node(nt, 'ShaderNodeTexImage'); t2.image = gold; gold.colorspace_settings.name = 'Non-Color'; t2.interpolation = 'Cubic'; L.new(uv.outputs[0], t2.inputs[0])
    sp = node(nt, 'ShaderNodeSeparateColor'); L.new(t.outputs[0], sp.inputs[0])
    # the mask: dark graphite, a little violet, with a satin coat; copper under it only lifts it a shade
    mc = node(nt, 'ShaderNodeMix', data_type='RGBA'); mc.inputs[6].default_value = (.0022, .0115, .0062, 1); mc.inputs[7].default_value = (.0065, .0370, .0190, 1); L.new(sp.outputs[1], mc.inputs[0])
    pc = node(nt, 'ShaderNodeMix', data_type='RGBA'); pc.inputs[7].default_value = (.55, .54, .62, 1); L.new(sp.outputs[2], pc.inputs[0]); L.new(mc.outputs[2], pc.inputs[6])
    mask = node(nt, 'ShaderNodeBsdfPrincipled'); L.new(pc.outputs[2], mask.inputs['Base Color']); mask.inputs['Roughness'].default_value = .40; mask.inputs['Specular IOR Level'].default_value = .13
    met = node(nt, 'ShaderNodeBsdfPrincipled'); met.inputs['Metallic'].default_value = 1; met.inputs['Roughness'].default_value = .27; met.inputs['Base Color'].default_value = (1.0, .70, .30, 1)
    gl = node(nt, 'ShaderNodeBsdfPrincipled'); gl.inputs['Metallic'].default_value = 1; gl.inputs['Roughness'].default_value = .25; gl.inputs['Base Color'].default_value = (1.0, .72, .33, 1)
    ht = node(nt, 'ShaderNodeMath', operation='MULTIPLY_ADD'); L.new(sp.outputs[1], ht.inputs[0]); ht.inputs[1].default_value = .5; ad = node(nt, 'ShaderNodeMath', operation='ADD'); L.new(sp.outputs[0], ad.inputs[0]); L.new(t2.outputs[0], ad.inputs[1]); L.new(ad.outputs[0], ht.inputs[2])
    bp = node(nt, 'ShaderNodeBump'); bp.inputs['Strength'].default_value = .55; bp.inputs['Distance'].default_value = .008; L.new(ht.outputs[0], bp.inputs['Height'])
    for p in (mask, met, gl): L.new(bp.outputs[0], p.inputs['Normal'])
    a = node(nt, 'ShaderNodeMixShader'); L.new(sp.outputs[0], a.inputs[0]); L.new(mask.outputs[0], a.inputs[1]); L.new(met.outputs[0], a.inputs[2])
    b = node(nt, 'ShaderNodeMixShader'); L.new(t2.outputs[0], b.inputs[0]); L.new(a.outputs[0], b.inputs[1]); L.new(gl.outputs[0], b.inputs[2]); out(nt, b.outputs[0]); return m

glows, lamps, fonts, groups, air, dials, paints = {}, {}, {}, {}, {}, {}, {}

def lamp(name, loc, look, size, watts, colour, cam=False, glossy=True, spec=True):
    l = bpy.data.lights.new(name, 'AREA'); l.shape = 'RECTANGLE'; l.size, l.size_y = size[0] * U, size[1] * U; l.color = colour; l.energy = 0
    o = bpy.data.objects.new(name, l); bpy.context.scene.collection.objects.link(o)
    from mathutils import Vector
    a, b = Vector([c * U for c in loc]), Vector([c * U for c in look]); o.location = a; o.rotation_euler = (b - a).to_track_quat('-Z', 'Y').to_euler()
    o.visible_camera = cam; o.visible_glossy = glossy; o.visible_transmission = False; lamps[name] = (l, watts); return o

def card(name, x0, y0, x1, y1, z, colour, img=None, rot=0):
    """A bright card that only reflections see."""
    m = glow(name, colour); V = [(x0 * U, y0 * U, 0), (x1 * U, y0 * U, 0), (x1 * U, y1 * U, 0), (x0 * U, y1 * U, 0)]
    me = bpy.data.meshes.new(name); me.from_pydata(V, [], [[0, 1, 2, 3]]); l = me.uv_layers.new(name="u"); l.data.foreach_set("uv", [0, 0, 1, 0, 1, 1, 0, 1]); me.materials.append(m)
    if img:
        nt = m.node_tree; em = [n for n in nt.nodes if n.type == 'EMISSION'][0]; uv = node(nt, 'ShaderNodeUVMap'); uv.uv_map = "u"; t = node(nt, 'ShaderNodeTexImage'); t.image = img; img.colorspace_settings.name = 'Non-Color'; nt.links.new(uv.outputs[0], t.inputs[0]);
        mul = node(nt, 'ShaderNodeMix', data_type='RGBA', blend_type='MULTIPLY'); mul.inputs[0].default_value = 1; mul.inputs[7].default_value = (*colour, 1); nt.links.new(t.outputs[0], mul.inputs[6]); nt.links.new(mul.outputs[2], em.inputs[0])
    o = bpy.data.objects.new(name, me); o.location = (0, 0, z * U); o.rotation_euler[2] = rot; bpy.context.scene.collection.objects.link(o)
    o.visible_camera = False; o.visible_diffuse = False; o.visible_shadow = False; return o

def group(name):
    c = bpy.data.collections.new(name); bpy.context.scene.collection.children.link(c); groups[name] = c; return c

# ---------------------------------------------------------------- the box
def build():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    for n in ("FunnelSansBoard", "FunnelDisplayBoard"): fonts[n] = bpy.data.fonts.load(os.path.join(HERE, 'fonts', n + '.ttf'))
    im = lambda f: bpy.data.images.load(os.path.join(HERE, f))
    parts = json.load(open(os.path.join(HERE, 'parts.json')))

    clear = acrylic("clear", (.988, .988, .988), cap="wall"); front_in = pane("front in", .03, frost=im('frost_none.png'), deep=.42); front_out = pane("front out", .085)
    key = acrylic("key", (.985, .985, .985)); smoke = acrylic("smoke", (.40, .40, .40), cap="black key"); rim = acrylic("rim", (.988, .988, .988), lit="rim", colour=(1, 1, 1), even=.05, cap="wall"); prim = acrylic("plate rim", (.985, .985, .985), lit="plate rim", even=.6)
    knob_glass = acrylic("knob glass", (.975, .975, .975), lit="knob rim", colour=(1, 1, 1), even=.75, cap="knob"); gun = plain("gun", (.10, .098, .115), .24, .95); pot = plain("pot", (.10, .10, .12), .35, 1); bead_g = acrylic("bead", (.985, .985, .985), lit="bead", even=1.0)
    kedge = acrylic("key edge", (.985, .985, .985), lit="key edge", colour=(1, 1, 1), even=.7, cap="key"); play_g = acrylic("play glass", (.985, .985, .985), lit="play edge", even=.7, cap="play"); under = pane("under", 0, rough=.30, tint=(.985, .985, .985)); plate_top = pane("plate top", .3)
    steel = plain("steel", (.80, .80, .84), .22, 1); chrome = plain("chrome", (.92, .92, .95), .09, 1); alu = plain("alu", (.86, .86, .90), .30, 1)
    epoxy = plain("epoxy", (.012, .0115, .0145), .46, 0, .15, .3); black = plain("black", (.004, .004, .005), .30, 0, .5, .1); etched = plain("etched", (.40, .39, .46), .7)
    tin = plain("tin", (.93, .84, .66), .28, 1); cer = plain("ceramic", (.42, .37, .36), .5); res = plain("resistor", (.010, .010, .012), .3, 0, .5, .1); whitep = plain("white", (.62, .62, .66), .5)
    fr4 = plain("fr4", (.030, .060, .030), .5)

    # the box itself, one piece: an outside, and a hollow
    x0, y0, x1, y1, r = BOX
    shp = shape_rr(x0, y0, x1, y1, r, 24); fl = fillet(0, -DEEP, 7, 7, 10)
    solid("outer rim", shp, fl[:11], rim, caps=(0, 0)); solid("outer", shp, fl[10:12], clear, caps=(0, 0)); solid("outer back", shp, fl[11:], rim, caps=(0, 0)); solid("outer foot", shp, fl[-1:], clear, caps=(0, 1))
    solid("outer front", shape_rr(x0, y0, x1, y1, r, 24), [(7, 0, 0)], front_out, caps=(1, 0))
    w = WALL
    # the hollow's front is the frosted face; its sides are clear
    f, nor = shape_rr(x0 + w, y0 + w, x1 - w, y1 - w, r - w, 24)
    solid("hollow front", (f, nor), [(0, -T, 0)], front_in, inward=True, uv=True, caps=(1, 0))
    solid("hollow", (f, nor), fillet(-T, -DEEP + 12, 0, 3, 5), clear, inward=True, caps=(0, 1))

    # the boards
    b = board_mat(im('board_rgb.png'), im('board_gold.png'))
    for nm, B in (("board", BOARD), ("keyboard", KEYBOARD)):
        shp = shape_rr(*B, 10); solid(nm, shp, [(0, 0, 0)], b, d=BOARD_D, uv=True, caps=(1, 0)); solid(nm + " side", shp, fillet(0, -4, 0, 0), fr4, d=BOARD_D, caps=(0, 1))

    # the main chip
    d = BOARD_D; cx0, cy0, cx1, cy1 = CHIP
    solid("chip", shape_rr(cx0, cy0, cx1, cy1, 3, 4), fillet(11, 1.5, 1.2, .8, 3), epoxy, d=d)
    pins = []
    for k in range(20):
        p, q = cx0 + 5.25 + k * 4.71, cy0 + 5.25 + k * 4.71
        for a, z in (((p - .8, cy1 - .5, p + .8, cy1 + 2.6), (4, 5)), ((p - .8, cy1 + 2, p + .8, cy1 + 2.8), (.6, 5)), ((p - .8, cy1 + 2.4, p + .8, cy1 + 6.4), (.2, 1.1)),
                     ((p - .8, cy0 - 2.6, p + .8, cy0 + .5), (4, 5)), ((p - .8, cy0 - 2.8, p + .8, cy0 - 2), (.6, 5)), ((p - .8, cy0 - 6.4, p + .8, cy0 - 2.4), (.2, 1.1)),
                     ((cx0 - 2.6, q - .8, cx0 + .5, q + .8), (4, 5)), ((cx0 - 2.8, q - .8, cx0 - 2, q + .8), (.6, 5)), ((cx0 - 6.4, q - .8, cx0 - 2.4, q + .8), (.2, 1.1)),
                     ((cx1 - .5, q - .8, cx1 + 2.6, q + .8), (4, 5)), ((cx1 + 2, q - .8, cx1 + 2.8, q + .8), (.6, 5)), ((cx1 + 2.4, q - .8, cx1 + 6.4, q + .8), (.2, 1.1))): pins.append((*a, *z))
    for nm, x in CHAIN:
        solid("c " + nm, shape_rr(x - 13, CHAIN_Y - 13, x + 13, CHAIN_Y + 13, 1.5, 3), fillet(7, 1, .8, .5, 3), epoxy, d=d)
        for k in range(5):
            p = -8 + 4 * k
            for a in ((x + p - .75, CHAIN_Y + 12.5, x + p + .75, CHAIN_Y + 18), (x + p - .75, CHAIN_Y - 18, x + p + .75, CHAIN_Y - 12.5), (x + 12.5, CHAIN_Y + p - .75, x + 18, CHAIN_Y + p + .75), (x - 18, CHAIN_Y + p - .75, x - 12.5, CHAIN_Y + p + .75)): pins.append((*a, .3, 1.6))
        solid("dot", shape_c(x - 9, CHAIN_Y - 9, 1.1, 16), fillet(7.06, 6.9, 0, 0), etched, d=d)
    for cx, cy, s in parts["right"]:
        solid("r", shape_rr(cx - s / 2, cy - s / 2, cx + s / 2, cy + s / 2, 2, 3), fillet(9, 1, 1, .5, 3), epoxy, d=d); n = int(s / 5)
        for k in range(n):
            p = -s / 2 + (k + .5) * s / n
            for a in ((cx + p - .8, cy + s / 2 - .5, cx + p + .8, cy + s / 2 + 6), (cx + p - .8, cy - s / 2 - 6, cx + p + .8, cy - s / 2 + .5), (cx + s / 2 - .5, cy + p - .8, cx + s / 2 + 6, cy + p + .8), (cx - s / 2 - 6, cy + p - .8, cx - s / 2 + .5, cy + p + .8)): pins.append((*a, .3, 2.2))
    boxes("pins", pins, d, tin)
    words("NeoBeat", (cx0 + cx1) / 2, cy0 + 45, 19, d, 11.05, etched, "FunnelDisplayBoard"); words("NB-31  2612", (cx0 + cx1) / 2, cy0 + 61, 6.2, d, 11.05, etched, track=1.12)
    solid("dot", shape_c(cx0 + 9, cy0 + 9, 2.2, 24), fillet(11.05, 10.9, 0, 0), etched, d=d)

    # the small parts
    A, B2, E = [], [], []
    for x, y, vert, kind in parts["small"]:
        a, c = (4.1, 2.1) if not vert else (2.1, 4.1); (A if kind else B2).append((x - a, y - c, x + a, y + c, .3, 3.3 if kind else 2.0))
        for s in (-1, 1):
            if vert: E.append((x - 2.3, y + s * 3.4 - 1.0, x + 2.3, y + s * 3.4 + 1.0, .2, 3.5 if kind else 2.2))
            else: E.append((x + s * 3.4 - 1.0, y - 2.3, x + s * 3.4 + 1.0, y + 2.3, .2, 3.5 if kind else 2.2))
    boxes("caps", A, d, cer); boxes("resistors", B2, d, res); boxes("ends", E, d, tin)
    for cx, cy, q, h in ():      # tall round parts, behind the frosting
        solid("can", shape_c(cx, cy, q, 40), fillet(h, 1, 2, 0, 4), alu, d=d); solid("can base", shape_rr(cx - q - 1.5, cy - q - 1.5, cx + q + 1.5, cy + q + 1.5, 4, 3), fillet(3, .3, .5, 0, 2), epoxy, d=d)

    # the sixteen lights
    for i in range(16):
        y = lane_y(i); g = lens("led%d" % i); solid("led base", shape_rr(LED_X - 4, y - 2.8, LED_X + 4, y + 2.8, .8, 3), fillet(1.8, .2, .3, 0, 2), whitep, d=d)
        solid("led", shape_rr(LED_X - 2.6, y - 2.2, LED_X + 2.6, y + 2.2, 1.6, 6), fillet(3.6, 1.8, 1.4, 0, 5), g, d=d)

    # the display: a black glass face in a thin frame, on a dark body, with its ribbon to the board
    x0, y0, x1, y1, r = SCREEN; d2 = SCREEN_D
    solid("display body", shape_rr(x0 - 5, y0 - 5, x1 + 5, y1 + 5, r + 5, 14), fillet(-1.5, -26, 1.5, 1, 4), plain("frame", (.05, .05, .06), .34, 1), d=d2)
    face, nt = material("face"); L = nt.links; p = node(nt, 'ShaderNodeBsdfPrincipled'); p.inputs['Base Color'].default_value = (.0022, .0022, .0024, 1); paints['face'] = p.inputs['Base Color']; p.inputs['Roughness'].default_value = .10; p.inputs['Specular IOR Level'].default_value = .07
    uv = node(nt, 'ShaderNodeUVMap'); uv.uv_map = "u"; sx = node(nt, 'ShaderNodeSeparateXYZ'); L.new(uv.outputs[0], sx.inputs[0])
    cy = 1 - (y0 + y1) / 2 / H; ab = node(nt, 'ShaderNodeMath', operation='SUBTRACT'); ab.inputs[1].default_value = cy; L.new(sx.outputs[1], ab.inputs[0]); sq = node(nt, 'ShaderNodeMath', operation='MULTIPLY'); L.new(ab.outputs[0], sq.inputs[0]); L.new(ab.outputs[0], sq.inputs[1])
    k = node(nt, 'ShaderNodeMath', operation='MULTIPLY'); k.inputs[1].default_value = -1 / (2 * (.062 ** 2)); L.new(sq.outputs[0], k.inputs[0]); ex = node(nt, 'ShaderNodeMath', operation='EXPONENT'); L.new(k.outputs[0], ex.inputs[0])
    em = node(nt, 'ShaderNodeMath', operation='MULTIPLY'); L.new(ex.outputs[0], em.inputs[0]); em.inputs[1].default_value = 0; glows["display"] = em.inputs[1]
    p.inputs['Emission Color'].default_value = (1, 1, 1, 1); L.new(em.outputs[0], p.inputs['Emission Strength']); out(nt, p.outputs[0])
    solid("display face", shape_rr(x0, y0, x1, y1, r, 14), fillet(0, -3, .8, 0, 3), face, d=d2, uv=True)

    # the levers: a steel rod between two posts
    dark = plain("dark", (.0015, .0015, .002), .8, spec=.1)
    for x in LEVER_X:
        solid("rod", shape_rr(x - 1.5, LEVER_Y[0] - 1, x + 1.5, LEVER_Y[1] + 1, 1.5, 6), fillet(7.6, 4.6, 1.45, 1.45, 5), steel)
        for y in LEVER_Y: solid("post", shape_c(x, y, 3.4, 32), fillet(9, .1, 1.2, .3, 4), steel)

    # knobs: a clear cap over a turned metal core
    for i, (x, y) in enumerate(KNOBS):
        solid("cap", shape_c(x, y, KNOB_R, 96), fillet(22, 1.2, 3.2, 1.2, 8), knob_glass)
        solid("core", shape_c(x, y, 7, 48), fillet(13, 1.6, 1.2, .6, 4), gun)
        solid("nut", shape_c(x, y, 10.5, 6), fillet(-T - .5, -T - 6, .8, 0, 2), gun); solid("pot", shape_c(x, y, 17, 48), fillet(-T - 6.5, -T - 24, 2, 1, 4), pot)
    # play: a clear button in a metal ring
    px, py, pr = PLAY
    ring("play ring", px, py, pr + 3.6, pr + .6, .2, 2.4, steel)
    solid("play", shape_c(px, py, pr, 96), fillet(12, 2.2, 3.4, .8, 8), play_g)
    lamp_ = glow("play"); ring("play light", px, py, pr - .2, pr - 3.2, .3, 1.5, lamp_)
    solid("play disc", shape_c(px, py, pr + 2, 64), fillet(-T - 6, -T - 10, .5, 0, 3), plain("disc", (.007, .007, .010), .4, spec=.15))

    # the keys: clear, and smoked
    for n, blk, a, b_ in keys():
        if blk: solid("bk", shape_rr(a, KEYS[1], b_, 809, 2.5, 5), fillet(19, 1, 2.2, .6, 5), smoke)
        else: solid("wk", shape_rr(a, KEYS[1], b_, KEYS[3], 3.2, 5), fillet(12, 1, 2.0, .6, 5), kedge)

    # screws, in the corners
    for x, y in SCREWS:
        solid("screw", shape_c(x, y, 8, 40), fillet(5, .1, 3.4, 0, 6), chrome); hexa = [(x + 3.5 * math.cos(math.pi / 3 * k + .3), y + 3.5 * math.sin(math.pi / 3 * k + .3)) for k in range(6)]
        add("hex", [at(a, b, 0, 5.05) for a, b in hexa], [list(range(5, -1, -1))], dark)
        solid("shaft", shape_c(x, y, 3.6, 24), fillet(-T - .5, -DEEP + 14, 0, 1, 2), steel); solid("collar", shape_c(x, y, 7, 6), fillet(-T - .5, -T - 7, .8, .5, 2), steel)

    # things that come and go: the layers' plates, the levers' beads
    g = group("plates"); shine = glow("plate edge")
    for k in range(4):
        y = PLATE_Y + PLATE_P * k; shp = shape_rr(PLATE_X, y, PLATE_X + PLATE_W, y + PLATE_H, 14, 12); pr_ = fillet(9.5, 1.5, 2.4, .8, 6)
        solid("plate", shp, pr_, prim, caps=(0, 0), col=g); solid("plate top", shp, [(2.4, 9.5, 0)], plate_top, caps=(1, 0), col=g); solid("plate under", shp, [(.8, 1.5, 180)], under, caps=(0, 1), col=g)
    g = group("beads"); pearl = glow("pearl", (1, 1, 1))
    for x in LEVER_X:
        R_ = 8.8; prof = [(R_ * (1 - math.sin(math.radians(a))), 9.2 + R_ * math.cos(math.radians(a)), a) for a in range(4, 180, 8)]; y = (LEVER_Y[0] + LEVER_Y[1]) / 2
        solid("bead", shape_c(x, y, R_, 48), prof, key, col=g)
        q = 3.0; solid("pearl", shape_c(x, y, q, 32), [(q * (1 - math.sin(math.radians(a))), 9.2 + q * math.cos(math.radians(a)), a) for a in range(6, 180, 12)], pearl, col=g)
    # the empty start: five tall plates, a list, and neither knobs nor display
    g = group("start"); srim = acrylic("start rim", (.985, .985, .985), lit="start rim", even=.5); under2 = pane("under2", 0, rough=.36, tint=(.985, .985, .985))
    for k in range(5):
        x = START_X + START_P * k; shp = shape_rr(x, START_Y, x + START_W, START_Y + START_H, 18, 14); pr_ = fillet(12, 1.5, 3.0, .8, 7)
        solid("s plate", shp, pr_, srim, caps=(0, 0), col=g); solid("s plate top", shp, [(3.0, 12, 0)], plate_top, caps=(1, 0), col=g); solid("s plate under", shp, [(.8, 1.5, 180)], under2, caps=(0, 1), col=g)

    # the light strip behind the board, round its edge
    strip = glow("edge", (1, 1, 1)); bx0, by0, bx1, by1, _ = BOARD; by1 = KEYBOARD[3]
    L = [(bx0 + 6, by0 + 12, bx0 + 9, by1 - 12, -16, -13), (bx1 - 9, by0 + 12, bx1 - 6, by1 - 12, -16, -13), (bx0 + 12, by0 + 6, bx1 - 12, by0 + 9, -16, -13), (bx0 + 12, by1 - 9, bx1 - 12, by1 - 6, -16, -13)]
    o = boxes("strip", L, d, strip); o.visible_camera = False; o.visible_transmission = False; o.visible_glossy = False

    back, nt = material("back"); L_ = nt.links; em = node(nt, 'ShaderNodeEmission'); uv = node(nt, 'ShaderNodeUVMap'); uv.uv_map = "u"; sx = node(nt, 'ShaderNodeSeparateXYZ'); L_.new(uv.outputs[0], sx.inputs[0])
    dg = node(nt, 'ShaderNodeMath', operation='MULTIPLY_ADD'); L_.new(sx.outputs[0], dg.inputs[0]); dg.inputs[1].default_value = -.62; y_ = node(nt, 'ShaderNodeMath', operation='MULTIPLY_ADD'); L_.new(sx.outputs[1], y_.inputs[0]); y_.inputs[1].default_value = .62; y_.inputs[2].default_value = .5; L_.new(y_.outputs[0], dg.inputs[2])
    cr = node(nt, 'ShaderNodeValToRGB'); e = cr.color_ramp.elements; e[0].position = .10; e[0].color = (.42, .42, .43, 1); e[1].position = .95; e[1].color = (.95, .97, 1.0, 1); m_ = e.new(.5); m_.color = (.50, .51, .53, 1); L_.new(dg.outputs[0], cr.inputs[0]); L_.new(cr.outputs[0], em.inputs[0]); em.inputs[1].default_value = 0; glows["back"] = em.inputs[1]; out(nt, em.outputs[0])
    x0, y0, x1, y1, r = BOX; solid("back glow", shape_rr(x0 + w + 1, y0 + w + 1, x1 - w - 1, y1 - w - 1, r - w - 1, 16), [(0, -DEEP + 13, 0)], back, uv=True, caps=(1, 0))

    # the room
    wall, nt = material("wall"); p = node(nt, 'ShaderNodeBsdfDiffuse'); p.inputs[0].default_value = (.03, .03, .032, 1); paints['wall'] = p.inputs[0]; out(nt, p.outputs[0])
    z = -330 * U; q = 30.0; add("wall", [(-q, -q, z), (q, -q, z), (q, q, z), (-q, q, z)], [[0, 1, 2, 3]], wall)

    # lamps: (place, aim, size, strength, colour)
    lamp("key", (-1300, 1500, 1900), (-100, 60, -80), (1500, 900), 1, (1.0, .985, 1.0))
    lamp("rose", (1900, -500, 1300), (300, 0, -80), (900, 1300), 1, (1.0, .97, .94))
    lamp("top", (0, 760, -40), (0, 0, -70), (1700, 60), 1, (.90, .94, 1.0))
    lamp("left", (-980, 0, -60), (0, 0, -70), (60, 1000), 1, (.86, .90, 1.0))
    lamp("right", (980, 0, -60), (0, 0, -70), (60, 1000), 1, (1.0, .82, .92))
    lamp("floor", (0, -760, -60), (0, 0, -70), (1500, 60), 1, (.86, .82, 1.0))
    for k in range(5): lamp("point%d" % k, (-1150 + 575 * k, 1000, 620), (-560 + 280 * k, 60, -80), (320, 200), 1, (1, 1, 1))

    for i in range(16):
        l = bpy.data.lights.new("lp%d" % i, 'POINT'); l.shadow_soft_size = 3 * U; l.energy = 0; o = bpy.data.objects.new("lp%d" % i, l); o.location = at(LED_X + 1, lane_y(i), BOARD_D, 15); sc.collection.objects.link(o); o.visible_camera = False; o.visible_transmission = False; o.visible_glossy = False; lamps["lp%d" % i] = (l, 1)
    sx0, sy0, sx1, sy1, _ = SCREEN; lamp("spill", ((sx0 + sx1) / 2 - 720, 450 - (sy0 + sy1) / 2, 60), ((sx0 + sx1) / 2 - 720, 450 - (sy0 + sy1) / 2, -80), (780, 150), 1, (1, 1, 1), glossy=False)

    # the eye
    c = bpy.data.cameras.new("eye"); c.sensor_fit = 'HORIZONTAL'; c.sensor_width = 36; c.lens = 36 * D / W; c.clip_end = 1000; o = bpy.data.objects.new("eye", c); o.location = (0, 0, D * U); sc.collection.objects.link(o); sc.camera = o
    wd = bpy.data.worlds.new("w"); sc.world = wd; wd.use_nodes = True; world_nodes(wd.node_tree)
    sc.render.engine = 'CYCLES'; cy_ = sc.cycles; cy_.device = 'CPU'; cy_.caustics_reflective = False; cy_.caustics_refractive = False; cy_.blur_glossy = .5
    cy_.max_bounces = 24; cy_.transmission_bounces = 20; cy_.glossy_bounces = 6; cy_.diffuse_bounces = 2; cy_.transparent_max_bounces = 40; cy_.sample_clamp_indirect = 6; cy_.sample_clamp_direct = 0
    cy_.use_denoising = True; cy_.denoiser = 'OPENIMAGEDENOISE'; cy_.denoising_input_passes = 'RGB_ALBEDO_NORMAL'; cy_.use_adaptive_sampling = True; cy_.adaptive_threshold = .02
    sc.render.film_transparent = False; sc.render.use_persistent_data = True
    sc.view_settings.view_transform = 'Raw' if 'Raw' in [i.identifier for i in type(sc.view_settings).bl_rna.properties['view_transform'].enum_items] else 'Standard'
    sc.render.image_settings.file_format = 'OPEN_EXR'; sc.render.image_settings.color_depth = '16'; sc.render.image_settings.exr_codec = 'ZIP'; sc.render.image_settings.color_mode = 'RGB'
    return sc

def world_nodes(nt):
    """The studio, by direction: a wide bright ceiling, cool on the left, rose on the right, and a soft window behind the eye."""
    nt.nodes.clear(); L = nt.links; tc = node(nt, 'ShaderNodeTexCoord'); s = node(nt, 'ShaderNodeSeparateXYZ'); L.new(tc.outputs['Generated'], s.inputs[0]); X, Y, Z = s.outputs
    def ramp(sock, a, b):
        r = node(nt, 'ShaderNodeMapRange', interpolation_type='SMOOTHSTEP'); r.inputs[1].default_value = a; r.inputs[2].default_value = b; r.inputs[3].default_value = 0; r.inputs[4].default_value = 1; L.new(sock, r.inputs[0]); return r.outputs[0]
    def mul(a, b):
        r = node(nt, 'ShaderNodeMath', operation='MULTIPLY'); L.new(a, r.inputs[0])
        if isinstance(b, (int, float)): r.inputs[1].default_value = b
        else: L.new(b, r.inputs[1])
        return r.outputs[0]
    def plus(a, b): r = node(nt, 'ShaderNodeMath', operation='ADD'); L.new(a, r.inputs[0]); L.new(b, r.inputs[1]); return r.outputs[0]
    def mad(a, m, b): r = node(nt, 'ShaderNodeMath', operation='MULTIPLY_ADD'); L.new(a, r.inputs[0]); r.inputs[1].default_value = m; L.new(b, r.inputs[2]); return r.outputs[0]
    diag = mad(X, -.55, mul(Y, .9))
    parts = {'top': (ramp(Y, .15, .95), (.97, .985, 1.0)), 'left': (mul(ramp(X, -.35, -1.0), 1.0), (.93, .96, 1.0)), 'right': (ramp(X, .35, 1.0), (1.0, .97, .93)), 'bottom': (ramp(Y, -.35, -1.0), (.95, .96, 1.0)),
             'front': (mul(ramp(Z, .55, .97), ramp(diag, -.22, .30)), (1, 1, 1)), 'all': (None, (.96, .98, 1.0))}
    acc = None
    for n, (sock, col) in parts.items():
        bg = node(nt, 'ShaderNodeBackground'); bg.inputs[0].default_value = (*col, 1)
        g = node(nt, 'ShaderNodeValue'); g.outputs[0].default_value = 0; air[n] = g.outputs[0]
        if sock is None: L.new(g.outputs[0], bg.inputs[1])
        else: L.new(mul(sock, g.outputs[0]), bg.inputs[1])
        if acc is None: acc = bg.outputs[0]
        else: ad = node(nt, 'ShaderNodeAddShader'); L.new(acc, ad.inputs[0]); L.new(bg.outputs[0], ad.inputs[1]); acc = ad.outputs[0]
    o = nt.nodes.new('ShaderNodeOutputWorld'); L.new(acc, o.inputs[0])
def world(env):
    for n, s in air.items(): s.default_value = (env or {}).get(n, 0)

def shot(path, lights, glow_=None, env=None, scale_=1.0, spp=64, crop=None, show=(), thr=None, hide=(), frost=None, turn=None, paint=None):
    sc = bpy.context.scene; glow_ = glow_ or {}
    for n, (l, w) in lamps.items(): l.energy = lights.get(n, 0) * 1000; bpy.data.objects[n].hide_render = n not in lights
    for n, s in glows.items(): s.default_value = glow_.get(n, 0)
    for n, c in groups.items(): c.hide_render = n not in show
    for o in sc.objects:
        if o.type != 'LIGHT': o.hide_render = any(o.name == h or o.name.startswith(h + '.') for h in hide)
    if frost:
        for n in bpy.data.materials["front in"].node_tree.nodes:
            if n.type == 'TEX_IMAGE': n.image = bpy.data.images.load(os.path.join(HERE, frost), check_existing=True); n.image.colorspace_settings.name = 'Non-Color'
    for n, L_ in dials.items():
        for s in L_: s.default_value = (turn or {}).get(n, 0)
    for n, v in (paint or {}).items(): paints[n].default_value = (*v, 1)
    world(env); sc.cycles.samples = spp
    if thr: sc.cycles.adaptive_threshold = thr
    sc.render.resolution_x, sc.render.resolution_y = W, H; sc.render.resolution_percentage = int(round(100 * scale_))
    sc.render.use_border = bool(crop); sc.render.use_crop_to_border = bool(crop)
    if crop:
        sc.render.border_min_x, sc.render.border_max_x = crop[0] / W, crop[2] / W; sc.render.border_min_y, sc.render.border_max_y = 1 - crop[3] / H, 1 - crop[1] / H
    sc.render.filepath = path; t = time.time(); bpy.ops.render.render(write_still=True); print("SHOT %s %.1f s" % (os.path.basename(path), time.time() - t), flush=True)

def count_map(path, scale_=1.0, spp=24, show=()):
    """How many faces of plastic the light at each point has crossed: everything else turned white, every face passing 8 tenths."""
    sc = bpy.context.scene; white = glow("count white"); glows["count white"].default_value = 1; keep = []
    clear_mats = {"clear", "front in", "front out", "rim", "plate rim", "plate top", "under", "under2", "key", "key edge", "play glass", "smoke", "knob glass", "bead", "start rim"}
    for o in sc.objects:
        if o.type in ('MESH', 'FONT') and o.data.materials and o.data.materials[0].name not in clear_mats: keep.append((o, o.data.materials[0])); o.data.materials[0] = white
    for m in bpy.data.materials:
        if m.name in clear_mats:
            for n in m.node_tree.nodes:
                if n.type in ('BSDF_GLASS', 'BSDF_REFRACTION'): keep.append((n.inputs['Color'], tuple(n.inputs['Color'].default_value))); n.inputs['Color'].default_value = (.8, .8, .8, 1)
    shot(path, {}, {"count white": 1}, env=dict(all=1), scale_=scale_, spp=spp, show=show, frost='frost_none.png', turn={})
    for a, b in keep:
        if hasattr(a, 'default_value'): a.default_value = b
        else: a.data.materials[0] = b
