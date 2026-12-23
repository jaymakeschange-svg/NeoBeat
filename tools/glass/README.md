# The glass box

NeoBeat's window is a picture of a real thing: a clear plastic box with a green and gold circuit board in it, modelled in 3D and
rendered with Blender's Cycles. The plugin holds the finished pictures (`Resources/glass`) and lays the controls, the words, the
waveforms and the lights over them (`Source/ui/Glass.cpp`). Nothing here is needed to build the plugin; it is needed only to change
the box itself.

**Approved 22 December 2026** (*"This look is perfect. Absolutely perfect."*). All of it is rendered: about 40 minutes on two
cores, so it is not done again without a reason.

## What is what

| File | What it does |
|---|---|
| `scene/lay.py` | Where everything is, in the window's own 1440 x 900 pixels. The plugin's `lay` (`Source/ui/UI.h`) says the same. |
| `scene/art.py` | The board's artwork: copper, gold, print. Writes `board_*.png`, `frost_*.png` and `parts.json` beside itself. |
| `scene/scene.py` | The box, the board, the chips, the keys, the levers; the glass; the lights and the room it stands in. |
| `scene/skins.py` | The four looks: night and day, clear and frosted. |
| `scene/pictures.py`, `scene/sprites.py` | The renders. |
| `develop.py`, `look.py` | The renders turned into the plugin's pictures. |

There are two boxes: the Drums room's, and the one every other room uses (`NEOBEAT_BOX=room`), whose display fills the middle.

A colour of glass is not rendered: `count` holds through how many faces of plastic each point is seen, and the plugin lays the
colour over the picture by that. So a new colour is one line in `Glass.cpp`.

## Making the pictures again

Python with `bpy` (Blender 4.x as a module), `cairocffi`, `Pillow`, `numpy`, `opencv-python-headless` and `OpenEXR`; the two fonts
in `scene/fonts` installed for the artwork (`~/.fonts`).

```
cd tools/glass/scene
for box in drums room; do
  export NEOBEAT_BOX=$box
  python art.py
  for part in night_clear night_frost day_clear day_frost count; do python pictures.py /tmp/glass $part; done
  [ $box = drums ] && for part in knobs beads lights; do python pictures.py /tmp/glass $part; done
  [ $box = drums ] && python sprites.py /tmp/glass
done
cd .. && python develop.py /tmp/glass/drums /tmp/glass/room /tmp/glass/full /tmp/glass/pictures
cp /tmp/glass/pictures/* ../../Resources/glass/
```

The fonts are cuts of Funnel Sans and Funnel Display (SIL Open Font License, `Resources/glass/OFL.txt`).
