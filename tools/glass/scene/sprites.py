# python sprites.py <out>: the small things of glass, each alone over a plain card of two brightnesses, so that what it adds and what it lets through
# can be told apart: a knob's cap where the inspector's knobs stand, and the first layer's plate.
import sys, os; HERE_=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE_)
import lay; lay.KNOBS=[(1240,446)]
import scene as S, skins
S.KNOBS=[(1240,446)]
from lay import *
O=os.path.join(sys.argv[-1],"sp",""); os.makedirs(O, exist_ok=True); S.build()
bpy=S.bpy
inside=("board","keyboard","board side","keyboard side","chip","c","dot","r","pins","caps","resistors","ends","led base","led","display body","display face","t","strip","can","can base") + tuple("c "+n for n,_ in CHAIN)
card=S.glow("card"); S.solid("card", S.shape_rr(30,30,1410,860,4,4), [(0,0,0)], card, d=S.BOARD_D, caps=(1,0))
KN=("cap","core","nut","pot")
levels=dict(night_clear=(.012,.16), night_frost=(.012,.16), day_clear=(.06,.50), day_frost=(.06,.50))
cx=1240+(1240-720)*.0078; cy=446+(446-450)*.0078
for look in skins.LOOKS:
    k=skins.look(look)
    for j,v in enumerate(levels[look]):
        g=dict(k['glow_']); g['card']=v; q=dict(k); q['glow_']=g
        S.shot(O+'knob_%s_%d.exr'%(look,j), spp=96, thr=.008, scale_=3, crop=(cx-36,cy-36,cx+36,cy+36), hide=inside, **q)
        S.shot(O+'none_%s_%d.exr'%(look,j), spp=64, thr=.008, scale_=3, crop=(cx-36,cy-36,cx+36,cy+36), hide=inside+KN, **q)
        S.shot(O+'slab_%s_%d.exr'%(look,j), spp=64, thr=.008, scale_=1.5, crop=(60,88,250,168), hide=inside, show=('plates',), **q)
        S.shot(O+'bare_%s_%d.exr'%(look,j), spp=48, thr=.008, scale_=1.5, crop=(60,88,250,168), hide=inside, **q)
