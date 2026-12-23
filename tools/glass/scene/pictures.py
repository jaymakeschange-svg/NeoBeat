# The renders the plugin's glass is made of, one part at a time (see ../README.md):
#   python pictures.py <out> <part>
# part: night_clear, night_frost, day_clear, day_frost   the box in one look, without its knobs
#       count                                            through how many faces of plastic each point is seen
# and, for the Drums room's box only:
#       beads, lights, knobs                             the levers' beads in every look; each light alone; the panes with the knobs in place
import sys, os; HERE_ = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE_)
import scene as S, skins
from lay import *
OUT, part = sys.argv[-2:]; box = os.path.join(OUT, 'room' if ROOM else 'drums', ''); full = os.path.join(OUT, 'full', '')
for d in (box, full): os.makedirs(d, exist_ok=True)
S.build()
KNOB = ("cap", "core", "nut", "pot")
def without_knobs():
    for o in list(S.bpy.context.scene.objects):
        if any(o.name == h or o.name.startswith(h + '.') for h in KNOB): S.bpy.data.objects.remove(o)
if part in skins.LOOKS: S.shot(box + part + '.exr', spp=14, thr=.015, scale_=1.5, hide=KNOB, **skins.look(part))
if part == 'count': without_knobs(); S.count_map(box + 'count.exr', scale_=1, spp=24)
if part == 'knobs': S.count_map(full + 'count.exr', scale_=1, spp=24)
if part == 'beads':
    for look in skins.LOOKS: S.shot(full + look + '_beads.exr', spp=32, scale_=2, crop=(56, 768, 356, 816), show=('beads',), **skins.look(look))
if part == 'lights':
    S.shot(full + 'rim.exr', {}, {"rim": 1.5, "back": .62, "edge": 4.0}, spp=12, scale_=1)
    S.shot(full + 'play.exr', {}, {"play": 5.0}, spp=48, scale_=2, crop=(1290, 10, 1386, 108))
    S.shot(full + 'platerim.exr', {}, {"plate rim": 1.0}, spp=24, scale_=1.5, crop=(44, 80, 260, 404), show=('plates',))
    S.shot(full + 'keyrim.exr', {}, {"key edge": 1.3}, spp=12, scale_=1.5, crop=(364, 746, 1388, 852))
    for i in range(16): S.shot(full + 'led%02d.exr' % i, {"lp%d" % i: .012}, {"led%d" % i: 7.0}, spp=20, crop=(LED_X - 180, lane_y(i) - 90, LED_X + 240, lane_y(i) + 90))
