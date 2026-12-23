# the four rooms the glass is seen in
NIGHT = dict(lights=dict(key=1.25, rose=.25), env=dict(top=3.0, left=1.4, right=1.2, bottom=.5, front=1.15, all=.03), paint=dict(wall=(.012, .012, .013), face=(.0022, .0022, .0024)),
             glow={"edge": 9.0, "rim": 2.0, "back": .16, "plate rim": .6, "key edge": .35, "start rim": .8, "pearl": .55, "knob rim": .45, "play edge": .3})
DAY = dict(lights=dict(key=2.6, rose=.55), env=dict(top=2.4, left=1.5, right=1.35, bottom=.9, front=1.25, all=.26), paint=dict(wall=(.72, .74, .73), face=(.40, .41, .395)),
           glow={"edge": 4.0, "rim": .7, "back": .75, "plate rim": .5, "key edge": .3, "start rim": .6, "pearl": .2, "knob rim": .35, "play edge": .3})
CLEAR = dict(frost='frost_none.png', turn={})
FROST_N = dict(frost='frost_all.png', turn={"front rough": .40, "front veil": .075, "key rough": .38, "key veil": .15, "knob rough": .32, "knob veil": .12, "wall rough": .28, "wall veil": .08, "black key rough": .3, "black key veil": .0, "play rough": .3, "play veil": .10})
FROST_D = dict(frost='frost_all.png', turn={"front rough": .40, "front veil": .41, "key rough": .38, "key veil": .48, "knob rough": .32, "knob veil": .40, "wall rough": .28, "wall veil": .30, "black key rough": .3, "black key veil": .10, "play rough": .3, "play veil": .4})
LOOKS = dict(night_clear=(NIGHT, CLEAR), night_frost=(NIGHT, FROST_N), day_clear=(DAY, CLEAR), day_frost=(DAY, FROST_D))
def look(name, **over):
    a, b = LOOKS[name]; d = dict(lights=a['lights'], glow_=dict(a['glow']), env=a['env'], paint=a['paint'], frost=b['frost'], turn=b['turn']); d.update(over); return d
