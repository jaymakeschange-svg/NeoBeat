# Reference index — Neosystem

Every document and demo produced for this project, with what it settles. Committed here because
the originals live as Claude artifacts, which are invisible to `grep` from a build container — and
answering from recollection instead of opening them has already produced wrong answers.

**Rule: before stating where a design came from, or what was decided about it, grep this directory.**

## Documents

| Doc | Date | What it settles |
|---|---|---|
| [`research/transferable-mechanisms.md`](research/transferable-mechanisms.md) | 26 Nov 2026 | Reverse-engineering notes across fourteen plugins, routed to the plugin each mechanism belongs in. Source of the BANDS spec (Chimecho), the Bounce Delay restructure (Sound Particles panners), the IDM Jack improvements (Density), and the priority ranking. |
| [`PROPOSED-FEATURES.md`](PROPOSED-FEATURES.md) | 26 Nov 2026 | Running status of every proposed feature across NeoBeat, MidiJaQ and the shared tree. |
| [`DECISIONS.md`](DECISIONS.md) | ongoing | Every decision, who made it, and where it is recorded. Append-only. |
| [`house-rules.md`](house-rules.md) | 16 Nov 2026 | How to work on this project: the division of labour, what must never be done, the house style, the shared code (since 18 Dec: the `shared` branch, pulled into each plugin). |
| [`research/neosystem-build-list.md`](research/neosystem-build-list.md) | 19 Nov 2026 | What changes in each plugin and in what order. **Source of the randomiser spec** (one press randomises everything; right-click opens the box: speed, swing, extremity, cycling rhythmically and landing back on the original), the Orb design, and the stereo room. |
| [`DECISIONS.md`](DECISIONS.md), "Next in the same build: BANDS with per-lane sends, and the preset bar" | 27 Nov 2026 | BANDS as a send (how the by-ear balance was kept, where the sends tap, what is not sent), the preset bar's item mode, the 16 house and techno patterns (129-144) with the rules they hold and their limits, the host test's X window failure. Code: `Source/ui/BandsWindow.cpp`, `BandSend` in `Source/engine/Rt.h`, `Source/neobeat/shared/rooms/PresetBar.*`, `clubDefs()` in `Source/neobeat/engine/Presets.h`. |
| [`DECISIONS.md`](DECISIONS.md), "27 November 2026 — the test build" | 27 Nov 2026 | How the randomiser (ROLL) and IDM Jack were built in NeoBeat, the five calls made without being asked, the tests, and the pre-existing body-sound NaN found on the way. Code: `Source/neobeat/shared/JackCore.h`, `Source/ui/JackRoom.cpp`, `Source/engine/Workstation.h` (search "IDM Jack"), `tools/test_jack.cpp`. |
| [`DECISIONS.md`](DECISIONS.md), "19 December 2026 — NeoBeat 3.0, step 4: several Drums and Sampler layers, built" | 19 Dec 2026 | How up to four Drums and four Sampler layers were built: the Drums code run as copies (his question), the ten layer slots, what a copy has and what stays with the first Drums layer, the Layer tab's key, velocity and channel ranges, the CPU benchmark per layer kind, two bugs found. Code: `Rt.h` (layer slots), `Project.h` (`DrumsCopy`), `Workstation.h` (`DrumsCopyRt`, `copiesNoteOn`), `PluginProcessor.cpp` (`addDrumsLayer`, `publishDrums`), `Source/ui/UI.h` (`Ctx::drums`), `Source/ui/Frame.cpp` (layer panel), `tools/RenderPresets.cpp` (`--bench`). |
| [`DECISIONS.md`](DECISIONS.md), "19 December 2026 — NeoBeat 3.0, step 5: the Mod room and the levers, built" | 19 Dec 2026 | How the eight levers and the Mod room were built: the middle moves nothing, the first eight's depths, what a lever reaches (every Drums layer, and Drums 2-4's lanes, which is how they are automated), the glide over 32 samples, a voice-level bug and a test-display bug found. Code: `Project.h` (`Lever`, `defaultLevers`), `ModSystem.h` (`leverValue`, `copyOfDest`), `RenderService.h` (`copyRoutes`), `Engine.h`, `Players.h`, `FxUnits.h` (the glide), `Workstation.h` (`copyTrigger`), `PluginProcessor.cpp` (Lever 1-8), `Source/ui/Frame.cpp` (`LeverBank`), `Source/ui/Shell.cpp` (the Mod room's rows). |
| [`DECISIONS.md`](DECISIONS.md), "19 December 2026 — NeoBeat 3.0, step 6: the Stereoroom, built" | 19 Dec 2026 | How the Stereoroom was built on the shared engine: the 70 nodes, a node off untouched and one put on the stage unchanged, the kick locked to start, the room on to start, Mono below on the stage only and why its crossover stayed the shared one, NeoBeat's own strip, drawn paths, the room's layout, the cost. Code: `Project.h` (`StereoSettings`, `StagePlace`, `stagePlaceAt`), `Stage.h`, `Workstation.h` (`beginStage`, `aimStage`, `stageLayers`, `finishStage`), `Engine.h` (`routeLanes`, `mixLanes`), `Rt.h` (`LaneOut`), `ProjectIO.h` (`writeStereo`), `Source/ui/StereoRoom.cpp`. |
| [`DECISIONS.md`](DECISIONS.md), "22 December 2026 — NeoBeat 3.1 after the first tries: every key, at once, and an empty start" | 22 Dec 2026 | What the user changed after trying 3.1: KEY mode on every key, sequences that start at once, latch that moves with another key, Layermax patterns on keys with a clock of their own, and a new NeoBeat that starts with nothing |
| [`DECISIONS.md`](DECISIONS.md), "19 December 2026 — NeoBeat 3.1, steps 7 and 8: presets and sequence keys, built as one" | 19 Dec 2026 | NeoBeat 3.1 beside the installed NeoBeat; whole presets in one .NJQ (format 3, sounds inside), one-click Save with numbering and tags, the browser and its hover rules, the pattern window; sequence keys (held or latch, the start, transpose, groups); the calls and the tests |
| [`DECISIONS.md`](DECISIONS.md), "18 December 2026 — NeoBeat 3.0, step 3: the frame, built" | 18 Dec 2026 | How the start screen, top bar, layer panel, Layer tab and keyboard strip were built, and how each layer's level, mute and solo reach every sound: Claude's calls, two layer bugs found and fixed, the renders against step 2, and the answers to step 2's questions (Steel, the level kept). Code: `Source/ui/Frame.cpp`, `Source/ui/Shell.cpp`, `Source/ui/Inspector.cpp` (`buildLayer`), `Layer` and `LayerGains` in `Source/engine/Rt.h`, `LayerMix` in `Project.h`, `tools/test_chain.cpp` section 6, `tools/HostTest.cpp` section 14. |
| [`DECISIONS.md`](DECISIONS.md), "18 December 2026 — NeoBeat 3.0, step 2: the sound engine, built" | 18 Dec 2026 | How the sound chain, the lane-effect rule and fix N1 were built: Claude's calls with their measurements (the transient knobs' scale, the EQ's harmonic curve, the reported look-ahead), the sample that kept another sound's room, every test result and the level change against step 1. Code: `Source/dsp/MasterChain.h`, `ChainSettings.h`, `Disperser.h`, `SincReader.h`, `Source/dsp/airwindows/` (generated by `tools/airwindows/port.py`, proven by `null_test.sh`), `applyLaneTone`, `LaneOut` and `mixLanes` in `Source/engine/Engine.h`, `Source/ui/ToneWindow.cpp`, `LaneFxRow` in `Source/ui/Inspector.cpp`, `tools/test_chain.cpp`. |
| [`research/materiallab-research-log.md`](research/materiallab-research-log.md) | 5 Nov 2026 | The learner: impacts, friction, liquids, gestures, and the models fitted to recordings. |

## Demos and visual studies, by link

These are web pages rather than prose, so they are indexed rather than inlined — the text of a
rendered demo is not what makes it useful.

| Demo | Date | What it shows |
|---|---|---|
| [NeoBeat glass interface](https://claude.ai/artifact/HKBHyWzoyBNAH9XTE47wRo) | 22 Dec | The new look being drawn: NeoBeat as a clear box with its circuit inside; the Drums room plays, and the empty start |
| [Transferable mechanisms for the Neosystem](https://claude.ai/artifact/CSjXxpZM3BNaNYFBtoTXeH) | 26 Nov | The research doc itself, as a live doc |
| [.nsk — Neosystem skin format](https://claude.ai/artifact/Dm9CXhk8HiDW3NLAL1pEyq) | 26 Nov | The skin format spec, draft 1 |
| [.nsk — template and a wrapped Winamp skin](https://claude.ai/artifact/Tyuu598PiuAfFF1sBh5e1u) | 26 Nov | A blank labelled template, and a real `.wsz` wrapped into it |
| [Where the detail comes from](https://claude.ai/artifact/8ExdmDA2kxqqVEsLvtayv7) | 26 Nov | Nine-pass material study: what needs images rather than gradients |
| [NeoBeat — six skins, four rooms](https://claude.ai/artifact/P7YUnfmmD6SynnYi7cRTYd) | 26 Nov | Six skin treatments across NeoBeat's rooms |
| [Winamp skin import](https://claude.ai/artifact/4XsAHgS9L8RUdTCc5Yxtsb) | 26 Nov | Importing a legacy `.wsz` into the plugin chassis |
| [Neosystem skin proof](https://claude.ai/artifact/W3cAsZGoByfGELKL2wmNaK) | 26 Nov | First proof that a skin pack changes the render |
| [The Neosystem build list](https://claude.ai/artifact/APNEGryYj8Xs1TyioMBgL6) | 19 Nov | Earlier build ordering |
| [MidiJaQ and Batchcut: handover](https://claude.ai/artifact/DXuWnTuGspj4sHv4anHgeN) | 16 Nov | Handover state, incl. the four import bugs |
| [NeoBeat + Batchcut: the instrumental expansion](https://claude.ai/artifact/MoFMWRWoXMmEnmZww3CpfS) | 15 Nov | Before and after of the instrument work |
| [MaterialLab research log](https://claude.ai/artifact/APJZGMV7aTVFDHorc8Duoq) | 5 Nov | The learner: impacts, friction, liquids, gestures |
| [MaterialLab Listening Room](https://claude.ai/artifact/FjzpDmwqfujaeffVmtV2Qn) | 5 Nov | Every learner output, playable |
| [Reference Instrument Analysis](https://claude.ai/artifact/9tjv1D45RAbbJLpts4HsG7) | 3 Nov | Design notes for the merged plugin |
| [Liquid Swing: The Sound Plan](https://claude.ai/artifact/LRRcsyvUMKhtbSVD5xG4qd) | 26 Oct | The original sound plan |
| [Liquid Swing: Grid Engine Feasibility](https://claude.ai/artifact/NXjHFittyTta1jHE5eKp66) | 27 Oct | Grid engine feasibility |
