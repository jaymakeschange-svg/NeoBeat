# NeoBeat 3.1

A drum machine and a workstation around it, for Ableton (VST3) and on its own. It grew out of the Liquid Swing, NeoSpectral and
MaterialLab research: rubber, metal, plastic and water that are played as physical models, city sounds rebuilt as live ones, and
a swung grid that everything keeps to.

Private, archival use.

## Install (Windows)

`docs/INSTALL-3.1.txt` has the steps; it also lies in the download. NeoBeat 3.1 is a plug-in of its own and stands beside an
older NeoBeat: Ableton lists both, and sets that use the old one keep opening in it.

## On a Mac, for a tester

An edition with one clean kit, 45 patterns and no Preset Design, for macOS 11 and later on Apple's and Intel's processors: VST3, Audio Unit
and a program of its own in one installer, with a manual (`docs/manual/NeoBeat manual.pdf`). A commit with `[mac]` in its message builds it
beside the Windows one, `[mac only]` without it (`.github/workflows/mac.yml`). What is in it and what isn't: `Source/engine/Edition.h`.
`tools/manual/make.sh` does every step of the manual in the real window, takes its pictures and sets it again.

## The window

A clear plastic box with a circuit board in it. **Skins** (top) has night and day, how clear the glass is, and 24 colours.

* **Along the top**: tempo and swing (drag them), the preset's name (click it for all presets), Home, Undo, Redo, Tone, Skins,
  Save, the master volume and play. The seven chips are the sound chain; a click on one opens Tone.
* **On the left**: the layers. Each has its level as the line along its foot, mute and solo, and a menu on the right button.
* **In the middle**: the bars you work on, drawn as the sounds they play, and the room under them.
* **On the right**: whatever is chosen (a lane, a hit, a mark, a zone, a layer), as knobs.
* **Along the bottom**: eight levers (Ableton's Lever 1 to 8) and five octaves of keys, each lit in the colour of the layer it plays.

A new NeoBeat is empty and silent. Choose what to start with, or a preset.

## Layers

| Layer | What it is |
|---|---|
| **Drums** (up to four) | 16 lanes and four scenes of up to 32 bars each. 167 sounds of its own, 17 kits, 166 patterns, or your samples. |
| **Sampler** (up to four) | Samples, or whole kits, across the keys, in zones with keys, velocities, round robin and choke. |
| **Layermax** | A 64 by 64 grid: a row is a lane or a sound of its own, a cell's colour is its volume, pan and pitch. |
| **Matrixxxer** | Draw with sound: hits sent through effects cell by cell, boxes on a spectrogram, and a drawn score. |

## Rooms

* **Drums**: the lanes and their hits. Click for a hit, drag up or down for its velocity, across to paint or clear; right-click for
  its effect, rolls, nudge, copy and paste. Drop sounds on the names or on the grid, several at once.
* **Key map**: what each key plays: a lane, a sample, a kit, a Layermax pattern, or a whole Drums sequence.
* **FX** and **Mod**: every effect and every mover in one list. Drag a mover onto a knob, or right-click the knob to put it on a lever.
* **Jack**: IDM Jack. Chaos while it is held, the pattern exactly as it was the moment it is let go.
* **Mix**: every layer's level, keys and velocities. **Stereo**: lanes and layers on a stage seen from above, still or moving.

## Effects

* **On a hit, a lane, a zone or a node**: 24 library effects, **Bounce Delay** and **Friction Stretch**. All of them are live: a
  knob is heard at once, also on a tail that still rings. Hits the sequencer plays through a spectral effect land on the step,
  because NeoBeat sees them coming.
* **Bounce Delay**: a ball's bounces on the swung grid, laid on a floor you look down on. Drag any of the first 32 to where it should
  be heard. What it lands on can ring (rubber, latex, water, bucket, can, metal, pan, PVC, tube).
* **Friction Stretch**: the hit pulled like tape off a roll, up to 64 times as long, with the yanks on the swung grid. Lines hold a
  band and pull it by a hand of their own.
* **Effect chains**: right-click a layer, or the mix, and send it to reverbs and delays: rows of effects, up to four side by side.
* **Bands**: a delay with sixteen bands, each with its own place. Every lane has a send.
* **Tone**: what everything passes through at the end: colour, compressor, transient designer, disperser, EQ and the peak control.

## Preset Design

Give it a folder. It listens to every sound, cuts long recordings into their hits, and makes sixty presets in the vibes you
tick, the ten best of them saved at once. Play them with the arrow keys, rate them, and the next round leans towards what you
liked. A vibe is a short text file you can change. Nothing in the folder is changed.

## Playing it

| Mode | What happens |
|---|---|
| Host | The sequence runs when Ableton does. |
| Key | Any key plays the whole sequence at its pitch, at Ableton's tempo; C3 is as written. |
| Pads | Keys play the lanes and the key map. C1 to D#2 are lanes 1 to 16. |

It can send its sequence out as MIDI as well, a note and a channel for each lane.

## Saving

Save writes the whole preset, every layer and every sound, always as a new file with the next number. Under Save there are also
the kit alone as an `.NJQ` (for Batchcut and MidiJaQ), export as WAV and MIDI (what you hear, lane by lane if you like), MIDI
out, and the import of a folder. Presets lie in `Documents\Marbelite\NJQ` or in the folder you chose (Save's menu), where the other
plug-ins of the family look too.

## Good to know

* At once: 24 hits with effects, four of them on a lane, 14 spectral ones. After that the oldest fades.
* A sound whose file is not there keeps its name and says "(not found)"; it comes back when the file does.
* It asks for 156 MB, and about 80 more once there are effects.

## The two effects on their own

`Friction Stretch.vst3` and `Bounce Delay.vst3` are the two effects as separate plug-ins. They are built with NeoBeat but are not
in its download. The first plays the new tape; the second still has the bounces as they were before 23 December 2026.

## Building

```
cmake -B build -A x64            # fetches JUCE 8.0.15
cmake --build build --config Release --target NeoBeat_VST3 NeoBeat_Standalone
```

`Source/neobeat` is the code NeoBeat shares with Batchcut and MidiJaQ. It lives on the `shared` branch and is only changed there
(`Source/neobeat/README.md`); the build stops if a copy differs. The reverbs, delays and colours in `Source/dsp/airwindows` are
Chris Johnson's, under the MIT licence; the lettering is Funnel Sans and Funnel Display, under the Open Font License.

| To test | |
|---|---|
| `tools/HostTest.cpp` | The whole plug-in as a host drives it: random edits, damaged states, files dropped, the windows by hand. Several seeds. |
| `tools/PresetStress.cpp` | Presets swept through as fast as a mouse can while it plays, for the thread checker. |
| `tools/test_*.cpp` | The parts: sequencer, engine, effects, chains, Jack, rooms, analysis, Preset Design. |
| `tools/rtguard.c` | Watches the audio thread for anything it must not do. |
| `tools/compare_presets.sh` | Renders the factory presets of two versions and measures what differs. |

Why things are as they are stands in `docs/DECISIONS.md`; what is planned in `docs/PROPOSED-FEATURES.md`; what the other plug-ins
have to take over in `docs/CARRY-OVER.md`.
