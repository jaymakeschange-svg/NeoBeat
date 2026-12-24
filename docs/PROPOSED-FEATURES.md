# Proposed features — NeoBeat and MidiJaQ

Running list. Updated as features are proposed, built or dropped. Covers both plugins plus the
shared tree; Batchcut appears only where a change touches it.

Status key: **proposed** (not specced), **specced** (design settled, not built), **building**,
**done**, **open question** (needs a decision before it can be specced).

Last updated 24 December 2026 (NeoBeat 3.1.2 for Windows and the Mac version for a tester handed over; a new handoff at the top, with the
next steps). 23 December, evening (the Mac version for a tester and its manual, done; faults found on the way fixed in the Windows
NeoBeat too). Noon: (the stock sounds made again: 83 new ones and twelve kits; the first kit's lanes, which played the
wrong sounds, put right). That morning: (Bounce Delay and Friction Stretch made again, the audit of the whole code, the glass look in
every room, and the one Windows build that carries all of it; `CARRY-OVER.md` lists what the other plug-ins need from it). 22 December,
evening (a checklist of what is finished at the top of the handoff, at the user's request; the
effect chains and Preset Design built and heard; the glass look approved and being built). Earlier that day: (NeoBeat 3.1 after
the first tries: every key, at once, an empty start; step 9 approved; a new interface, glass, being drawn). Earlier, 19 December: (the NeoBeat build: steps 7 and 8 done together as NeoBeat 3.1, a plugin beside the installed NeoBeat; the handoff at the top says where it stands). Earlier on 18 December: (the NeoBeat build: step 2, the sound engine, done). Earlier on 18 December: (step 1, the groundwork, done; handoff for the NeoBeat build at the top; the sound engine and the build as one release decided). 17 December: (NeoBeat's layered interface planned, in its own doc; NeoBeat fixes N1 tested: a raw kick through a lane with every effect off; N2 asked: a key that starts the drum sequence and keeps it playing). 12 December: (the merge: Batchcut absorbs MidiJaQ and becomes a sampler; its structure is being
decided, below the handoff). 3 December: ten plugin fixes asked for, below the handoff: Batchcut first, NeoBeat's preset
browser, and four standards for every plugin; nothing built. Before that, 28 November (two entries corrected: the
dense-noise layer, the house and techno presets).
Settled 26 November: MIDI export (baked), loose pool sounds (save), BassMono (whole mix), and the IDM Jack
spec.

> **Restored 27 Nov.** On the evening of 26 Nov this file was overwritten with its 09:15 version,
> erasing five later commits: the answered IDM Jack spec, the three settled decisions, interiority,
> and detector-driven placement. This is the 16:09 version (`875ad01`) with that evening's
> decisions re-applied on top. See `DECISIONS.md` for the evening's structure; where it disagrees
> with the IDM Jack spec below, **the spec below is the user's and wins.**

---

## Handoff, 24 Dec - after NeoBeat 3.1.2: the next steps (for the next chat)

**Start here.** Asked 24 Dec, 08:50: *"Send doc and next steps for pasting into a new chat"*. Read `house-rules.md`, then this section, then
`CARRY-OVER.md`. Why things are as they are stands in `DECISIONS.md`, by date. What the user himself reads is the plan doc
(https://claude.ai/artifact/S7BTgFg6Bnfn4AX3rUup1Z); its section "Next steps" says the same as this one, shorter. Keep both up to date.

**Finished: NeoBeat 3.1.2**, for Windows and, as the tester's edition with its manual, for the Mac. Handed over 24 Dec, 07:19. His word
(07:25): *"You can finish and quit the tests. All is good"*. The checklist in the handoff of 18 December, below, names every part that is
done; nothing on it is to be done again.

| Download (needs his GitHub login; there until 24 March 2027) | Built from | Link |
|---|---|---|
| Windows: VST3 and program, 14 MB | `b9e1445`, run 51516373366 | https://github.com/jaymakeschange-svg/NeoBeat/actions/runs/51516373366/artifacts/17740798610 |
| Mac, for the tester: installer and manual, 50 MB | plug-in `b9e1445`, installer `63493fb`, run 51522737275 | https://github.com/jaymakeschange-svg/NeoBeat/actions/runs/51522737275/artifacts/17742138674 |

### The next steps, in this order

Whatever he or his tester reports about the two downloads goes first. Page 25 of the manual is the tester's report, typed into the PDF.

**1. The separate Bounce Delay and Friction Stretch** get NeoBeat's glass look and its new engines. Asked 23 Dec, 07:33: *"skin replacement
for all other plugins to match neobeats"*, and 07:41: *"Bounce and friction should too"*. Not begun; about four hours. They are one
processor compiled twice (`Source/fx`, targets `NeoBeatFriction` and `NeoBeatBounce`, on `neobeat-3.0`); the ones he has installed are from
before 19 December, when they were last in a download.
- *The look* goes to the `shared` branch first, because Batchcut and MidiJaQ are to have it too: `Source/ui/Glass.*` and
  `Resources/glass`, the knob, and the two effects' pictures and windows (`Source/ui/Windows.cpp`). Today they lean on NeoBeat's own `Ctx`.
- *The sound:* `Source/fx/FxCore.h` works each hit out ahead, in the background: Friction Stretch with the new tape, Bounce Delay still
  with the bounces of before 23 December. `LiveFriction` and `LiveBounce` go in instead, so every knob is heard at once.
- *What stays:* both ways in (a loaded hit, played from MIDI, the PLAY button or the bar; hits caught from the track), and that a set
  opens with the settings it was saved with.
- *Faults to put right on the way* (`CARRY-OVER.md`, part 2): a set saved or opened from several threads at once, numbers from a damaged
  file, a sound path that has lost its numbers, fonts and pictures in a `static`.
- *Handing out:* the "Package" step of `.github/workflows/build.yml` leaves the two out on purpose. Question 2 below decides how they come in.
- *Tests:* `test_fx`, `FxFrictionHostTest`, `FxBounceHostTest`, pluginval. Then clips, one kick each, and one Windows download.

**2. Batchcut:** the glass look, and its own share of the faults in `CARRY-OVER.md` (parts 2 to 4). Not estimated yet. Question 3 comes
first: with MidiJaQ inside it, its window is built anew on NeoBeat's frame; alone, the window it has gets the look.

**3. MidiJaQ:** its new sequencer. He has the idea and sends it (*"I have it and will send later"*). Nothing is to be built before that. On 24 Dec he said in
the chat about V-Drone, his synth, that once its sound stands *"it will be combined with midijack"* and open .NJQ and .NJQi files. Ask how the
two fit together before MidiJaQ's sequencer is planned.

**4. NeoBeat live:** on hold since 23 Dec, 12:00: *"I need to do a bit more research"*. Not to be begun until he says so. A first plan stands in
"NeoBeat live" below.

### Questions he has not answered yet

To be asked in the chat, numbered, when their step comes:

1. *SMP on Matrixxxer's Draw page* plays 8 to 24 dB quieter than ADD, FM and FFT. Should new SMP drawings be as loud as the others? His saved
   ones and Preset Design's would stay as they are. (Asked 24 Dec, 07:26.)
2. *The two effects:* should the new ones take the place of the ones he has installed, so his sets open with the new sound, or stand beside
   them under a name of their own, as NeoBeat 3.1 does? (Not asked yet.)
3. *MidiJaQ:* a plug-in of its own, or part of Batchcut? He asked for advice (23 Dec); it is below and in the plan doc. No answer yet.

*MidiJaQ, Claude's advice (for the user to decide):* keep it a plug-in of its own, rebuilt on NeoBeat 3.1's frame (layers, browser,
Stereoroom, effect chains, levers, the glass look), with his new sequencer in the middle and without its own CUT, LOOPS and KEYS, which
are Batchcut's. The reason for the merge of 12 December was that MidiJaQ did nothing of its own; a sequencer of its own ends that. The
merge is right after all if the sequencer has to cut and rearrange a recording while it is written.

### Only in the last chat's workspace

Batchcut's and MidiJaQ's branches on GitHub are as they were on 18 December: they don't have the `shared` branch as their `Source/neobeat` yet,
nor the check that stops a build when a copy differs. Both were made in the last chat and never pushed, since pushing those two
branches was not agreed. If they are still missing: take out the folder, add the branch (`git rm -r Source/neobeat`, commit, then
`git subtree add --prefix=Source/neobeat origin shared`) and copy the check's lines from NeoBeat's `CMakeLists.txt` ("The shared code", and the
last block of the file).

### Setting up

```
git clone https://github.com/jaymakeschange-svg/NeoBeat neobeat && cd neobeat && git checkout neobeat-3.0
git worktree add ../wt-batchcut batchcut-3.0 && git worktree add ../wt-midijaq midijaq && git worktree add ../wt-shared shared
apt-get update && apt-get install -y libasound2-dev libfreetype-dev libx11-dev libxcomposite-dev libxcursor-dev \
  libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libglu1-mesa-dev mesa-common-dev ccache
git clone --depth 1 --branch 8.0.15 https://github.com/juce-framework/JUCE.git ../JUCE
cmake -S . -B ../build -DCMAKE_BUILD_TYPE=Release -DJUCE_DIR=$PWD/../JUCE -DNEOBEAT_SNAPSHOT=ON \
  -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
cmake --build ../build -j2 --target test_fx FxFrictionHostTest FxBounceHostTest      # what step 1 needs
```

- These lines were tried from an empty folder on 24 Dec: four minutes of building; `test_fx` passes, and so do the two host tests, with 19
  checks each (`xvfb-run -a <program> shots`). That is where step 1 begins.
- *The whole plug-in:* target `NeoBeatHostTest`, run as `xvfb-run -a -s "-screen 0 1600x1000x24" <program> 30 <seed> [first section]`; on 24 Dec
  250 checks on seeds 11, 2026 and 5, none failed. Two at once need a `HOME` and a `TMPDIR` each.
- *The tester's edition:* a build folder of its own with `-DNEOBEAT_TESTER=ON`; 221 checks on seeds 11, 2026 and 77.
- *Threads:* a build folder with `-DNEOBEAT_TSAN=ON`, target `NeoBeatStress`, run as `NeoBeatStress host <seed>` for a host that uses one
  plug-in from several threads.
- *The manual:* `tools/manual/make.sh` does every step in the real window and makes the PDF; `make.sh words` only sets the words anew.
- *A push builds on Windows* (about 25 minutes). In the last commit's message, `[skip ci]` builds nothing, `[mac]` builds the Mac version too,
  `[mac only]` only that, and `[mac only] [installer]` only packs it again (`.github/workflows/mac.yml`). The artifacts can't be opened
  from a chat's workspace; the logs can, once a job has ended, and `tools/mac/from_log.py` takes the pictures out of them.

---

## Handoff, 18 Dec - NeoBeat: the one-release build (done; kept for its checklist and his answers)

The user asked (18 Dec) to start the NeoBeat build in a fresh chat. The plan is the doc *NeoBeat: a
layered interface plan* (https://claude.ai/artifact/S7BTgFg6Bnfn4AX3rUup1Z): every decision below is in it, with
drawings of the architecture, the window, the sound chain and the build order, and its "Open questions" list keeps
what is still unanswered. The section "NeoBeat: a layered interface - asked 17 Dec" further down quotes the user's own
words for each decision.

**The checklist** (22 Dec, 19:56, the user: *"review what you have done to not repeat any old work"*). Read this before
building anything; keep it up to date with every part that is finished.

| Part | State | Not to be done again |
|---|---|---|
| Steps 1 to 8 | Done. In the download he has (commit `43f4609`) | All of it |
| After the first tries: every key, at once, latch, Layermax on keys, an empty start, always a numbered file | Done. In the same download | All of it |
| Effect chains on tabs (asked 22 Dec, 11:56 to 12:16) | Done 22 Dec, tested, clips heard. In the download of 23 Dec | The 13 Airwindows ports and their null test; the 16 game rooms; the levels; the clips |
| Step 9, Preset Design | Done 22 Dec, clips heard: *"They are all great. These are meant to just be starting points. As that, they work perfectly."* In the download of 23 Dec | The 14 vibes, the 22 new patterns, the levels: no more tuning |
| The glass box: its 3D model and pictures | Approved 22 Dec, 12:46: *"This look is perfect. Absolutely perfect."* Every picture is rendered (`tools/glass`, `Resources/glass`) | The design; the renders, which take about 40 minutes |
| The glass look in the plugin | Done 23 Dec: every room and window, day and night, 24 colours. In the download of 23 Dec | All of it |
| Bounce Delay and Friction Stretch, made again (asked 22 Dec, 20:19 to 20:24), with seven additions (21:36) | Done 23 Dec, clips sent 01:13, no word on them yet. In the download of 23 Dec. `DECISIONS.md`, 23 December | The models, the surfaces, the windows |
| The audit (asked 22 Dec, 20:24): every fault found and fixed, less work for the computer, less memory | Done 23 Dec. `DECISIONS.md`, 23 December, "the audit" | What is listed there |
| What the other plug-ins need from all this (*"save all changes and fixes to implement in other plugins"*) | Written down in `CARRY-OVER.md`; nothing of it is built into Batchcut or MidiJaQ yet | The list |
| The stock sounds, made again (asked 23 Dec, 07:33 to 08:23): 83 new sounds, twelve kits | Done 23 Dec, clips heard: *"These sounds are great, keep all of them as factory sounds"* (the three rounds); the kits' loops sent 09:05, no word on them yet. `STOCK-SOUNDS.md`; `DECISIONS.md`, 23 December | The sounds, the kits and their balance; the measurements of his three records |
| The Windows download with the new sounds and those four faults fixed | Commit `93fb595`, Windows run 51314105382, sent 23 Dec, 12:25. Every test and pluginval pass on Windows. After it, for the next one: Space works on the four new sounds that were made without a room (`8a572c3`) | |
| Four faults found on the way: the first kit's lanes played the wrong sounds, steps struck twice by NeoBeat's own clock, sounds that begin before their hit came late, Stretch & Snap nearly silent at 96 kHz | Done 23 Dec, each with a test | |
| The last tests, one Windows download | Done 23 Dec: nine seeds of the random test, sets of the last download opened in this one, both checkers, pluginval here and on Windows (`DECISIONS.md`, "the audit", Measured). The download is commit `2a93484`, Windows run 51260533553 | |
| The Mac version for a tester, and its manual (asked 23 Dec, 07:41, 12:26 and 14:16) | Done 23 Dec: 27 pages, every step done in the real window by a program before the PDF is made; installed, checked and played on a real Mac. The manual was sent 15:03, no word on it yet | The one kit, the 45 patterns, the manual's words |
| Faults found with them, in the Windows NeoBeat too: work that could be lost, FFT drawings 25 dB too loud, and more (`DECISIONS.md`, "Found and fixed on the way") | Done 23 Dec, version 3.1.2. The last of them, a crash when a host uses one NeoBeat from several threads at once, 24 Dec. The Windows download with all of them: commit `b9e1445`, run 51516373366 | |

**What comes next** stands in the handoff of 24 December, above.

**Where it stands.** Steps 1 to 8 are done ("Step 1, done 18 Dec" to "Steps 7 and 8, done 19 Dec" below). The user
asked (19 Dec, 11:06) to combine steps 7 and 8 and get a Windows build to test before step 9, and (11:09) for that
build to be **NeoBeat 3.1**, installed beside his working NeoBeat; the build branch now makes NeoBeat 3.1. He tried it
on 19 and 22 Dec; what he asked to change is built ("After the first tries" below). On 22 Dec he set the order for the
rest (12:50): *"Do the effect and preset design first, send clips, then the final step will be the new look and download."*
In the evening (20:24) he put an audit of the whole code and two better effects before the download; all of it is in the build of
23 Dec. Every question from steps 2 to 9 is answered. The user asked (18 Dec, 16:01) to continue in the same chat "until step 10", read as that
final Windows build. Branch tips are the commits carrying this note, on `neobeat-3.0` (the build branch), `batchcut-3.0`,
`midijaq`, and the `shared` branch (the shared code). The newest copy of this file, of `docs/house-rules.md` and of
`docs/CARRY-OVER.md` is the one on `neobeat-3.0`; on GitHub the other two plugin branches still hold older ones. Batchcut's open items (the 3 Dec handoff below, the merge) wait until NeoBeat is done.

**How the user wants it built.**
- One release: NeoBeat built in one go, step by step, each step tested here before the next; one Windows build at the
  end for the user to try in Ableton.
- After each step: short audio clips, nothing to install, and no screenshots since 19 Dec (*"Dont send any more
  screenshots"*). Clips of an effect are one kick (22 Dec). A step may start a new chat; end each chat
  with a handoff like this one.
- Ask before anything long, with a time estimate. Questions go in the chat, pasted in full and numbered. Commit and
  push only when asked, never to `main` (`docs/house-rules.md`).

**The nine steps** (rough working hours, re-estimated 18 Dec from the commit history; about 20-35 in all, plus the
user's listening between steps and about 20 minutes per Windows build):
1. **Done 18 Dec.** *Groundwork, 2-3.* Shared code in one place for the three branches, pulled into each (git subtree), with a check
   that fails the build when a copy differs. `Chaos.h` already differs: md5 `ef501939` on `neobeat-3.0`, `fb5bf6eb` on
   the other two. Ask the user where the one place lives before creating a branch for it. Test tools: pluginval in the
   Windows CI job; renders of every factory preset, compared after every step; a stress test that loads presets fast
   during playback, under ThreadSanitizer (the Ableton crash behind fix 8 was never explained).
2. **Done 18 Dec.** *Sound, 3-5.* The chain below, the lane-effect rule, fix N1.
3. **Done 18 Dec.** *The frame, 3-5.* Start screen; top bar (Home, console, Save, Undo, Redo, Play, Master, the tone panel); layer panel
   on the left; inspector on the right with a Layer tab; keyboard strip at the bottom in place of the modulation dock.
   The window starts at 1440 x 900 and resizes as now (720 x 450 to 2160 x 1350, 16:10). Proposed: a project reopens at
   its last size (today the editor always opens at 1440 x 900).
4. **Done 19 Dec.** *More layers of a kind, 2-4.* Several Drums layers; key range, velocity range and MIDI channel per layer; the
   layer limit set from a CPU benchmark (eight proposed).
5. **Done 19 Dec.** *Mod room and levers, 1.5-3.* The dock rebuilt as the Mod room, better to use and quicker to respond: today each
   voice applies modulation every 32 samples and `applyMod()` (`Source/engine/Engine.h`) jumps to each new value with
   no smoothing. Eight levers at the keyboard strip's left end, each named for what it moves; Ableton sees Lever 1-8;
   today's host parameters (8 global + 13 per lane x 16 = 216) stay, for the first Drums layer.
6. **Done 19 Dec.** *Stereoroom, 1-2.5.* Its own whole-preset room; the engine is `Source/neobeat/shared/StereoRoom.h`.
7. **Done 19 Dec.** *Presets, 2-3.5.* One-click Save with numbering and tags; the browser (filters, sort, ratings 1-5, Similar, Lock);
   hover audition that cannot outrun NeoBeat; default folders; the small pattern window. The .NJQ format gets its
   version here, once, after steps 4-6 have changed it; old presets load with their stored settings.
8. **Done 19 Dec.** *Sequences on keys, 1-1.5.* Fix N2: a sequence key starts on Ableton's next bar, transposes by default (can be turned
   off), and keys can be grouped; held by default: lifting the key stops the sequence (latch stays an option).
9. **Built 22 Dec**, not in a download yet. *Preset Design, 3-5.* A folder and a vibe in, 60 candidates out in a scrolling row (click to play; right-click
   Save, Open, Rate 1-5, More like this, Delete); the ten best marked and first, and saved by themselves (22 Dec; it was: never); 14 vibes,
   any two combined; each vibe suggests a tempo, or the user's own, or Ableton's; Flux switches between order and chaos
   (in the chain, from a key or from a lever). New patterns needed: Jungle breakbeats, Flux's 7-beat accent cycle. The
   code goes in the shared folder; Batchcut does not get it now.

**The sound engine (step 2), decided 18 Dec.** The chain, in order: lanes > kit bus > Colour > bus compressor >
transient designer > disperser > mastering EQ > master volume > peak control.
- *Colour:* Airwindows BussColors4, always on, 20% wet; a tone panel beside Master with all eight modes: Dark, Rock,
  Lush, Vibe, Halo (Airwindows calls it Holo; "Halo" is the user's word), Punch, Steel, Tube.
- *Bus compressor:* Airwindows Logical4 at 50% wet, otherwise its own defaults (Threshold 0.5; Ratio 0.2, the single
  transparent stage below 2:1; Speed 0.192; Makeup 0.5). The user dropped "RiverFlux".
- *Transient designer:* Airwindows Point, on the mix by default, with a moderate attack lift and a gain ceiling (Point
  has none). Also a Point knob on every lane, off by default.
- *Disperser:* NeoBeat's own stack of second-order all-pass filters (Amount = how many, Frequency, Pinch = Q), as
  Kilohearts documents Disperser. Off by default, edited in the chain view.
- *Mastering EQ:* Airwindows Stonefire (Air, Fire, Stone, Range; 0.5 is flat) in a mastering panel, plus a gentle
  harmonic stage that grows with each band's boost: clean until a knob nears its limit.
- *Peak control:* Airwindows ClipOnly2 (it touches only samples that would clip), in place of the safety knee.
- *Lanes:* every effect on a lane is a visible knob with on/off and an amount. Off by default: Hollow, the character
  stage (Body, Fat, Space), the lane's transient knob. A dropped sample starts with all of them off. Factory kits
  keep the Hollow they were saved with, now visible on the knob. A MaterialLab sound no longer brings its own room
  (`place` -2, a convolved room, removed: too much CPU); a room comes only from the lane's Place knob, off by default.
- *How:* port from Airwindows' MIT-licensed code (github.com/airwindows/airwindows at `6d87013e`,
  `plugins/LinuxVST/src/<Name>/<Name>Proc.cpp`), keeping "Copyright (c) 2018 Chris Johnson" and the licence text.
  Prove each port with a null test against the original code: same input, sample-identical output. Apply Airwindows'
  floating-point dither once, at the end of the chain, not in every stage. Feed Colour a fixed reference level, so 20%
  means the same colour whatever the master volume. Plugin notes: baconpaul/airwin2rack, `res/awpdoc/<Name>.txt`.
- The research behind it (Airwindows, Disperser, Aphex Twin's mastering) is in the doc's Sound section and in the
  entry "The sound engine (the user, 18 Dec, 12:26 and 12:29)" further down.

**Answered 18 Dec - nothing is left open.**
- Where the shared code lives (14:00): *"Use the shared branch"* - the `shared` branch of this repository.
- Why build three plugins (14:01, the user's question): they need not be. Only NeoBeat's files change in step 1;
  Batchcut and MidiJaQ take the shared branch with their files byte-identical, checked by comparison, and their own
  Windows CI builds them when pushed. So only NeoBeat is built here.
- Own vibes: not now; ship the default vibes already outlined.
- Sequence keys: held by default; lifting the key stops the sequence.
- The levers: the name and the first eight (Tone, Decay, Drive, Hollow, Tune, Space, Swing, Jack) confirmed.
- The modulation dock: *"You already solved that problem"* - the smoothing of `applyMod()`'s 32-sample steps.
- Factory kits' saved Hollow: *"Keep it"*.
- A MaterialLab sound's own room: *"Eliminate it coming with its own room, too much processing on cpu. Keep it
  simple."*

**Step 1, done 18 Dec** (14:00 to about 17:00).
- *The `shared` branch* holds Batchcut's `Source/neobeat/` as it was (MidiJaQ's copy was identical, lacking only
  `shared/learner`), plus `check-shared.cmake`, `SHARED.sha256` (63 files) and a README saying how shared code is changed.
  It is pulled into all three plugins at `Source/neobeat/` with git subtree, without `--squash`.
- *The check* runs when a plugin configures and again on every build (target `check_shared`); a file changed, added or
  removed in one tree alone stops the build with a list. Line endings do not count. Tested: a CRLF checkout passes; an
  edit, a new file and a deleted file each fail.
- *NeoBeat:* its flat `Source/shared/` and its shared copies in `Source/dsp/` and `Source/engine/` are gone (34 files:
  28 identical to the shared branch, 6 differing only in include lines); 44 includes in 28 files point at
  `Source/neobeat/`. No code changed.
- *Batchcut and MidiJaQ:* one merge commit each; every file they had is byte-identical, MidiJaQ also gains the learner
  headers; not built (the user's question above), but both configure with the check.
- *Tests on the moved NeoBeat:* the seven test programs of the Windows CI pass, with output identical to before apart
  from timings; pluginval at strictness 10 passes on seeds 1, 2 and 3; the host test passes on seeds 7, 2026, 31337, 5 and 1234 (63 checks each); the snapshots look right.
- *Renders:* `NeoBeatRender` plays all 251 factory presets (144 patterns, 4 kits, 33 One Shot, 32 Draw, 32 Sample, 6
  modulation algorithms), each on a pattern that triggers it: every preset but the three INITs changes the sound of its
  pattern. All 251 are bit-identical before and after the move, rendered side by side on a loaded machine. The first
  version waited for the render worker to go quiet and got 4 presets different under load; it now prepares on the
  rendering thread with `renderNow`, as the WAV export does. The renders of step 1 are the reference for step 2.
- *Stress (fix 8):* `NeoBeatStress` sweeps the preset list about 1,000 rows a second for 60 s while NeoBeat plays on its
  own audio thread: on seeds 1, 2 and 3, no crash, every sample finite, every row loaded. ThreadSanitizer, two passes
  (124,000 rows): one race only, harmless - the header's voice count (`ui::Header::tick` -> `Engine::activeVoices`) reads
  voice flags the audio thread writes, for display. **Found:** browsing makes the audio thread itself heavy: 921 of
  11,130 blocks took more of their own CPU time than they last (5.3 ms; worst 11.6 ms), against 3 with no browsing (the
  control: `NeoBeatStress 60 1 play`). Starting voices is the cost: 16 in one block take 4.3 ms here, one hit 0.1 to
  0.5 ms, and each hover restarts the pattern at its busiest point. Step 7's hover rules (rest a quarter second, latest
  only) remove the restarts; the cost of starting voices is measured again in step 4, where layers multiply it.

**Step 2, done 18 Dec** (about 16:50 to 19:00). How it was made, Claude's calls and every measurement are in
`DECISIONS.md`, "18 December 2026 — NeoBeat 3.0, step 2: the sound engine, built".
- *The chain* (`Source/dsp/MasterChain.h`): the lanes meet at the old master's -9 dB, then Colour (BussColors4, Dark,
  20%), the bus compressor (Logical4, 50%), the transient designer (Point, +50%, 6 dB ceiling), the disperser (off),
  the mastering EQ (Stonefire, flat) with its harmonic stage, the master volume, the peak control (ClipOnly2), and
  Airwindows' dither once at the end. The old kit-bus glue is gone; the compressor has its place. It costs 0.9% of
  one core. The five ports are sample-identical to Airwindows' code (`tools/airwindows/null_test.sh`).
- *TONE*, a window from a new header button beside MASTER: the eight colours and the amount, the compressor, the
  transient designer, the disperser, the EQ, each stage with its switch; BACK TO DEFAULTS. Step 3 moves it into the
  new top bar.
- *The lane-effect rule:* each lane has Hollow, Body, Fat, Space and a transient knob, each a switch above its amount,
  and a Place menu (none, or a MaterialLab room), in the lane's SOUND panel. All off for a new lane; a factory kit
  switches on the Hollow it was saved with; saved with the project, in undo and in a kit preset. The lane's transient
  knob works on the lane's own bus, so its inserts and windows go through it too.
- *Fix N1, all of it:* a dropped sample (or a folder of them) starts with every lane effect off and Tone, Drive and
  Decay back to neutral; the character stage is off unless switched on; Place is the room control; a MaterialLab
  sound no longer brings its own room; samples are read with a band-limited reader (flat to 18 kHz for a 44.1 kHz
  sample in a 48 kHz session, against -3.5 dB at 16 kHz before). A raw kick on a lane comes out as the kick (-112 dB).
- *Found and fixed:* a sample could play in a MaterialLab room nobody chose - the room of whatever its voice had
  played last (probably part of the "weird reverb" in N1).
- *Latency:* the peak control looks ahead one 44.1 kHz sample, now reported to the host (1 sample at 48 kHz).
- *Level:* every factory preset changes. Patterns are 3.5 dB quieter on average with peaks 2.2 dB higher: the
  character stage, now off, was adding 3.4 dB of body and density; the chain itself adds 0.4 dB. The busiest pattern
  costs 16.5% of one core, down from 20.8%.
- *Tests:* `test_chain` (new, 46 checks, added to the Windows CI) and the seven others pass; the host test passes
  on seeds 7, 2026, 31337, 5 and 1234 (72 checks each, 9 new); pluginval at strictness 10 passes on seeds 1, 2 and 3;
  snapshots 26-28 (the TONE window, changed, the lane effects) look right. The renders of step 2 are the reference
  for step 3.

**Step 3, done 18 Dec** (about 19:00 to 23:15). Claude's calls and the measurements are in `DECISIONS.md`, "18
December 2026 — NeoBeat 3.0, step 3: the frame, built".
- *Start screen* (`Source/ui/Frame.cpp`, `StartScreen`): tiles for Drums, Layermax, Matrixxxer and Sampler, Preset
  Design (greyed until step 9), Browse presets and Recent (the last eight presets opened or saved); a search list of
  your .NJQ, the factory kits and the patterns; CONTINUE. Drops as the plan says: an .NJQ anywhere opens; a sample on
  Drums goes to lane 1, a folder becomes the kit; a folder on Layermax fills its rows; a sample on Sampler spreads
  across C1-C6. A new NeoBeat opens on it; a project reopened in Ableton goes straight to its room.
- *Top bar:* HOME, the console (shows the preset; a click opens the start screen's list until step 7's browser), SAVE
  (the .NJQ dialog until step 7's one-click Save), UNDO, REDO, FILE (the old kit menu), the status line, TONE, MASTER,
  PLAY. The row of room buttons and the FS / BD / BANDS buttons left the header: rooms are in the layer panel, and the
  FX room opens Friction Stretch, Bounce Delay, BANDS and TONE.
- *Layer panel, left:* a card per layer, in the plan's order (Drums, Layermax, Matrixxxer, Sampler), each in its own
  colour, with M, S and a level bar (drag; double-click for 0 dB). The Drums card opens its 16 lanes under it. Below:
  the whole-preset rooms Key Map, FX, Mod, Jack and Mix (the Stereoroom comes in step 6).
- *A layer's level, mute and solo are heard:* every sound NeoBeat plays belongs to one layer (`nb::Layer`, `Rt.h`) and is
  multiplied by that layer's gain, which glides over one render segment instead of jumping. Saved with the project and
  in undo. At 0 dB nothing changes: all 251 factory renders are bit-identical to step 2's.
- *Inspector:* tabs SOUND, FX, MOD and the new LAYER (level, mute, solo, which keys play the layer, its MIDI); FOLD hides
  it for a wider room (1146 px instead of 820).
- *Keyboard strip, bottom,* in place of the modulation dock: C0 to C6 (Ableton's names), each key in the colour of the
  layer it plays; press a key to hear it, release to stop; FOLD. The dock moved, unchanged, into the MOD room.
- *MIX room:* a fader with M and S per layer, the master, and the 16 lanes' levels with their mutes.
- *Window:* each project reopens at its last size (saved in the project).
- *Default colour Steel and level kept* (the answers below). Steel against Dark on the 144 patterns: 0.35 dB quieter on average (0.26 to 0.45), a
  little less below 120 Hz (-0.6 dB), a little more above 12 kHz (+1.0 dB); the loudest pattern peaks at -0.4 dBFS.
- *Found and fixed:* a Layermax row's Friction Stretch and Bounce Delay windows counted as Drums, so muting Layermax
  left them playing; and a lane hit started from a Sampler key kept its windows on Drums. `test_chain` checks the
  first. The mod route rows' depth number was drawn under the slider.
- *Tests:* `test_chain` 54 checks (8 new) and the seven others pass; the host test passes on seeds 7, 2026, 31337, 5 and
  1234 (77 checks each, 5 new); pluginval at strictness 10 passes on seeds 1, 2 and 3; snapshots 00 and 29-35 (start
  screen, the rooms, the Layer tab, folded) look right.
- *Waits for later steps:* + Layer and several layers of a kind (step 4); the Layer tab's key range, velocity and MIDI
  channel can be read but not yet set (step 4); One Shot's view stays in the Matrixxxer room until step 4 moves it
  into Drums (its sound is already Drums); levers (step 5); the Stereoroom (step 6); the browser and one-click Save
  (step 7); dropping a scene or layer on the keyboard strip (step 8); Preset Design (step 9).

**Step 4, done 19 Dec** (18 Dec 23:20 to 19 Dec 04:15, with a pause in the night). Claude's calls and the measurements are
in `DECISIONS.md`, "19 December 2026 — NeoBeat 3.0, step 4: several Drums and Sampler layers, built".
- *Up to four Drums layers and four Sampler layers* (his answer, below); one Matrixxxer, one Layermax. + LAYER under
  the cards adds one; right-click a card to remove it (Undo brings it back). With many layers the cards get shorter.
- *A Drums layer after the first is the same code run as a copy* (his question, below): its own engine (sharing the
  built sounds), its own sequencer and scenes A-D, its own 16 lanes with their knobs, mute and lane effects, its own
  play mode (Host, Key, Pads), chain, level, mute, solo and ranges. Its sound is added to the first layer's ahead of
  the tone chain. It starts blank: the stock kit and four empty two-bar scenes. Adding one takes about 200 ms (its
  engine copy is prepared then; presets with one Drums layer prepare none).
- *The Drums room and the inspector show whichever Drums layer was opened:* kit menu, pattern presets (yours too),
  scenes, the step grid, HOST / KEY / PADS, the lane knobs. On the layers after the first, the FX and MOD tabs and the
  node menu say those stay with the first layer.
- *A Sampler layer* is a set of key-map zones: a zone's LAYER menu in the inspector picks which Sampler it plays in,
  and a zone made in the key map goes to the Sampler opened last.
- *The Layer tab's key range, velocity range and MIDI channel can be set* and decide what each layer hears from MIDI
  and from NeoBeat's own keys (never the sequencer's own hits). A Drums layer after the first puts its 16 lanes on the
  16 keys from its lowest key (from C1 while it hears every key); in Key mode it holds its sequence from C3 up.
- *MIX room:* a fader for every layer the preset holds; the lanes of the Drums layer opened last.
- *Saved:* in the Ableton project and in undo, every layer. A .NJQ still holds the first Drums layer only: the .NJQ
  format changes once, in step 7, after steps 4 to 6.
- *Found and fixed:* a project that loads with a layer muted no longer plays a short fade of it at the start (each
  layer now starts at its level). A step-3 host-test line had been commented out by a misplaced comment; it checks
  the disperser and stone again.
- *Tests:* `test_chain` 68 checks (14 new) and the seven others pass; the host test passes on seeds 7, 2026, 31337, 5
  and 1234 (86 checks each, 9 new); pluginval at strictness 10 on seeds 1, 2 and 3; all 251 factory renders bit-identical
  to step 3's; snapshots 36-39.
- *CPU* (`NeoBeatRender --bench`, this machine, share of one core; idle NeoBeat 3.4%): a Drums layer 8.6% typical,
  25% on the busiest pattern, about twice as much on the MaterialLab kit; each extra Drums layer costs what the first
  does (four on the stock kit and first pattern: 46%; four different kits and patterns, MaterialLab among them:
  73%). Layermax with half its cells lit 7.9%, a Matrixxxer Draw preset 3.8% typical (17% the busiest), a Sampler
  playing four-note chords 2.9%. Four layers of each kind fit in one core here; a desktop core is usually faster.
- *Waits for later steps:* One Shot inserts, Friction and Bounce windows, BANDS, IDM Jack, mod routes and per-lane MIDI
  out on the layers after the first (his list: later); Ableton automation of their lanes (levers, step 5); the
  keyboard strip colours the key map's keys, not the extra Drums layers' lane keys (step 8 reworks the strip).

**Steps 7 and 8, done 19 Dec** (11:06 to 15:40), built together as NeoBeat 3.1. Claude's calls and the
measurements are in `DECISIONS.md`, "19 December 2026 — NeoBeat 3.1, steps 7 and 8: presets and sequence keys, built as
one".
- *NeoBeat 3.1* (your request, 11:09): a plugin of its own, its own plugin code and file names, so Ableton lists it
  beside NeoBeat and nothing is replaced. Sets saved with 3.1 open in 3.1; the presets folder is shared. The Windows
  download holds NeoBeat 3.1 and an install note; Friction Stretch and Bounce Delay are left out.
- *One-click SAVE* (fix 7, fix 1): saves every layer and its sounds in one .NJQ at once, under the next free name
  (`Name 01`, `Name 02`, nothing overwritten); then a name box and a #tags box in place of the status line. Right-click
  SAVE: save one Drums layer on its own, save the kit for Batchcut, and everything FILE held (FILE is gone).
- *The console opens the preset window* (fix 7, *"NOT A DROPDOWN"*): search by words and #tags; filters for type,
  stock or yours, favourites, genre and tempo; sort by name, genre, tempo, newest or rating; ratings 1-5 and a
  favourite star on each row; SIMILAR; load whole, as a new Drums layer, or in place of the open one; LOCK KIT and
  LOCK PATTERN; tags and notes for your own. The start screen has the same browser.
- *Hover audition* (fix 8): a row plays only after the pointer rests on it for a quarter of a second; only the last one
  rested on; Ableton is told nothing until a click loads it; Escape puts back what was there. A sweep across 60 rows
  at 4 ms a row plays none of them; 40 rows tried in a row tell Ableton nothing and leave no undo steps.
- *The pattern window* in the Drums room's top left, with the same rules; the kit menu is gone (the stock kits are in
  the preset window).
- *Sequence keys* (fix N2; changed since, see "After the first tries"): in KEY mode a key from C3 starts the Drums layer's sequence, held by default (latch an
  option), on Ableton's next bar by default (next beat or at once as options), transposed by the key (can be turned
  off), and in a group if set (starting one stops the others). Set in the lane box when KEY is on, or by right-clicking
  a key on the keyboard strip.
- *Tests:* the eight test programs pass; the host test passes on seeds 7, 2026, 31337, 5 and 1234 (136 checks each,
  37 new); pluginval at strictness 10 on seeds 1, 2 and 3; snapshots 46 to 49. All 251 factory renders are
  bit-identical to step 6's.

**After the first tries, 19 to 22 Dec.** The user's words and how each was made are in `DECISIONS.md`, "22 December 2026
— NeoBeat 3.1 after the first tries: every key, at once, and an empty start".
- *Keys:* KEY mode covers every key, not only C3 and up; a key map zone can start a Drums sequence from its own keys.
- *No delay:* a sequence starts at once; the next bar and the next beat stay as choices.
- *Latch:* a different key moves the pitch and it plays on; the same key stops it.
- *Layermax patterns on keys:* hold or latch, a start and a group, on a clock of their own.
- *A new NeoBeat is empty:* no layer, no pattern, no sound until a function or a preset is chosen.
- *SAVE:* always a new numbered file; no "Save over".

**The interface: glass, asked 22 Dec** (10:12 to 10:34). In tandem with the build, for NeoBeat only, and *"not a redesign of
the whole plugin, but rather the wrapper, although some things might be moved to make it work"*. In the user's words:
- What is wrong now: *"it looks rather plasticly and cheap, I want something glassy, high end, transparent, spacey, and
  minimal. An interface that still looks good after many times opening."*
- *"Responsive ui that moves with liquid sleekness, waveforms shown as moving and sequenced according to real time
  playing."*
- *"I like Cradle's design language, not the slate machines as they are too busy graphically for me."*
- *"Can you make it so that it looks like the synth is a physical glass transparent box with circutry underneath like
  these examples"* (a frosted clear block with its parts inside; a frosted faceplate over a circuit board; a clear
  Machinedrum; a clear organ with lit edges).

The drawings are on one canvas, *NeoBeat glass interface* (https://claude.ai/artifact/HKBHyWzoyBNAH9XTE47wRo): the Drums
room, which plays, and the empty start. The box is a 3D model, rendered; the controls, the text, the waveforms and the
lights lie over the render. Nothing in the plugin changed until he had approved a drawing.

Then, the same day:
- 11:53: *"Can you make the panel about 20% more transparent, with green and gold computer chip wiring underneath? And add skins
  that change transparency? Like night and day versions? Add different variations of colors like red, purple, dark brown, ect to
  list of skins and show examples. The representation of the wave sequence is a bit too animated, it could rather look like
  this"* (a still wave made of small blocks, a line running over it).
- 12:46: *"This look is perfect. Absolutely perfect. Add as many colors as youd like."* So there are 24 colours.
- 12:50: the look goes into the plugin last, after the effects and Preset Design.
- How it is made and what moved in the window: `DECISIONS.md`, "22 December 2026 — NeoBeat 3.1: the glass look".

**Effect chains on tabs, asked and built 22 Dec.** In the user's words:
- 11:56, with a link to github.com/chelovek-jpeg/goldsrc-dsp: *"Also add these effects inside the plugin as part of the reverb
  and delay algorithms"*.
- 11:59: *"add a right-click feature where I can click on the tab of the function I'm using and send that entire tab to an
  effect ... right click on the tab, choose to send to a reverb or a delay, and then that effect goes over the entire sequence as
  it's playing, or the entire chain."*
- 12:16: *"airwindows has some reverb and delay effects, most notably cloud, incorporate those as well into the reverb and delay
  algorithms, and allo the different types of effects to be mixed together through parallel style effect chains"*.
- 15:29, on the first clips: *"The sequences you used the effect on are a bit busy, use just one stem or a kick and resend
  please"*. Clips of an effect are one kick from now on.
- As built: right-click a layer's tab, or the master, and send it to a reverb or a delay. Each tab holds up to four chains side
  by side, each up to three effects in a row with a level of its own, beside the sound as it is. 13 effects are Airwindows' own
  code, 16 rooms and an echo are in the manner of late-nineties games, and Bounce Delay is there as a line of echoes. Details:
  `DECISIONS.md`, "22 December 2026 — NeoBeat 3.1: effect chains on tabs".

**Preset Design (step 9), built 22 Dec.** START > Preset Design, or drop a folder on it. Answers it was built on (10:07): the
folder `D:\01TxtSamplerSounds\Learner` may be used for its tests (read only, nothing in it is changed), and the ten best save
themselves. 16:46, on the clips: *"They are all great. These are meant to just be starting points. As that, they work
perfectly."* The vibes stay as they are. Details: `DECISIONS.md`, "22 December 2026 — NeoBeat 3.1, step 9: Preset Design".

**Step 6, done 19 Dec** (08:52 to 10:32). Claude's calls and the measurements are in `DECISIONS.md`, "19 December
2026 — NeoBeat 3.0, step 6: the Stereoroom, built".
- *Its own room for the whole preset* (your choice, 18 Dec): STEREO under the rooms in the layer panel.
- *One stage, every lane of every layer on it* (the plan): each lane of each Drums layer is a node, and Matrixxxer,
  Layermax and each Sampler one node each. The engine is the shared one (`StereoRoom.h`), unchanged.
- *Drag a sound to place it:* left to right, how far back (quieter by a few decibels, duller, and more of the room
  around it), how wide (mid/side: a mono listener hears the same). Moving it does not change how loud it is.
- *Draw a path:* DRAW A PATH, then draw on the stage; or one of the ready-made ones (Sway, Swing, Circle, Drift).
  Either goes round once a lap, a beat to 16 bars, in time with the song.
- *Lock:* centred, mono and still whatever its path says; the kick of every Drums layer starts locked.
- *Below a crossover the stage stays mono:* MONO BELOW, 120 Hz to start, on the placed sounds and their room.
- *The room:* size, decay, damp and level; on to start, and heard only once something is placed.
- *Saved with the preset:* places, paths, locks and the room, in the project, in undo and in Ableton's state. A
  project from before opens with nothing on the stage. A .NJQ does not hold them yet: step 7.
- *Nothing placed, nothing changed:* all 251 factory renders are bit-identical to step 5's.
- *Tests:* `test_chain` 94 checks (14 new) and the seven others pass; the host test passes on seeds 7, 2026, 31337, 5
  and 1234 (99 checks each, 6 new); pluginval at strictness 10 on seeds 1, 2 and 3; snapshot 45.
- *CPU:* all 64 lanes of four Drums layers on the stage and travelling, the room on, cost less than this machine's
  spread between runs (77.5% against 79.4% without). Layermax read 8.7%: step 5's 9.3% was the spread.

**Step 5, done 19 Dec** (04:15 to 07:00). Claude's calls and the measurements are in `DECISIONS.md`, "19 December
2026 — NeoBeat 3.0, step 5: the Mod room and the levers, built".
- *Eight levers at the keyboard strip's left end* (the plan), named Tone, Decay, Drive, Hollow, Tune, Space, Swing and
  Jack in a new preset, each on every lane. Ableton sees Lever 1-8. The middle moves nothing; up adds, down takes away.
  The first Drums layer's 216 lane parameters stay, so old automation keeps working.
- *Touching a lever lights what it moves*, in the lever's colour, on every knob it reaches, and the status line says
  what that is and where the lever sits. It moves by how far it is dragged (shift for fine); double-click returns it
  to the middle; double-click its name to rename it; right-click for its list, to take something off it.
- *Right-click any lane knob > Put on a lever* (the plan), and Take off lever. Lane Space can now be moved by a lever
  or a source too; Swing and IDM Jack's density can be put on a lever.
- *The levers reach every Drums layer:* a lever on every lane moves the lanes of Drums 2-4 too, and a lane knob of
  Drums 2-4 can be put on a lever, which reaches only that layer. That is how those lanes are automated in Ableton
  (step 4 left it to the levers). The dock's sources still work on the first Drums layer only.
- *The Mod room:* under the selected source's settings, where it goes, each with its depth to drag and X to take it
  off; beside them the eight levers and what each moves. Click a lever there to set how far it moves each thing.
- *Quicker to respond:* modulation glides to each new value over 32 samples instead of jumping (the plan); a voice no
  longer starts at the level the last voice on its slot ended at.
- *Saved:* lever names and what they move in the project, in undo and in Ableton's state; lever positions as
  Ableton's parameters. A project from before the levers opens with the eight a new preset starts with. A .NJQ
  does not hold them yet: its format changes once, in step 7.
- *Found and fixed:* renaming a lever opened a separate window, which ended the host test on one seed; it is now
  renamed in place.
- *Tests:* `test_chain` 80 checks (12 new) and the seven others pass; the host test passes on seeds 7, 2026, 31337, 5
  and 1234 (93 checks each, 7 new); pluginval at strictness 10 on seeds 1, 2 and 3; all 251 factory renders
  bit-identical to step 4's (the levers in the middle move nothing); snapshots 40-44.
- *CPU:* the same as step 4 within this machine's spread (Drums 8.5-8.8% typical); Layermax read 9.3-9.4% against
  step 4's 7.9%, not from the levers (with their targets off it read 10.0%). Details in `DECISIONS.md`.

**Asked 18 Dec, after step 2 - answered 18 Dec, 22:14.**
1. Which colour should a new project start with? (Dark was first in Airwindows' list, so it was the default.)
   *"color should start with steel"* - Steel is the default from step 3 (`ChainSettings::colourMode` 6). Every
   project and preset that has not saved a colour of its own starts on Steel.
2. NeoBeat plays 3.5 dB quieter by default, because the character stage is off: keep it, or raise Master's default by
   3 dB? *"keep it"* - Master's default stays at 0 dB.

**Asked 18 Dec, step 4 - answered 18 Dec, 23:11 to 23:15.**
1. Several Drums layers cost more than the plan's 2-4 hours (about 6), because the code assumes one kit in
   several places. The user: *"Why do you need to rebuild existing code just to layer drum sequences. Shouldn't it
   just be the same code, but with an allowance of multiple instances?"* - yes: the Drums code runs as several
   copies, unchanged; the hours are the wiring that assumes one copy (Ableton's lane parameters, saving and undo,
   the Drums room, a render worker per copy).
2. The layer limit: *"I think in reality, being able to layer 4 of every kind is good enough"*, then *"There only
   needs to be multiple layering for drums. I dont see myself using also multilayer martixxer and layermax. I
   barely use them as is."*, then (23:16) *"Sampler can stay at 4"* - up to **4 Drums layers and 4 Sampler
   layers**; one Matrixxxer, one Layermax.
3. What an extra Drums layer gets (proposed 18 Dec, not objected to): its own kit, scenes A-D with lengths and
   chain, 16 lanes with their knobs, mute and lane effects, play mode, key, velocity and channel ranges, level, mute
   and solo. Stays on the first Drums layer for now: One Shot inserts, Friction and Bounce windows on lanes, BANDS
   sends, IDM Jack, mod routes to lanes, MIDI out per lane, Ableton automation of lanes (the levers, step 5).

**Setting up the fresh chat.** Checked here 18 Dec: cmake 3.28, g++ 13, clang, Xvfb and ffmpeg are present; GitHub and
the Ubuntu archive are reachable; the ALSA headers are missing until installed.
```
git clone https://github.com/jaymakeschange-svg/NeoBeat neobeat && cd neobeat && git checkout neobeat-3.0
git worktree add ../wt-batchcut batchcut-3.0 && git worktree add ../wt-midijaq midijaq && git worktree add ../wt-shared shared
apt-get update && apt-get install -y libasound2-dev libfreetype-dev libx11-dev libxcomposite-dev libxcursor-dev \
  libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libglu1-mesa-dev mesa-common-dev ccache
git clone --depth 1 --branch 8.0.15 https://github.com/juce-framework/JUCE.git ../JUCE      # one JUCE for every build
cmake -S . -B ../build -DCMAKE_BUILD_TYPE=Release -DJUCE_DIR=../JUCE -DNEOBEAT_SNAPSHOT=ON -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
cmake --build ../build -j2 --target NeoBeatRender NeoBeatSnapshot NeoBeatHostTest NeoBeatStress NeoBeat_VST3 neobeat_cli \
  test_sequencer test_livefx test_analysis test_workstation test_jack test_fx test_room test_chain
```
The tests, in `../build`: the eight `test_*` programs (`test_chain`, step 2's, also writes WAVs to a folder given);
`tools/airwindows/null_test.sh <airwindows checkout>` after any change to a port (it fetches the five originals at
the pinned commit when the checkout is missing); `xvfb-run -a NeoBeatSnapshot_artefacts/Release/NeoBeatSnapshot shots`;
`xvfb-run -a NeoBeatHostTest_artefacts/Release/NeoBeatHostTest 20 <seed>` on seeds 7, 2026, 31337, 5 and 1234;
`xvfb-run -a NeoBeatStress_artefacts/Release/NeoBeatStress 60 <seed>` (add `play` for the control); pluginval
`--strictness-level 10 --validate-in-process --random-seed <n> --validate NeoBeat_artefacts/Release/VST3/NeoBeat.vst3`
under `xvfb-run -a` (its editor test needs a display).
Every preset before and after a step: `JUCE_DIR=$PWD/../JUCE tools/compare_presets.sh <commit before the step>`.
ThreadSanitizer: a build folder of its own with `-DNEOBEAT_TSAN=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo`, then
`TSAN_OPTIONS=halt_on_error=0 xvfb-run -a .../NeoBeatStress 90 <seed>`.
JUCE can also be fetched by CMake (curl and WebKit are off in `CMakeLists.txt`). The engine is framework-free, so its tests
build with g++ alone (for N1: `g++ -std=c++17 -O2 -I<tree> -I<tree>/Source`). pluginval: the Linux release from
github.com/Tracktion/pluginval. Push with `git -c push.negotiate=true push`; mark docs-only commits `[skip ci]`. For
step 9's tests on real sounds the user can connect `D:\01TxtSamplerSounds\Learner` (ask first).

## NeoBeat live - asked 23 Dec, ***on hold***, *nothing built*

**On hold (the user, 23 Dec, 12:00):** *"Wait on building then live version, I need to do a bit more research"*. Not to be begun until he
says so. The plan below was written before that and he has not commented on it; what his research brings comes first.

**Asked (07:33):** *"There needs to be a live version of neobeat"*. Asked which kind, he chose (07:41) the one for performing: big
controls for scenes, mutes, levers, Jack and effects.

**The first drawing:** `pictures/neobeat-live-plan.jpg`. One screen, nothing in it opens a window, nothing in it can change the music for
good.

| Part | What it does | There already | New |
|---|---|---|---|
| Scenes | A to D for each Drums layer, the patterns of Layermax, the Sampler and the Matrixxxer in or out. What waits for its bar has an amber edge | Scenes start on the next bar | Now, Beat, Bar or 4 Bars, for everything on the screen |
| Lanes | The sixteen lanes, and five big ones: Kicks, Snares, Hats, Perc, Tones. A tap mutes, a held pad mutes only while it is held | The mutes | The groups, held mutes, mutes that wait for the bar |
| Effects | Held: the mix goes in. Let go: what is in there rings out | Bounce, Stretch, the halls and clouds, as chains | Being held and let go without a click; Loop (the last eighth, over and over) and Tape Stop |
| Levers | The eight levers as big faders. Each stays or springs back | The levers | Springing back |
| Jack | A pad to hold: up is denser, right is wilder | Jack, held from a key or its button | The pad |

**Claude's additions, for him to keep or drop:** *Hold back* (changes wait while it is held and land together), *Drop* (the kicks out for four
bars, back on the one), *Fill* (one bar), *Next* (another preset, loaded while this one plays, that takes over on a bar line without a gap).

**How it would be made.** A face of NeoBeat 3.1, not another plug-in: a LIVE button in the top line, and a set can open in it. Every set
opens in it as it is, there is one program to look after, and everything on the screen is something Ableton can already see (scenes,
mutes, levers and Jack are host parameters; the effects would become eight more). Every pad and fader takes a pad or knob of a
controller by touching both. About five hours of Claude's work, the Windows build included.

**For when he comes back to it** (not asked in the chat yet):

1. What will you play it with: the mouse, a touch screen, or a controller with pads and knobs, and which one?
2. Where does it run on stage: inside Ableton, or NeoBeat by itself?
3. One NeoBeat with a LIVE button (advised), or a plug-in of its own?
4. Are these the eight effects: Bounce, Stretch, Big Hall, Cloud, Loop, Low Cut, High Cut, Tape Stop?
5. Hold back, Drop, Fill and Next: yes or no to each?

---

## Handoff, 3 Dec - Batchcut: the learner port and the MATERIAL room (for the next chat)

**Where it stands.** `batchcut-3.0` at `d70e489`. Built and pushed, 27-28 Nov: the learner port, stages 1-7
(records further down: "Batchcut: generate pools of variants from any file"):
- **7a**: fit any sound (drop audio on MATERIAL, or Fit a pool sound) - four fits, learner-format files, pool.
- **7b**: breeding - Wander, Grow, Scratch, a strip of eight to hear and Keep.
- **MATERIAL out**: Save all, and a right-click menu to save one child or send it to KIT, KEYS or LOOPS.

The latest Windows download is Actions run 46069560742 (`e85d6c1`); everything above is in it. Only docs have
changed since.

**Waiting on the user - build nothing for these until answered:**
- How Scratch's shapes sound, and how wild REACH should be allowed to go.
- The right-click menu in real use (the tests cannot open it).
- Claude's four calls:
  - parents are what was kept, or else the loaded material, plus the fitted sound;
  - Grow runs 12 generations per press;
  - a sent child counts as kept;
  - KEYS is rebuilt on every send.
- Loop and KEYS presets in house and techno: not asked yet.

**New, 12 Dec:** the merge - MidiJaQ folded into Batchcut, a sampler, renamed at the end. Its structure is being
decided first (next section). Nothing built.

**New, 3 Dec:** ten plugin fixes, recorded in the next section with what the code does today and the questions
they leave. *"Dont build anything"* - waiting on the user like the items above.

**Open next** (from the to-do list the user asked for, 28 Nov; tables below):
- MATERIAL's own player (`nsr::Material`: Strike, Render 8 hits, Send through) lacks the 16-band dense noise. It
  must use the learner's fixed bands, `ml::bandEdges`, 60 Hz - 20 kHz.
- MidiJaQ: IDM Jack and MIDI export (specced); untested "send node to"; no shipped presets.
- Shared: loose pool sounds saved with the project; BassMono over the whole mix (both specced).
- NeoBeat: drag and drop: checked 23 Dec, and tested the way the system hands files over (`tools/HostTest.cpp`, section 24).

**Code map.**
- `Source/neobeat/shared/learner/` (Batchcut's tree only):
  - `Body2.h`: render; `PairPhasors` and `BandDecay` hold the speed-up.
  - `Loss2.h`: `FftPlan`, paired FFTs, transport zeros skipped.
  - `Grad2.h`, `Fit2.h`, `Analysis2.h`, `NumpyRandom.h`.
  - `FitJob.h`: `prepareClip`, `resample`, `FitJob`.
  - `MaterialFile.h`: learner-format JSON.
  - `Breed.h`: the five kinds of child, `scratchBody`, `Scorer`, and `BreedJob` (Wander, Grow, Scratch).
- `Source/app/Processor.*`: `fit*`, `breed*`, `breedSave`, `breedSendTo*`, `materialsDir()`.
- `Source/app/MaterialRoom.*`: `Strip`, `tileAction`, `showTileMenu`, Save all, the buttons.
- Tests:
  - `tools/test_learner.cpp`, stages 2-7b;
  - `tools/HostTest.cpp` sections 11, 11b and 11c, plus random-session cases 39 and 40;
  - `tools/Snapshot.cpp` shots 18-24.

**Testing in a fresh container.**
- *Reference data* is not in the repository. Connect the user's Learner folder (`D:\01TxtSamplerSounds\Learner`):
  - `MaterialLab\MaterialLab.zip`;
  - `Training\clips\impact\{pvc_pipe_01, can_12_01, tube_clank_01}.wav`;
  - `Training\targets\` (the same three names, `.json`).

  Unzip, then `pip install --break-system-packages jax soundfile scipy`, and build `/tmp/mlref/{pvc, tincan, tube}`
  as `tools/learner_ref/README.md` lists, using `engine_v3_materials` (about 15 minutes on two cores).
- *test_learner*:
  - Build: `g++ -std=c++17 -O2 -pthread -o test_learner tools/test_learner.cpp`.
  - Run: `./test_learner REF [CLIP.wav]`.
  - Options: `LEARNER_JOB=1` adds the whole-job checks; `LEARNER_BREED=OTHER_REF` adds stage 7b.
- *JUCE tools*:
  - `apt-get update`, then install `libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev
    libxext-dev libfreetype-dev libfontconfig1-dev`.
  - `cmake -B build -DBATCHCUT_LINUX_TOOLS=ON -DCMAKE_BUILD_TYPE=Release`, then build `BatchcutHostTest` and
    `BatchcutSnapshot` (about 25 minutes the first time).
  - Run under `xvfb-run -a`, several seeds before any push. `MARBELITE_MATERIALS_DIR` keeps the tests out of
    Documents.

**Ways of working learned here.**
- A commit marked `[skip ci]` builds nothing. A push without it builds the Windows download (about 20 minutes).
  This container cannot fetch the artifact, so give the user the run's link.
- `PROPOSED-FEATURES.md` stays identical on `batchcut-3.0`, `midijaq` and `neobeat-3.0`. Copy it to all three
  (`[skip ci]` on the other two) with git, from shallow fetches into worktrees; the GitHub contents API refuses
  writes. Push with `git -c push.negotiate=true`.
- MSVC will not let a lambda use a local constant it has not captured (C3493): put such constants at namespace
  scope.
- A popup menu cannot open on the test's virtual display, so tests call the action the menu calls.
- The room's timers lag the processor's: pump about 300 ms before checking a button's state.
- `dsp/MatrixFx.h` is shared with NeoBeat's tree: use it, do not change it.

**Findings to keep.**
- *A fit is partly a fit to its own noise draw:* the user's PVC material scores 0.67 on its own draw and about
  1.0 on others. Children are scored on draws that are never a fit's (seeds 2027 and 4049; fits use 11 and
  101).
- *Random steps do not improve on a fit.* Grow is a Gaussian step sized by the one-fifth rule plus five of the
  fit's own steps per child, and it climbs from elsewhere: tin can to PVC pipe, 11.4 to 2.6.
- *Refits differ by JAX build:* with 0.12.1 the learner did not land on its recorded losses (path dependence).

## NeoBeat: a layered interface - asked 17 Dec, *planned, nothing built*

**Asked (the user, 17 Dec, 14:33):** *"Neobeat needs a new interface to be more accessible and easy to understand"* -
modelled on samplers such as HALion and Falcon, built for layers of sound design, while staying a drum sequencer that
also works as a "wave sequencer" (sequences stacked and mapped across the keyboard). Open the plugin, pick the room
or browse presets; the chosen room opens with a readable side panel showing it as a layer. Fewer clicks than Falcon
and HALion; right-click menus as now; simple preset saving; an Omnisphere-deep, tagged browser. Asked for a plan, and
for examples and screenshots of plugins that match the architecture better.

**The plan:** [NeoBeat: a layered interface plan](https://claude.ai/artifact/S7BTgFg6Bnfn4AX3rUup1Z) (a doc, 17 Dec):
a preset as one level of layers (Drums, Layermax, Matrixxxer, Sampler) plus five whole-preset rooms (Key Map, FX, Mod,
Jack, Mix); a start screen; a five-region window (top bar, layer panel, room, inspector, keyboard strip); sequence
keys (fix N2); click budgets and right-click menus per object; one-click Save and the browser (fixes 7 and 8);
references (Phase Plant, Stylus RMX, Groove Agent 5, Arcade, Omnisphere, Falcon, HALion, wavestate); five build
phases at first; since 18 Dec, one release built in nine steps, each tested here (see below). Six questions at
first; since 18 Dec they are asked in the chat and recorded in the doc's "Open questions" (15 there now).

**Preset Design (the user, 18 Dec, 11:18):** *"Include a plan for something most plugins lack - an intelligent, creative
randomiser feature that can analyze a folder of drums and oneshots and build presets around them. For example, like
Stylus RMX, it can randomise pitch, sequence, and velocity 60x from a folder of 20 drum shots..."* - a "preset design"
button on the start screen leading to a preset editor room; feed in a folder, NeoBeat analyses it, and *"you have 10 new
presets that sound fresh and unique"*. Then: *"if the plugin asked what vibe you want like izotope mastering asks what you
want when mastering a song ... jungle, eclectic, dark, industrial, metallic, alien, then wires itself to fx and pitches
that deliver those moods, tagged and saved for you to further edit and play with."* Planned in the doc's new section
"Preset Design: ten presets from a folder of your sounds": built on the shared analyser (`SoundAnalysis.h`), the learner
and its kit chooser (`Learner.h`) and the chaos engine (`Chaos.h`); 60 candidates scored, the ten most different kept,
all ten saved and tagged; a table of vibe recipes; references XO, Atlas 2 and Ozone 12's Master Assistant added. Phase 5
of the build, about 12-18 hours; Jungle needs a new set of breakbeat patterns (the bank has none).

**Answered in the doc by the user (seen 18 Dec):** the layer-panel question ticked (read as: left, with the inspector on
the right); on one layer of each function at first: *"Test multilayers early, avoid waiting until later builds."* - so
several layers of a kind moved to phase 2, straight after the frame (presets 3, sequences on keys 4, Preset Design 5).

**Asked 18 Dec, 11:32 (the user), and what changed in the doc:**
- *"When the preset designer is done analyzing and presents its 60 candidates, it shows a row of sequences that I can
  play, rightclick to save, open it for further editing, or rate it."* - Preset Design now shows all 60 in a candidate
  row: click to play; right-click Save, Open, Rate (1-5, as the browser), More like this, Delete. The ten that score
  well and differ most go first, marked. Nothing saves until saved; open: whether the marked ten save by themselves.
- *"The examples for moods i gave are just examples, add more to that list based on my interests. I would love an aeon
  flux or drew nuemann inspired mood - named something else though that samples a sound in his style."* - eight vibes
  added to the recipe table: Neojaque, Detroit, Latex, Liquid, City, Splinter, Floppy, and **Contact** (working name),
  after Drew Neumann's Aeon Flux sound: two worlds that take turns, order and chaos, the chaotic one industrial with
  found sounds as instruments (his interview on Art of the Title). Contact only processes the user's own sounds.
- *"Ask the questions here from now on paste them in the chat"* - house rules updated; the doc keeps the list as a record.
- *"review the plan as if you're a senior dev at a plugin company and tell me where there are weaknesses"* - eleven
  points in the doc's "Review: where the plan is weak" (one release without checkpoints, no sound design yet, host
  automation with layers, old presets and the .NJQ format, shared code copied in three branches with Chaos.h already
  diverged, the unexplained DAW crash, CPU for layers, Preset Design's patterns, big folders, window size, click counts).
- *"Instead of builing in phases, I want you build at once, testing every step yourself, and give me a final product."* -
  the doc's "Building it: one release": seven steps (test tools, sound, frame, layers, presets, sequence keys, Preset
  Design), each tested here (the existing tests, renders of every factory preset compared, pluginval, a thread-checked
  stress test, screenshots), then one Windows build. About 50-70 hours before the sound work.
- *"But before building, we need to talk about some sound processes that will happen under the hood so that the plugin
  has it own tone and eq style that sounds unique out the gate"* - new doc section "Sound: to agree before building".
  The talk is next; nothing is built.

**Answered 18 Dec, 12:07 (the user), and recorded in the doc:**
- Window: *"I don't want a plugin that size. It should start the same aize as neobeat and be resizable."* - it starts
  at today's 1440 x 900 and resizes as now (720 x 450 to 2160 x 1350, fixed 16:10); no fit-to-screen. Proposed: a saved
  project reopens at the size it was left at (today the editor always opens at 1440 x 900).
- Preset Design: the ten best are marked and first in the row only, never saved by themselves (*changed 22 Dec: they
  save themselves*). The Neumann vibe is
  **Flux** and *"allow it to switch yes"* - it switches between order and chaos (in the chain, from a key or from a
  lever). All fourteen vibes stay and two can be combined. Tempo: each vibe suggests one; the user can set their own or
  follow Ableton. Batchcut: *"save the code for it, but dont implement it now"* - Preset Design's code goes in the
  shared folder; Batchcut gets no Preset Design in this release.
- The keyboard strip replaces the modulation dock, and *"in this new version, improve the functionality and
  responsiveness of the modulation dock"* - a Mod room step. Found in the code: each voice applies modulation every 32
  samples (`Engine.h`, `applyMod()`), with Tone, Drive, pan and level jumping to each value unsmoothed; the shell
  redraws at 30 Hz; dragging a mod tile onto a knob already routes it (`Knob::isInterestedInDragSource`).
- One Shot inside the Drums layer, and the key map split into a Sampler layer plus the Key Map room: yes.
- Sequence keys: *"On the bar, meaning wherever the bar is in ableton, is where the sequence starts. Transpose is an
  option, starts auto on"* - start on Ableton's next bar line; transpose on by default. Latch as the default is taken
  from N2 ("press a key anywhere and it plays continuously"), to confirm.
- Shared code in one place first: yes. Screenshots and clips after each step: yes, *"if needed, lets start a new
  session to maximize efficiency"*.
- Automation: eight controls, *"instead of calling them macros, use another term thats simple and design them so they
  they feel common sense"* - named **levers**: at the left end of the keyboard strip, where a keyboard's wheels sit;
  each named for what it moves (a new preset starts with Tone, Decay, Drive, Hollow, Tune, Space, Swing, Jack, each on
  every lane); touching one lights what it moves; right-click any control > Put on a lever; Ableton sees Lever 1-8;
  today's lane parameters stay for the first Drums layer so old automation keeps working.
- *"Material doesn't need to be in this, Stereoroom yes. Skins... forget about them for now"* - the Stereoroom is in,
  as a room of its own (the November decision that it is its own room), not a page of Mix.
- Sound: *"Anything that plays out of neobeat is shaped slightly by its own character, which we will design shortly."*
- The build is now nine steps: groundwork (shared code, test tools), sound, frame, layers, Mod room and levers,
  Stereoroom, presets (the .NJQ format versioned once, after the steps that change it), sequence keys, Preset Design.
  About 60-95 hours before the sound work.
- Still open, asked in the chat: making your own vibes; Latch by default; the levers' name and first eight; what felt
  slow or missing in the modulation dock.

**The sound engine (the user, 18 Dec, 12:26 and 12:29), and what the research found:**
- *"The sound engine will be based heavily on a few Airwindows effects that sound great. Hollow is not an automatic
  on. Its a knob on a lane that is off by default. You will research how airwindows works"*
- *"Airwindows busscolors4 ... Auto on in the signal chain (moderately, just enough to add coloration so 20% of its full
  wetness, on auto. there is a panel in the plugin next to master volume that has different tone modes steel, tube,
  punch, Halo, lush, and dark."*
- *"RiverFlux modeled bus compressor set on forward mode at 50% you will determine this without a test."*
- *"a mastering panel with a small eq set of knobs with character based on Airwindows stonefire that bring rich
  harmonics to the sound without audible distortion, unless the knobs are pushed to their limit."*
- *"Airwindows also has a transient designer, this is very important. Neobeat transients must be punchy and clear, with
  detail around them out the gate. Examine the mastering process of aphex twins albums and youll see what I mean. Also
  add a dispersor algorithm for transient shaping, thats editable inside the chain and auto off"*
- The chain, as drawn in the doc's Sound section: lanes (Hollow off by default) > kit bus > Colour (BussColors4, 20%
  wet, tone panel by Master) > bus compressor (forward mode, 50%) > transient designer (Airwindows Point, on, with a
  ceiling) > disperser (all-pass stack, off, edited in the chain) > mastering EQ (Stonefire + a harmonic stage tied to
  each band's boost) > master volume > peak control.
- Airwindows (source read 18 Dec from github.com/airwindows/airwindows, MIT licence, "Copyright (c) 2018 Chris
  Johnson"; 540 plugins, last commit 12 Dec 2026; docs from baconpaul/airwin2rack `res/awpdoc`, 545 files): per-sample
  double-precision loops; `overallscale` = sample rate / 44.1k; denormal guard with `fpd` noise; 32-bit floating-point
  dither at every plugin's output (NeoBeat applies it once, at the end of the chain). Ports keep his notice and are
  checked by null test against the original code.
- BussColors4: Color, Input Trim and Output Trim (+-18 dB), Dry/Wet. Eight consoles, named in the code's comments:
  Dark (Focusrite), Rock (SSL), Lush (Neve), Vibe (Elation), Holo (Precision 8), Punch (API), Steel (Calibre), Tube
  (Manley). sin() pre-saturation; a slow level follower and a short 'sag' average shift the coefficients of a 34-tap
  convolution (taps scaled by sample rate, up to 4.5x). The user's list leaves out Rock and Vibe and spells Holo "Halo".
- Point: Input Trim, Point (-1 to 1, 0 = dry), Reaction Speed; the gain is the ratio of a fast and a slow envelope
  follower; no gain limit of its own, so NeoBeat's version gets a ceiling.
- Stonefire: Air, Fire, Stone (0.5 = unity) and Range; Air3's predictive filter splits the top, a Kalman filter the
  bottom; no saturation of its own.
- Disperser: Kilohearts documents Disperser as a stack of all-pass filters (Amount = order, Frequency, Pinch = Q) with a
  flat frequency response; NeoBeat's is built from standard all-pass sections.
- RiverFlux: not an Airwindows plugin and not found on the web; asked. If it is NeoBeat's own: feed-forward, 50% wet,
  built on Airwindows Logical4 (a classic 2-buss compressor). Peak control candidate: Airwindows ClipOnly2 (touches only
  samples that clip).
- Aphex Twin: Syro mastered by Mandy Parnell (Black Saloon); he cut 12-inch records at The Exchange; her notes on sharp
  snares and vinyl, and stereo bass partly mono. Dynamic Range Database: Syro DR6 (tracks DR3-DR13), Collapse EP DR6,
  Richard D. James Album DR7.
- Estimate: the sound engine about 17-27 hours; the whole build about 77-122 hours.

**Answered 18 Dec, 12:51 (the user):** *"Forget riverflux, just use the compressor from airwindows but the most relevant
one for the job"* - Logical4 at 50% wet (made for the 2-buss; transparent below 2:1). *"Tone can keep all modes"* - all
eight. *"Any fx on a lane need to be knobbed so I can turn it on or off and control the amount. This leads to the
problem of sounds having a fx which i cant see or control."* - and for the character stage: *"same answer, and it
should be off by default"*. The transient designer: *"As a knob on each lane"* (as well as on the mix). Peak control:
*"airwindows"* - ClipOnly2. *"Start the preparation to migrate this to a fresh chat where the build will be initiated
from"* - the handoff at the top of this file.

**Answered 18 Dec, 12:59 (the user):** *"1. Lets start with default vibes already outlined 2. No. Lifting jey means
stop 3. Yes. 4. You already solved that problem. 5. Keep it 6. Eliminate it coming with its own room, too much
processing on cpu. Keep it simple."* - in order: no user-made vibes yet; sequence keys held by default; the levers'
name and first eight confirmed; the modulation dock's fix is the smoothing; factory kits keep their saved Hollow; a
MaterialLab sound no longer brings its own room.

**Re-estimated 18 Dec, 13:12 (the user):** *"I think your working hours overestimate. Give me a more accurate estimate
of how long it should be"*. The first estimate (77-122 hours) was pitched at a human developer's pace. The commit
history shows the real one: 100 code commits from 3 to 28 Nov added about 107,000 lines. The two longest sessions that
can be timed: 20 Nov, 14:45-21:14, about 12,500 net lines (the rooms moved into the shared tree and MidiJaQ rebuilt
with seven rooms); 27 Nov, 14:57-22:20, about 7,000 (the Batchcut learner port). That is about 1,000-1,900 lines an
hour, more for interface work, less for engine work; a session's timed span starts at its first commit, so the real
rate is a little lower. The build adds about 20,000-30,000 lines; with the extra testing in this plan (null tests,
preset renders, pluginval, screenshots) and compiling on this machine's two cores, that gives about 20-35 hours of
working time. Per step: groundwork 2-3, sound 3-5, frame 3-5, layers 2-4, Mod room and levers 1.5-3, Stereoroom
1-2.5, presets 2-3.5, sequence keys 1-1.5, Preset Design 3-5, the release build 0.5-1.5. Not included: the user's
listening between steps, and Windows builds (about 20 minutes each). Steps 4 and 9 change the engine and carry the
most risk of running over.

**Renamed (the user, 18 Dec, 11:10):** the plan's Keys room is **Key Map**, its name in NeoBeat today - *"Lets change
the name to not confuse it, because it sounds as if its meant for something more in the realm of midijaq."* KEYS stays
the name of Batchcut's instrument room (Tuned, Resonator, Chops; .NJQi), which is closer to the plan's Sampler layer.
Changed in the plan's text and both drawings.

## NeoBeat fixes - asked 16 and 17 Dec, *found and tested, nothing built*

### N1. A filter and a reverb on lanes with every effect off (tested 17 Dec)

**Asked (the user, 16 Dec, 11:50):** *"some presets open with a wierd reverb that I cant figure out how to remove."*

**Found (`neobeat-3.0` at `85da45d`):** NeoBeat has three rooms built into its sounds that no control reaches. Each lane's
settings (`nb::PadSettings`, `Engine.h`) carry `place`, `space`, `body`, `fat` and `character`, but the plugin never
sets them (`readParameters` and `padSettingsNow`, `PluginProcessor.cpp`), so every lane plays its sound's defaults:
1. **MaterialLab sounds go through a convolved room.** Clank, Tube Clank, Hollow Pan, Tin Can, PVC Pipe, Bucket,
   Basketball and their variations default to MaterialLab place 1, "calibrated" (`Library.h`, `MaterialSpace.h`): a
   6 m room, RT60 1.4 s, 30% wet, on a shared bus. Basketball, Basketball soft and Hollow Pan bigger take place 2,
   "close and dry" (12% wet). The stock kit "MaterialLab" has these on 14 of its 16 lanes; any lane given a
   MaterialLab sound gets the same.
2. **Every other sound, your own samples included, gets NeoBeat's short room** (early reflections, `ls::EarlyReflections`)
   at the sound's default Space: 0.2 to 0.3 for stock sounds, 0.2 for samples (`Engine.h`). The Space macro has no
   knob.
3. **Some voice patches carry a room of their own** (`roomLevel = 0.22` in `PatchData.h`).

Pattern presets choose no kit, so the room comes with the lanes' sounds, not with the pattern. A visible effect can
also add a tail (Bounce Delay's SPACE page and its ROOM knob, a Matrixxxer One Shot cell, a BANDS send), but those
have controls.

**Proposed:** a ROOM control per lane: Off, NeoBeat's short room with its amount, or one of the eight MaterialLab
places (mono and dry, calibrated, close and dry, far away, small room, large hall, narrow, hyper-wide). It is saved
with the project and in the .NJQ (`Njq.h`, shared by all three plugins), so a preset opens as it was saved.
*Open:* should a new lane start dry, or with its sound's own room as now? And which presets did it happen on (to
check against case 1 or 2)?

**Asked again, in detail (the user, 17 Dec, 10:06):** *"Some presets open with a weird filter or reverby sound on them
for no apparent reason, even when the FX is completely off. For example, I put a raw kick sample into the plugin and
it sounded completely washed out and filtered when played in the plugin."* - and: test it.

**Tested 17 Dec** (`tools`-style harness outside the repository, `/home/claude/nbtest/kick_test.cpp`, built against
`neobeat-3.0` at `85da45d`'s engine headers; analysis `compare.py`). A raw kick is put on a lane exactly as the plugin
does after a drop (`setPadSample`, then `matchLevel`), the lane's other knobs left as the stock kit set them, every
effect off (no Bounce, Friction, BANDS, Matrixxxer, Jack), and rendered through the engine's output (lane, master,
kit-bus glue, safety knee). Two test kicks at 44.1 kHz in a 48 kHz session: a soft one and a hard one with a bright
beater click. Band changes are at equal energy, so they show the balance, not the level. The hard kick:

| Render | Attack (crest) | Rings to -60 dB | After the kick ends | 250-500 Hz | 1-2 kHz | 8-16 kHz | above 16 kHz |
|---|---|---|---|---|---|---|---|
| The kick itself | 13.8 dB | 0.60 s | nothing | | | | |
| Lane 1, as dropped | 11.3 dB | 0.66 s | a tail at -44 dB | +3.8 dB | -0.9 dB | -3.5 dB | -5.4 dB |
| **Lane 2, as dropped (Hollow 100%)** | **8.7 dB** | 0.63 s | a tail at -54 dB | **+12.4 dB** | **+10.5 dB** | **-11.4 dB** | **-31.1 dB** |
| Lane 1, character stage off | 12.5 dB | 0.60 s | nothing | -0.2 dB | -0.1 dB | -2.4 dB | -4.3 dB |
| Lane 1, character stage and glue off | 13.1 dB | 0.60 s | nothing | +0.1 dB | 0.0 dB | -2.1 dB | -4.0 dB |

One stage off at a time, on lane 1: the body (below) makes the 250-500 Hz bump and the ring (without it the tail
falls to -86 dB); the fat drive takes 1.7 dB off the attack; the short room changes almost nothing on a kick (it is
high-passed at 240 Hz); the glue takes about 0.4 dB off the attack.

**The causes, in order of how much they change a raw sample:**
1. **A dropped sample keeps the lane's Hollow.** `setPadSample` changes the sound and nothing else, so a sample takes
   over whatever Hollow the stock sound had. The stock "Rubber City" kit (whose lanes are the parameter defaults)
   starts lanes 2, 4, 7, 13, 14, 15 and 16 at **Hollow 100%**: their Round 6 sounds default to it (`defaultHollow =
   1.0`, `Library.h`). At 100% the dry sample is silent and all of it goes through the sample hollow chain
   (`Engine.h`: resonators at 130.8 Hz with feedback 0.82, inversion, and a low-pass sweeping from 10 kHz down to 3
   kHz). That is the "completely washed out and filtered" kick: lane 2 in the table. The HOLLOW knob in the lane
   inspector removes it, but nothing shows it is on when a sample arrives, and a preset saved from NeoBeat keeps it.
2. **A character stage on every lane, with no control.** For a sample: Body 0.35 (a resonant body tuned to 130.8 Hz,
   ringing 0.25 s, spread in stereo), Fat 0.35 (the mid driven into a clipper, past the first 2 ms), Space 0.2 (the
   short room). It is NeoBeat's voicing for its stock sounds (the depth and fatness asked for after build 1), applied
   to samples too. On a kick: boxy at 250-500 Hz, a ring after the kick ends (the "reverby" part), a flatter attack,
   duller highs.
3. **The master glue:** compression and saturation on the whole kit (`KitBus`, amount 0.4), no control. Small.
4. **Sample-rate conversion by linear interpolation** (`renderSample`, `Sources.h`): a 44.1 kHz sample in a 48 kHz
   project loses about 2 dB at 8-16 kHz and 4 dB above 16 kHz, even on a clean lane. A 48 kHz sample loses nothing.
5. **MaterialLab sounds' convolved room** (above, case 1) - for the stock MaterialLab sounds, not samples.

**Built 18 Dec, in step 2** (see "Step 2, done 18 Dec" at the top): every fix below, the glue replaced by the sound
chain's bus compressor and ROOM by each lane's Place menu.

**Proposed fixes (as proposed 17 Dec):** a dropped sample resets its lane to neutral (Hollow 0, Tone 0, Drive 0, Decay x1,
Evolve as is); the character stage off for samples unless asked for, with BODY, FAT and SPACE knobs per lane (or one
CHARACTER switch) saved in the project and the .NJQ; a ROOM control (above); the glue as a master knob; a band-limited
resampler for samples whose rate differs from the session's. *Open:* raw samples raw by default - yes? And knobs for
the character stage, or a single on/off?

### N2. A key that starts the drum sequence and keeps it playing - asked 17 Dec, *proposed, open question*

**Asked (the user, 17 Dec, 10:26):** *"I would like layermaxx to include a setting that allows me to map the drum
sequence as to press a key anywhere and it plays continuously. currently, it seems that this setting isnt
selectable."*

**What exists (`neobeat-3.0` at `85da45d`):**
- *The HOST / KEY / PADS switch* above the sequencer (`mode`; `Workstation.h`). In KEY, a held key from C3 (note 60)
  up plays the whole drum sequence, transposed by the key, from its start (or at the host's position while the host
  plays), and it stops when the last key is let go. Keys below C3 still play single lanes. The switch does set the
  mode (`setParam` converts the choice correctly).
- *The KEY MAP room.* A zone can play "A Layermax pattern (while held)" (`ZoneSource::GridPattern`): a key in the
  zone starts that Layermax pattern, and its release stops it. No zone can play the drum sequence.
- *Layermax itself* has no key setting; PLAY runs its current pattern.
- So nothing keeps playing once the key is let go, and no setting makes every key start it.

**Proposed:** a KEY START setting in Layermax - Off, Held (plays while a key is down) or Latch (a key starts it and it
keeps playing until a key is pressed again, or the transport stops); what it starts - the drum sequence, the current
Layermax pattern, or both in step; which keys - every key, or a range; and transpose by the key, on or off (on, a
drum sequence shifts every lane's pitch). *Open:* which sequence; latch or held; transposed or not; whether it starts
at once from step 1 or on the next beat in time with Ableton; and what stops it.

## The merge: Batchcut absorbs MidiJaQ - asked 12 Dec, *structure being decided, nothing built*

**Asked (the user, 12 Dec, 10:01-10:52):** *"Batchcut needs a complete makeover"* - *"compact midijaq into batchcut and
make it one cohesive plugin instead of two, then rename batchcut but only at the very end. Batchcut keeps all its
features and absorbs midijaqs as well. It also becomes a sampler plugin."* Then: *"Lets first decide how the plugin
should be restructured."* This replaces the November plan in which MidiJaQ inherited CUT, LOOPS and KEYS and stayed a
plugin of its own.

**What the two plugins have today** (`batchcut-3.0` at `4c3a4ba`, `midijaq` at `c64f312`):

| | Batchcut | MidiJaQ |
|---|---|---|
| Rooms | Cut, Kit, Loops, Keys, Material | CUT, LOOPS, KEYS, MAP, MOD, JACK, STEREOROOM |
| CUT | the full one: drawable spectrogram, Detect / Events / Layers / Export, and **FOLDERS as a fifth tab inside CUT's side panel** | a lighter CUT of its own: files in, detector, pool (`CutRoom.h` says the spectrogram "belongs to Batchcut") |
| LOOPS, KEYS | shared code (`neobeat/shared/rooms`) | the same shared code |
| Only here | KIT (kits and patterns, .NJQ for NeoBeat), MATERIAL (fitting, breeding), recording its input | MAP (one grid for loops and keys), MOD (the Orb: eight corners, a stack of four live effects per part), JACK (IDM Jack, ROLL), STEREOROOM (placement, RoomVerb depth, BassMono), the knob randomiser |
| Plays | one room's sound at a time | **four parts at once**, each with its own instrument, effect stack, place in the Stereoroom and MIDI channel |
| In Ableton | **an audio effect** (`IS_SYNTH FALSE`) with an audio input, which is how it records the track | **an instrument** (`IS_SYNTH TRUE`), no audio input |
| Under the hood, unused by the interface | | the old line engine: JAQ, DIALECT and TRAFFIC, a 128-slot song of four lines with a chord track (`Session.h`, `Jaq.h`), still compiled in though its Sting-style interface was dropped in November |

MidiJaQ's own code is about 6,000 lines (`Source/app`, `Source/core`); everything else it uses is the shared tree
Batchcut already carries.

**Proposed structure (Claude, 12 Dec, for the user to decide):** nine rooms in the order sounds travel, in three
groups shown on one row, so every room stays one click away:

| Group | Rooms | What happens there |
|---|---|---|
| SOUNDS | CUT, MATERIAL | sounds come in: cut from recordings (Batchcut's full CUT; MidiJaQ's lighter one retired), or fitted and bred. Both fill the one pool |
| INSTRUMENTS | KIT, LOOPS, KEYS | the pool becomes something playable: a kit with its pattern (.NJQ for NeoBeat, .NJQi), loops of chops, a sampler across the keys |
| PLAY | MAP, MOD, JACK, STEREOROOM | how the instruments play together in the DAW: sequenced, modulated, seized, placed |

Across the top, in every room: the console (opens the preset window, standard 7), tempo and swing, undo and redo, and
a settings button. Settings holds FOLDERS, moved out of CUT's side panel (which may be why folders were missed, fix 3).

Alternatives: the nine rooms in one undivided row; two halves, MAKE (CUT, MATERIAL, KIT, LOOPS, KEYS) and PLAY (MAP,
MOD, JACK, STEREOROOM), which keeps the old Batchcut and MidiJaQ split inside one window; or groups as tabs with
their rooms under them (one more click per room).

**Superseded the same morning by the user's own structure (10:56):** *"Upon opening, there should be a blank screen and
options to use each room dedicated to a specific function. Kit (lite version of neobeat), Loops, Material lab, Keys,
Sampler, Etc. When you select an option, the interface shows the room, allows you to import a sample, and on the right
hand corner, the tab is shown as a layer, and you can add more layers of different functions as you like. Polish this
idea."*

**Polished (Claude, 12 Dec, for the user to settle):**
- *The start screen.* Blank but for one tile per function, each with a line on what it is for: KIT (a lite NeoBeat:
  lanes, a kit, an editable pattern, .NJQ out), LOOPS, KEYS, SAMPLER, MATERIAL LAB, and CUT (a recording into
  one-shots - Batchcut's original job, still a start of its own). Above them the console, so a saved preset opens
  from the first screen too. A file dropped on a tile starts that function with it.
- *A layer is one function with its own sounds.* Choosing a tile makes layer 1 and shows its room, with one import
  well that is the same in every room (drop or browse, opening in the chosen default folder, fix 3). A long recording
  dropped in goes through CUT first and comes back as sounds.
- *The layer stack, top right.* One card per layer: its function, its sound's name, mute, solo, level. Click a card
  to show that layer's room; drag to reorder; right-click to duplicate, rename, delete, or save the layer on its own
  (.NJQi; KIT also .NJQ for NeoBeat - fixes 9 and 10). **+ Layer** opens the same tiles small. Several layers of one
  function are allowed (two KEYS layers, say).
- *Layers play together.* All layers answer the same keys by default - a stack, as in Omnisphere's layers or an
  Ableton rack. Each can be narrowed to a key range, a velocity range or a MIDI channel, which gives splits and
  separate parts. This is MidiJaQ's four parts generalised (decision 2 below).
- *Rooms that act on the whole stack are not layers.* MAP (sequence the layers together), MOD (the Orb), JACK
  (seize every layer) and STEREOROOM (every layer, and every chop, as a node) sit under the stack as ALL LAYERS, each
  opening as a room like the layers do.
- *What is saved.* The whole stack - layers, their sounds and the ALL LAYERS rooms - is the plugin's preset, opened
  and browsed from the console (standards 7 and 8). A layer alone saves and loads as above.

**Open on the polish:** how many layers at most (MidiJaQ plays four parts; each layer costs voices and CPU); how
SAMPLER differs from KEYS (proposed: KEYS builds an instrument from many pool sounds by itself, as now; SAMPLER is the
hands-on one - one sound or a hand-made multisample, with zones, loop points, envelopes and a filter); whether all
layers draw on one shared pool (as today) or each keeps its own sounds; whether MATERIAL LAB as a layer also plays
its material from the keys (a physical-model instrument) as well as fitting and breeding.

**Decisions the structure needs:**
1. *Instrument or effect.* A sampler belongs in Ableton's instrument slot, as MidiJaQ is. Batchcut is an audio
   effect today because it records the track it sits on. As an instrument it can still record, from a sidechain
   input picked in Ableton. Or one codebase builds two plugins, an instrument and an effect.
2. *What plays from MIDI.* MidiJaQ's four parts (each its own instrument, effects, place and MIDI channel) extended
   to every instrument room, so a part can hold a kit, a loop or a keys instrument - or one instrument at a time, as
   Batchcut plays now.
3. *The old line engine.* Kept as a MAP mode, or left behind with MidiJaQ.
4. *Sampler scope* (asked 12 Dec, open): one sample across the keys (as Simpler), or zones, velocity layers and round
   robins (as Kontakt or EXS); loop points, envelopes and a filter per sound. KEYS is the room it grows from: today
   Tuned, Resonator and Chops modes, sustain As recorded, Loop or Hold.

**Also open from 12 Dec:** MidiJaQ's mini edition; the standalone app alongside the VST3; the `midijaq` branch after
the merge; whether the ten plugin fixes of 3 Dec join the merge plan. **Rename:** at the very end.

## Plugin fixes - asked 3 Dec, *proposed, nothing built*

**Asked (the user, 3 Dec, 07:22):** *"Dont build anything, new items"* - ten fixes, numbered here in the order given.
Batchcut's come first. Four are to become standards for every plugin, existing and future. What the code does today
is read from `batchcut-3.0` at `4c3a4ba` and `neobeat-3.0` at `85da45d`.

**The four standards:**

| Standard | First in | Status |
|---|---|---|
| Automatic file numbering (1) | Batchcut, every room | proposed |
| Default folders chosen in settings (3) | Batchcut | proposed, open question |
| A preset window, not a dropdown, opened from the console (7) | NeoBeat | proposed, open question |
| Hover audition with room to move, that cannot crash the host (8) | NeoBeat | proposed |

### 1. Automatic file numbering - Batchcut, every room; then every plugin

*Asked:* saving under a name that is already taken adds 01, 02, 03 instead, to save time and so that a saved file
cannot be overwritten by accident.

*Today:* KIT's, LOOPS' and KEYS' save dialogs open on the plain name and ask before overwriting. Where Batchcut
already avoids overwriting, it numbers three ways: LOOPS presets and MATERIAL's WAVs as `name (2)`, LOOPS' WAVs as
`name2`.

*Proposed:* one rule in a shared header, used by every save: a taken name becomes the next free number, both as the
name the dialog opens on and when a taken name is chosen in the dialog. The three existing forms change to it.

*Open:* the exact form - the first save keeps its name, the second is `name 01`, then `name 02`? Is overwriting ever
wanted (saving over the preset that is loaded)?

### 2. Clear and Clear all in LOOPS and KEYS - Batchcut

*Asked:* the left panel's Clear and Clear all, today only in CUT and KIT, in LOOPS and KEYS too.

*Today:* CUT's file list has Remove and Clear all; KIT's pool has Clear all. LOOPS and KEYS each have a "Clear all",
but it empties the layers or the instrument, not the left list. Their left lists are not lists of their own: they
show the shared pool, grouped (Everything, by file, by family).

*So:* Clear all there empties the same pool KIT shows (as KIT's does), and Clear takes the selected group's sounds out
of it. The existing buttons would be renamed so two "Clear all" never sit in one room (for example "Clear layers"
and "Clear zones", as KIT has "Clear lanes"). *Open:* is reaching the shared pool from LOOPS and KEYS what is wanted?

### 3. Default folders - Batchcut; then every plugin

*Asked:* Batchcut "still automatically goes to its own preselected folder when saving and [loading] presets across
all rooms", which the user had asked to stop. Wanted: an option in settings to choose the default folders, so a
save or load does not mean scrolling through the drive each time.

*Today:* Batchcut has a FOLDERS tab (the shared panel, `FoldersUi.h`, one settings file for all three plugins) with
four assigned folders: WAV, MIDI, .NJQ, .NJQi. KIT's, LOOPS' and KEYS' save dialogs open in them. It does not reach:
- *Loading and importing.* No assigned folder: CUT's Add files and Add folder always open in Music; the other rooms'
  imports open where the last import was.
- *MATERIAL.* Material files always go to `Documents/Marbelite/Materials`; its Folder button opens Documents.
- *LOOPS presets* (`.njqloop`): always `<.NJQ folder>/Loops`, with no dialog.
- *CUT's one-shot export:* a folder of its own, kept per project.
- **A defect found while reading:** KEYS' preset bar lists `.njqi` files from the **.NJQ** folder, but KEYS saves them
  to the **.NJQi** folder (`KeysRoomUi.cpp`). Saved instruments do not show in KEYS' preset bar unless the two
  folders are the same.

*Proposed:* the FOLDERS panel covers every kind of file Batchcut saves or opens, MATERIAL's files and LOOPS presets
included, and every save and open dialog starts in its kind's folder. Nothing opens in a fixed folder. The panel is
shared, so NeoBeat and MidiJaQ get it through the same header.

*Open:* which save or load went to the wrong place - was the FOLDERS tab used, or was it one of the gaps above? Should
opening a kind of file use the same folder as saving it, or a folder of its own?

### 4. Make and edit sequences in KIT - Batchcut

*Asked:* KIT's sequences cannot be edited, so NeoBeat presets made there must use the stock ones. Wanted: make new
sequences and edit existing ones by hand.

*Today:* KIT plays and saves one of the 144 built-in patterns (`PatternBank.h`, read only), picked in a dropdown with
< and >. KIT has no step grid; LOOPS has a layer grid of its own.

*Open:* how far the editor goes - steps on and off per lane, or also velocity, accents, rolls and nudge as in
NeoBeat's sequencer? How many bars? Is an edited sequence kept only inside the .NJQ it is saved with, or also as a
user pattern in KIT's list?

### 5. Send to MATERIAL from CUT and KIT - Batchcut

*Asked:* CUT's right-click on a slice offers Send to MATERIAL beside the export; KIT offers it for single hits.

*Today:* CUT's slice menu (`Display.cpp`) has Play, Export it, Delete, Find more like this, Back to the detected end,
and Export its group. KIT's pool and lane menus have no send. MATERIAL fits a pool sound only by picking it in its own
list and pressing Fit.

*Proposed:* Send to MATERIAL in CUT's slice menu and in KIT's pool and lane menus (a lane sends the sound it holds).
What is sent lands in MATERIAL's new left panel (6).

### 6. MATERIAL's left panel holds sounds waiting to be fitted - Batchcut

*Asked:* a place on the left where samples sit before they are analysed, as in CUT. For example: right-click a snare
in KIT, send it to MATERIAL, it appears in the left panel; click it, it is processed, and breeding goes on from it.

*Today:* MATERIAL's left column is a folder's list of material files, with Folder and < >. A sound is fitted by
dropping a file on the room, or by picking a pool sound and pressing Fit.

*Proposed:* the left panel lists the sounds sent or dropped there, as CUT lists files (with Remove and Clear all).
Clicking one fits it (four fits, as now) and loads the closest, ready for Wander, Grow and Scratch. *Open:* where the
list of material files goes - a second part of the same panel, or behind a tab?

### 7. NeoBeat's preset window - NeoBeat now; then every plugin

*Asked:* *"an omnisphere style preset menu with genres and hashtags"*. What was built on 27 Nov (the preset bar) is a
dropdown that shows only the stock patterns, with no genres and no hashtags.
- The KIT / FILE button goes. The console in the header (preset name, BPM, swing) becomes clickable and opens a clean
  window - *"NOT A DROPDOWN"*.
- In it, the presets can be ordered alphabetically, by genre, by BPM, by user or stock.
- The pattern preset menu stays in the KIT room's top left, but opens as a small window, with hover audition.
- The kit menu in the KIT room (top, right of centre) goes: it is not used, and the console's window replaces it.

*Today (`neobeat-3.0`):* the console is the header's `lcd` (`Shell.cpp`). KIT / FILE (`kitMenu`) holds My sequences,
Load, Save as, Make this a default sequence, Start with the stock pattern again, Preset folder, Import a folder of
samples, Export the pattern as WAV and MIDI, and MIDI out. The kit menu is `kitBox` in `KitRoom.cpp` ("KIT | name",
the stock kits). Stock patterns already carry a family that can serve as their genre: Swingbeat, Hard Swing, Go-Go
Bounce, Triplet Roll, Metal Silk, House, Techno. A .NJQ file carries a name, an author and a tempo, but no genre and
no tags; adding them changes `Njq.h`, which all three plugins share.

*Open:* where KIT / FILE's other items go once the button is gone (import a folder, export WAV and MIDI, the default
sequence, the preset folder - and MIDI out, which the November decisions dropped); how a user preset gets its genre
and hashtags - typed when saving, edited in the window, or both; and whether the stock kits are listed in the
console's window, since it replaces the kit menu.

### 8. Hover audition: room to move, and no crash - NeoBeat now; then every plugin

*Asked:* auditioning presets crashed the DAW once: the plugin could not switch presets as fast as the mouse moved
over them. Both new windows need enough space to move around in without auditioning by accident.

*Today:* the preset bar's list (`PresetBar.cpp`, `hoverRow`) loads a preset the moment the mouse enters its row, with
no delay, so a sweep across the list loads every row it crosses. Each pattern load also sends tempo and swing to
the host as parameter changes (`setValueNotifyingHost`) and restarts the audition transport. The pattern itself
changes without locks. The crash's cause is not proven without the host's crash report.

*Proposed, with the spacing:* audition only once the mouse rests on a row (about a quarter of a second); only the
latest hover is ever loaded, never a queue of them; while browsing, tempo and swing change without telling the host,
and are sent once on a click. Before any build, a host test that sweeps the list as fast as mouse moves arrive.

*Open:* is the host's crash report from that time still there? It would name the thread that crashed.

### 9. LOOPS saves as .NJQi - Batchcut (MidiJaQ opens both)

*Asked:* LOOPS saves in .NJQi, so loops can be told apart in MidiJaQ. As .NJQ they mix in with NeoBeat's presets,
melodic loops included, though .NJQi exists to prevent exactly that. MidiJaQ goes on opening both .NJQ and .NJQi.
(The request's "njqiz1" is read as .NJQi.)

*Today:* LOOPS' .NJQ button writes a NeoBeat file (up to 16 chops as lanes, the loop as a pattern) to the .NJQ folder;
its own presets are `.njqloop`. An .NJQi (`NjqInstrument.h`) holds an instrument only: sounds on keys (tuned,
resonator or chops mode) and how they play. It has no pattern.

*So:* a loop in an .NJQi needs its pattern added to the file (a second part in the same zip), and MidiJaQ taught to
read it. *Open:* does LOOPS keep a .NJQ button for NeoBeat beside the new .NJQi? In MidiJaQ, does a loop .NJQi open in
LOOPS (the pattern plays its chops), in KEYS (the chops on keys), or both?

### 10. KIT saves as .NJQi as well - Batchcut

*Asked:* Save .NJQi next to Save .NJQ in KIT. Some KIT patterns would make good instruments, and both formats make
Batchcut a more flexible preset maker for NeoBeat and MidiJaQ.

*Open:* what the instrument plays in MidiJaQ - each lane's sound on a key of its own (as KEYS' Chops mode), the whole
pattern started from a key and transposed by it, or both? The answer decides the same pattern part as 9.

## New this session

### IDM Jack — NeoBeat and MidiJaQ, later JaqRack. Not Batchcut — *built in NeoBeat for testing, 27 Nov; MidiJaQ next*

*How each item below was built, what was left out and why: [`DECISIONS.md`](DECISIONS.md), "27 November 2026 — the test build".*

*Scope and the settings list were set on the evening of 26 Nov; everything else in this section is
the earlier spec and stands.* Seven settings approved: seizure targets with a never-list, density,
extremity, repeat probability, lattice division, self-randomise with a depth control, and recovery.
In NeoBeat the targets are **per pad** — choosing a pad puts all of its parameters in.

A glitch mode that stays rhythmic. Reference points: Autechre, Aphex Twin.

**Purpose, as stated:** generative chaos with motifs, to be recorded in session and used in
production. This is a **sound-design and capture tool, not a composition tool** — the goal is not
that any given bar is "good", but that long takes yield material worth keeping. That changes what
matters: variety over minutes, and recurring figures, rather than per-bar musicality.

**The lattice is the core mechanism.** Glitch events snap to a **16th-triplet swung grid** — six
per beat, twenty-four per bar, swing displacement applied within triplet groupings. The grid is
**invisible**: not drawn, not editable, not something events are placed on by hand. Events can
only land on it, so randomness decides *whether* and *how much*, never *where*. That constraint is
what keeps the result rhythmic rather than broken.

**Resolved:**
- **Overlay or replace — both, as a toggle.** Either keep the written pattern and glitch over it,
  or clear it and run on kit sounds alone.
- **Source — everything in the kit.** Any lane is fair game; a burst picks from the whole kit.

**Behaviour:**
- A density amount sets the chance a burst fires at each lattice position
- A burst **retriggers rapidly**, subdividing the lattice
- **FX run off the same seed and the same grid**, so a parameter jump lands on the same instant as
  a retrigger rather than smearing across it
- One seed per window, with a probability the next window reuses it — bar-level coherence, and a
  passage that can be kept

**Motifs need a memory, not just a seed.** Per-position randomness produces texture, not motifs.
Proposed mechanism: a **figure buffer**. When a burst fires, store what it was — which lanes, which
lattice positions, how many retriggers. With some probability a later burst replays a stored figure
instead of generating a new one, optionally varied. A few slots gives recurring shapes; many
approaches pure texture. This is also what keeps a long take from drifting into uniform noise,
which matters when the output is being recorded rather than listened to once.

**Per-hit parameter chaos.** The mode also randomises each sound's own parameters, fast: pitch up
and down, drive, "hollowed" (a narrowing — comb, bandpass or formant; exact mapping still to pick).
This is what separates the mode from an ordinary stutter effect, where repeats are identical and
therefore mechanical. Each repeat in a burst gets its own parameter offsets.

**The revert requirement makes this non-destructive by necessity.** Chaos exists while the control
is held and stops the instant it is released, returning to whatever was playing. That means the
parameter randomisation **must be an overlay applied at playback — per-hit offsets layered over the
stored values, never written back to them.** Written back, releasing the control would leave every
sound in the kit scrambled. Worth stating because it is cheap to get right at design time and
expensive afterwards.

**Performance:** several modes, of which the primary is **held** — chaos while the control is on,
instant return to the original pattern when off. A latch and a per-bar probability are variants of
the same engine.

**Capture:** in Ableton. No WAV export needed from the plugin.

**Consequence for the figure buffer:** a stored figure should store its parameter moves alongside
its lanes and positions. A motif recurring with different pitch and drive each time is not
recognisable as the same motif.

### Interiority — a deliberate anti-externalisation processor — *proposed, both plugins*

From practice-led research into SOPHIE's sound design (c. 2020): the metallic sounds carry a very
slight delay between left and right, a couple of milliseconds, **continuously modulated by LFOs**.
The result is not a sound placed somewhere around the listener but one that seems to be *inside*
them - spatiality with effectively zero distance.

**Why that works, in numbers.** The largest inter-aural time difference a real head can produce is
about **690 microseconds** - the transit time around the skull. A 2 ms inter-channel delay is some
three times larger than any physically possible ITD, so there is no direction it can be mapped to.
It also sits above the summing-localisation region (below ~1 ms, where a delay reads as a
direction) and below the echo threshold (~30-40 ms, where it separates into a discrete repeat).
What remains is a fused image with no location. With no matching level difference, no pinna cue
and no room reflections to support externalisation, the percept defaults to intracranial - the
documented "inside-the-head locatedness" that untreated headphone audio produces. Modulating the
delay means localisation never gets the stable window it needs to settle.

**A second consequence of the same process.** Modulating a delay line resamples it, so one channel
gets a micro pitch shift the other does not. That is a continuously varying detuning between
channels - a comb filter whose notches are moving. On harmonically dense metallic material this
does much of the timbral work. The spatial effect and the metallic sheen come out of one mechanism.

**This is the inverse of what the Stereoroom currently does.** Equal-power pan, mid/side width and
the RoomVerb depth are all externalising cues; they put a sound outside the listener. Nothing in
the Neosystem currently pushes the other way.

**Proposed:** a per-node inter-channel delay in the 0.5-5 ms range, LFO-modulated in rate and
depth, available alongside the existing placement rather than replacing it. Pairs naturally with
the MATERIAL engine, since metallic modal sounds are exactly the material the moving comb acts on.

**Related but distinct:** stereo phaser with cross-channel feedback reaches a similar destination
by a different road - allpass phase shift and inter-channel phase incoherence rather than an
impossible ITD. Separately buildable; they do not sound the same. Worth having both.

### Detector-driven placement — *proposed, both plugins*

From studying the Sound Particles panners. All of them are one engine with a different **detector**
driving it, and the panning target is a trajectory between two points with two traversal
behaviours:

- **Energy Panner** - amplitude drives position, with compressor-shaped controls: threshold, ratio,
  attack, release. Sidechain input available.
- **Brightness Panner** - the same engine driven by spectral brightness via a variable filter, by
  detected note pitch over an adjustable range, or by MIDI.
- **BeatPanner** - the same engine driven by a rhythmic sequencer.

**Pan mode** moves start-to-end and returns to the start when the trigger falls away. **Sliding
mode** is progressive: a loud or sustained signal advances the position along the trajectory, and
when it goes quiet the sound *stays where it is* until the next trigger advances it further.

**Sliding is the idea worth taking.** Position accumulates rather than resetting, so a sequence of
short events produces long-form movement across a passage. That is a different musical behaviour
from an LFO and from the Stereoroom's current Travel paths, both of which are periodic.

**Proposed:** a node's position along its existing path can be driven by a detector - its own
amplitude, its brightness, or the beat - with compressor-shaped controls and a choice of return or
accumulate.

---

## NeoBeat

| Feature | Status | Note |
|---|---|---|
| IDM Jack | **built 27 Nov** (JACK room) | see above; DECISIONS.md, "27 November 2026 - the test build" |
| Stereoroom UI | **built 19 Dec** (step 6) | its own room; DECISIONS.md, "19 December 2026 — NeoBeat 3.0, step 6" |
| Interiority (anti-externalisation) | proposed | see above |
| Detector-driven placement | proposed | see above |
| Drag and drop | **checked and extended 23 Dec** | none of the four faults MidiJaQ had (HANDOFF §5, 21 Nov). Sounds can now be dropped on Layermax's rows, on the key map's keys and beside the lanes as well, several at once; a preset opens wherever it is dropped. Tested through the window's own drop handling: section 24 of `tools/HostTest.cpp` |
| Preset bar (arrows, hover audition) | **built 27 Nov** | replaces the pattern dropdown; the shared bar gained an item mode for NeoBeat's built-in patterns. **Not what was asked (3 Dec):** to be replaced by the preset window below |
| Preset window from the console (Omnisphere-style: genre, hashtags, BPM, user or stock) | proposed, open question | Plugin fixes 7: KIT / FILE and the KIT room's kit menu go; the pattern menu becomes a small window |
| A filter and a reverb on lanes with every effect off | tested, proposed | NeoBeat fixes N1: a dropped sample keeps the lane's Hollow (100% on 7 stock lanes); a character stage (body, fat, room) on every lane with no control; MaterialLab sounds' 1.4 s room |
| A key that starts the drum sequence and keeps it playing (Layermax) | proposed, open question | NeoBeat fixes N2: today KEY mode plays the sequence only from C3 up and only while held; the key map plays Layermax patterns while held |
| Hover audition: room to move, no crash | proposed | Plugin fixes 8: crashed the DAW once; hover loads every row crossed today |
| MATERIAL engine | available | `nsr::Material` now in the shared tree; no UI in NeoBeat yet |
| Orb | deferred | from stage 2 |
| Bounce Delay smoothing | **built 23 Dec** (asked 22 Dec, 20:19 to 20:24) | A new, live Bounce Delay: every knob heard at once without a click, bounces moved by hand on a floor seen from above, 3D, a room, nine surfaces, Climb, Low cut and Duck. DECISIONS.md, 23 December. The bigger idea, a tap engine with a movement source, is still in `research/transferable-mechanisms.md` |
| Friction Stretch, an update | **built 23 Dec** (asked 22 Dec, 20:20) | One live model of a hand, the glue and the roll: more tape on dull sounds, Rush, Pan random, Drive, lines drawn on the rip. DECISIONS.md, 23 December |
| Techno and house presets | **built 27 Nov** - 16 patterns, numbers 129-144 | from the research doc; see DECISIONS.md. Batchcut's still to do (Batchcut section below) |
| Tiling percussion engine | proposed | from the Chassis `frappe` study — modes from a geometry, the drawing *is* the instrument |
| Two listening points per voice | proposed | width from the body rather than applied to it |
| 5×5 pattern grid, x/y reading point | proposed | 25 patterns as a continuous space, bilinear over per-step velocities |
| Global randomiser | **built 27 Nov** (ROLL, JACK room) | one press, every parameter once, for auditioning. In NeoBeat it reaches each kit sound's parameters and the lane effects. Writes values - a destination, unlike Jack - see DECISIONS.md |
| BANDS (spectral delay) with per-lane sends | **built 27 Nov** | a window next to FRICTION and BOUNCE; a BANDS knob per lane, and ALL |

## MidiJaQ

| Feature | Status | Note |
|---|---|---|
| IDM Jack | specced | see above - sound design / capture, not composition |
| Right-click "send node to" | **unverified** | MOD room advertises it; never tested |
| Shipped presets | missing | preset bars read an empty folder |
| Interiority (anti-externalisation) | proposed | see above |
| Detector-driven placement | proposed | see above |
| Eight heads on one buffer | proposed | LOOPS mode — eight simultaneous windows onto one recording, each a Stereoroom node |
| Record a take, then point at it | proposed | `recordingsDir()` already exists |
| MATERIAL engine | available | as above |
| Opens .NJQi loops and KIT instruments | open question | Plugin fixes 9 and 10: what a loop or a kit pattern in an .NJQi opens as |
| MIDI file export | specced | yes. **Baked timing** - swing written into the note positions, so it keeps its feel when dropped into Ableton. Straight-grid export not built unless asked for later |

## Shared / both

| Feature | Status | Note |
|---|---|---|
| Automatic file numbering | proposed | **standard for every plugin**; Batchcut first, every room. Plugin fixes 1 |
| Default folders for saving and loading, in settings | proposed, open question | **standard for every plugin**; Batchcut first. Extends the shared FOLDERS panel. Plugin fixes 3 |
| Preset window opened from the console, with hover audition that cannot crash the host | proposed | **standard for every plugin**; NeoBeat first. Plugin fixes 7 and 8 |
| Groove bus | proposed | one swing map read by both plugins — timing plane separate from timbre plane |
| Theme layer (tokens + vector drawing) | proposed | 304-token precedent in Synplant; build the layer before any individual skin |
| Loose pool sounds in saved state | specced | yes, save them. Costs project size in proportion to unplaced samples, FLAC-compressed - a few MB for a 48-sound pool. Changes `kitToXml`, which currently writes only what a lane uses, so it affects Batchcut too |
| BassMono scope | specced | **whole mix**. Measured consequence: a hard-left voice goes from >12 dB channel separation to 9.2 dB because its low end is centred. That is correct for a mix safety net, so `test_audio`'s expectation gets updated rather than treated as a regression. Presets made before the change will sit slightly differently after it |

## JaqRack

Not started. Starting point is the graph, not the cables: topological order, cycle detection with
a one-sample delay, versioned JSON patch format, existing plugins wrapped as nodes. Do not build
on VCV Rack (GPLv3). See the generative-engines doc §6.

---

## Recently done

| Feature | Where |
|---|---|
| BANDS with per-lane sends and ALL; ROLL; IDM Jack; preset bar; 16 house and techno patterns | NeoBeat, 27 Nov |
| MATERIAL room — learned objects played, sound run through them | Batchcut, 26 Nov |
| Per-chop placement in the Stereoroom audio path | MidiJaQ |
| `nsr::RoomVerb` — depth as a room, not a level | shared |
| MAP drives playback (row = degree, loop mark = chop) | MidiJaQ |
| Plugin state saves the rooms, map and stage | MidiJaQ |
| Preset bars with hover audition | Batchcut, MidiJaQ |
| `.njqloop` round-trip loop preset | shared |
| Audio import and drag-and-drop fixes | MidiJaQ |

## Learner: the 16-band dense-noise layer — requested 26 Nov, *partly done 27 Nov*

MaterialLab's resonator form carried the modes across from the learner but not the 16-band dense
noise layer that sits under them. Struck bodies are not only modes: the strike itself is broadband,
and real material has a noise floor with its own spectral shape that the mode bank cannot produce.
Without it a struck object is cleaner than anything physical, which is audible as plastic.

Wanted: the learner's 16-band noise restored, so generated sounds are accurate rather than only
tonally correct. Shares its band layout with `nsr::SpectralDelay`, which already splits 16 log
spaced bands and is now in the shared tree — the split is the same piece of maths and should not
be written twice.

**Where it stands (corrected 28 Nov, asked: "What's left on the to do list?", then "Yes" to correcting
it).** *Done for what the learner port renders:* the port in Batchcut (`learner/Body2.h`, stage 2 above)
renders the learner's whole engine, the 16-band dense layer (`dn`, `dn_rho`) and the strike click
included, held to the learner's own render at 2.6e-8 - so every fit (stage 7a), every bred child and
every material from scratch (7b) has it, in the pool, in its saved WAV and in its material file.
*Not done:* the MATERIAL room's own player (`nsr::Material` - Strike, Render 8 hits, Send through) still
plays the modes only; it reads none of the noise parameters from a material file. NeoBeat and MidiJaQ
have the same player. *A correction to the note above:* the two splits share the formula (16 bands, log
spaced), not the bands. The learner's are fixed at 60 Hz - 20 kHz, and a material's noise numbers mean
those bands and no others; `nsr::SpectralDelay`'s span is a control (90 Hz - 9 kHz by default). So the
player can share the formula, but must use the learner's fixed edges (`ml::bandEdges`) for a material's
noise to sound as it was fitted.

## Batchcut: generate pools of variants from any file — requested 27 Nov, after the current NeoBeat build

**Asked (the user, 27 Nov):** *"I want batchcut to be able to generate pools of sounds based on any
file."* *"The purpose of the room for me is to have a more powerful sound design tool that can
generate and create variants of my own input like synplant and petri."* To come back to once the
current NeoBeat build (ROLL, Jack, BANDS, preset bar) is done.

**The gap, plainly.** The MATERIAL room built on 26 Nov opens only the learner's own material files
(`.json`, written by the MaterialLab learner after it has fitted a recording offline, in Python).
It cannot take an arbitrary audio file: the fitting - the part that turns a recording into a model -
is not in Batchcut. So today a new source means a trip through the Python learner first. That is
not what the room is for.

**What it needs, from the research already done** (`docs/research/Generative engines - Petri,
PolyNodes, and what to build.md`, in the MidiJaQ tree, §3-4):

- **Analysis of any dropped file inside Batchcut**, so a pool can start from any input without the
  Python step. Either the learner's fitting ported in, or a search that does not need it.
- **Box 1 - parameter search against the input** (Petri's "grow", Synplant's Genopatch): breed and
  mutate patches toward the dropped sound, keeping the variants along the way. The research ranks
  this first: highest value, short code, no neural network needed.
- **The output is a pool**: every variant lands in the pool as an ordinary sound, as the MATERIAL
  room's renders already do, so cutting, kits and .NJQ export work on it unchanged.
- Related and already listed: the learner's 16-band dense-noise layer (above), without which a
  fitted body is cleaner than anything physical.

**Settled (the user, 27 Nov, ~16:00):**

| Question | Answer |
|---|---|
| What does the search breed variants from? | **Everything, including the file itself**: the MaterialLab model, NeoBeat's patch voices and recipes, and transforms of the dropped audio (stretch, spectral, granular) - so some variants stay recognisably the recording |
| How does a dropped file become a model? | **Port the learner's fitting** into Batchcut, then the search varies around what it fits. Needs the learner's source, which is on the user's computer (MaterialLab folder) |

**What the learner's source shows (read 27 Nov, from `MaterialLab.zip` in the user's Learner
folder - nothing on their computer was changed):**

- The objects the MATERIAL room plays come from `engine2.py` (the living modal body) fitted by
  `fit2.py`: `partials.py` tracks every partial (Spectral Modeling Synthesis style), the tracks give
  a starting body (frequency, strike, decay law, beating, swelling, sweeps, contact stop, the dense
  noise layer by band), then **Adam refines it through the differentiable engine** - multi-resolution
  log-spectral loss (256/1024/4096), an RMS envelope term, a 1 ms attack term and a log-frequency
  optimal-transport term, with light regularisation so the laws stay playable.
- **The refinement is the point**: on the six impacts it cuts the loss 2.5-6x from the analysis start
  (tube clank 16.6 to 2.6; clank 5.8 to 1.5; pan 4.8 to 1.9). A port without it would be well short.
- Each fit moves about **1,000-1,100 numbers** (128 modes x 8, ~25 body laws, 32 noise bands) and
  took **2.5-31 minutes** in JAX.
- **Licence**: the package is GPL-3.0-or-later because the version-1 engine (`physics.py`) builds
  on jaxdiffmodal (GPL-3). Only `physics.py` imports it; `engine2.py`, `fit2.py` and `partials.py`
  - the chain to port - do not, and are the user's own code.
- JAX computes the gradients automatically; C++ has no equivalent built in, so the port needs the
  gradients written out (or a C++ automatic-differentiation library).

**Settled (the user, 27 Nov): write the gradients by hand** - the same loss and the same optimiser
as the learner, checked against JAX, rather than a C++ autodiff library (slow and memory-hungry at
this size) or calling the Python learner from Batchcut (needs Python and JAX on the PC).

**The plan, each stage checked against the user's own learner running in the build container as the
reference before the next starts:**

1. The reference: the learner (engine2, fit2, partials) running here on one of the training clips.
2. The engine in C++, rendering the same samples as `engine2.py` from the same parameters. (The
   MATERIAL room's player leaves out the cascade, low-body rocking, the elastic term and the dense
   noise layer, so it is not enough: a fit is only as good as the engine it fits.)
3. The loss in C++, the same value as `make_loss`.
4. The analysis and starting point (`partials.py`, `initial_params`), the same starting body.
5. The gradients, by hand, checked against JAX's at random points.
6. Adam, the same schedule: a fit whose final loss matches the learner's on the same clip.
7. Into Batchcut: drop any file, it fits in the background, the material lands in the pool; then the
   variant search across the material model, NeoBeat's voices and transforms of the file itself.

**Progress, 27 Nov** (updated 27 Nov evening, stages 4-7a; code: `Source/neobeat/shared/learner/` in Batchcut's tree; checks:
`tools/test_learner.cpp`; the reference scripts: `tools/learner_ref/`):

| Stage | Result |
|---|---|
| 1. The reference | The learner runs here unchanged. Re-scoring the user's fitted PVC pipe gives 0.66861 + 0.00213 regularisation = **0.67074, the recorded loss**. Refitting from scratch lands on **exactly the recorded losses**: PVC pipe 0.67074525 (36 s), tin can 1.38107181 (78 s). Deterministic, so the port can be held to these numbers |
| 2. The body (`Body2.h`) | Renders the learner's samples from the same parameters and noise. Against the learner run in double precision: 2.6e-8 relative rms on all three clips (PVC 27 modes, tin can 124, tube clank 130 with four glides and a contact stop). Against the learner as it runs (float32): 1.3e-5 / 6.2e-5 / 2.7e-3 - the tube's larger figure is the learner's own float32 drift on gliding phases (its float32 render is 2.7e-3 from its double render) |
| 3. The loss (`Loss2.h`) | The learner's render scores the same here as in the learner to six decimals (PVC 3.155455 / 0.668609; tin can 5.208192 / 1.379871) |
| 4. Analysis and starting point (`Analysis2.h`, `NumpyRandom.h`) | `partials.py` and `initial_params` ported: partial tracking finds the same tracks (28 / 214 / 1161; frequencies within 2e-13), the residual and noise match, the tube clank's **4 sweeps and contact stop (0.805 s, 300 Hz) are found** as in the learner, and the starting body matches the learner's to 1.2e-6 (27 / 124 / 130 modes). numpy's random generator reproduced bit for bit |
| 5a. The loss's gradient (`Loss2::valueAndGrad`) | Written by hand, term by term. Equal to JAX's double-precision gradient: spectral 3e-9, envelope 2e-15, transport 4e-9, attack 2e-16 (relative), all three clips, start and fitted. Against the learner's own float32 gradient: cosine 0.99989-1.0 - float32 STFT noise flips the sign of the log-spectral term in near-silent bins. The window is rounded to float32 as the learner does (that rounding alone moves the gradient 0.5%) |
| 5b. Back through the body to the parameters (`Grad2.h`) | Written by hand, line by line in reverse through the render (one extra pass over the samples; phases recomputed, not stored). Against JAX's gradient of the learner's objective in double precision: **all parameters (278 to 1102) within 3e-7**, PVC, tin can and tube clank, start and fitted (contact damping exercised on the tube). One value and gradient: 0.19 s (PVC) to 0.64 s (tube) |
| 6. Adam (`Fit2.h`) | Level match, Adam with the learner's rates (0.04, logf 0.002), schedule, regularisation, freeze mask and best-point keeping. Step for step against the learner run in double precision: the first three steps agree to 1e-7 on all three clips. A whole 300-step fit: 60 s (PVC), 74 s (tin can), 210 s (tube), one core |
| 6, finding | **The learner's fit is path-dependent.** Adam moves every parameter by about its rate however small its gradient, so parameters whose gradient is at roundoff level step whichever way roundoff says; any change of rounding parts the paths after 3-5 steps and the fits end in different places. Measured: the learner itself in double precision ends PVC at 0.672, or 1.096 with the window and start rounded to float32 (its recorded float32 run: 0.671). The port, nudging the start by 1e-7 six times: PVC 0.583-1.073 (three runs near 0.58, three near 1.0; recorded 0.671), tin can 1.166-1.422 (recorded 1.381), tube clank 2.420-2.538 over four runs (recorded 2.644). So the port fits as well as the learner, and the learner's recorded results are one draw each. **Decided by the user, 27 Nov:** *"Several, all into the pool"* - Batchcut runs several fits of a dropped file side by side (e.g. 4, one per core), each nudged at the start, and every one lands in the pool as its own material, ranked by loss, the closest the default. The spread becomes variants |
| 7a. Into Batchcut | **Built 27 Nov (evening).** Drop any audio file on the MATERIAL room, or press Fit on a pool sound: four fits side by side, each saved as a learner-format material and struck into the pool, closest first. With it, a step is 4-5x faster (tube clank: 0.66 s to 0.14 s) and every check above still holds. Record below |
| 7b. The variant search | **Built 27 Nov (evening):** Wander, Grow and Scratch in the MATERIAL room - material children moved and crossed, the sound stretched, through spectral and granular effects and through a material, and materials from scratch (eight physical shapes, WILD past physics); a strip of eight to hear and Keep; only kept children go into the pool. NeoBeat's voices dropped by the user in favour of Scratch. Record below |

**Stage 7a, built 27 Nov (evening, in a second chat - the first handed over to save usage).** The handoff's
five steps, in its order. The reference data was rebuilt here from the user's `MaterialLab.zip` and the three
training clips and targets (read from the Learner folder; nothing on the computer was changed).

1. **The fit job tested** (`test_learner REFDIR CLIP.wav`, stage 7a; `LEARNER_JOB=1` adds the whole job):
   - *The cut:* each training clip comes out of `prepareClip` exactly as the learner fits it - cut at the same
     sample (PVC 552, tin can 312, tube clank 216) and every sample after it identical.
   - *Changed on the way:* the 30 ms fade now applies only where the 1.5 s length cuts the sound short. The
     training clips were already faded when the training set was built; fading them again broke the match above and
     moved the tin can's noise floor by 1 dB.
   - *The noise floor:* the training set measured its floor on the whole source recording (`source_floor` in the
     Training folder's `tools/targets.py`), which a dropped file does not come with. The clip's own quietest 5%,
     measured before any fade, stands in: -45.1 / -60.6 / -29.1 dB against the targets' -45.4 / -59.6 / -29.5 (the
     check allows 1.5 dB). The handoff's "within 0.9 dB" was measured on the untrimmed clips.
   - *Any rate, any length:* the clip at 44.1 kHz, 20 s into 60 s of quiet: strike found within its 1 ms frame
     (0.45 ms off), level unchanged, prepared in 72-84 ms. Only the stretch around the strike is resampled now (found
     first at the file's own rate), and the resampler's Kaiser window comes from a table - computed tap by tap, a
     second of audio took a second.
   - *The whole job:* two fits of 300 steps on two threads, best first. PVC 13 s (best 0.752 and 0.773), tube clank
     46 s (2.426 and 2.617; the learner's recorded 2.644). Fit 0 in the job is the same fit run directly, to the
     last bit. Progress only climbs and ends at 1. Cancel stops within 0.04-0.14 s and keeps no partial fit. A
     silent clip is refused with a sentence.
2. **Speed: needed, and done.** One step (value and gradient), before and after, on this container's cores:

   | | render | loss and its gradient | back through the body | a step |
   |---|---|---|---|---|
   | PVC pipe (27 modes, 0.78 s) | 44 to 13 ms | 82 to 13 ms | 59 to 19 ms | 185 to 45 ms |
   | tube clank (130 modes, 0.97 s) | 251 to 51 ms | 97 to 16 ms | 316 to 71 ms | **664 to 138 ms** |

   How. *Render and gradient pass:* each mode's pair of phasors is turned by complex multiplication through a
   control frame (its frequency is a straight line across the frame), with sin and cos taken once per frame from
   the phases, which are still summed sample by sample as the learner sums them (`PairPhasors`, `Body2.h`); the
   dense layer's per-band decay is a running product reset each frame (`BandDecay`). *Loss:* FFT twiddles
   tabulated once per size; two frames per complex FFT, forwards and in the gradient (through the Hermitian form);
   the transport's band weights skip their zeros (bit-identical); the target's side of the log-spectral term
   computed once. *Checks held, all three clips:* stage 2 at 2.47-2.57e-8 from the learner's double render (was
   2.6e-8); 5a's spectral gradient now 4e-11 from JAX's (was 3e-9 - the tabulated twiddles are the more
   accurate); 5b within 3.1e-7 on every parameter; 6a's first three steps within 6e-8.
3. **Into Batchcut** (`Source/app/Processor.*`). `fitStartFile` (the first minute of the file, channels averaged)
   and `fitStartPool`; `ml::FitJob` now also takes the sound as it is and prepares the clip on its own thread, and
   strikes each finished fit on its worker thread, so the message thread never fits or renders. Four fits on cores
   minus one (at least 1, at most 4). The processor's own timer collects a finished job, so it lands with the
   editor closed. Each fit is written to `Documents/Marbelite/Materials/<sound>/<sound> fit k.json` (a second job on
   the same sound goes to `<sound> 2/`) by `learner/MaterialFile.h`: the learner's format (`name`, `loss`,
   `start_loss`, `seconds`, `info` {source, fit, of, noise_floor_db, made_by}, `n_samples`, `params` with every key
   of engine2), numbers to 17 digits. And into the pool as "<sound> fit k", closest first, at peak 0.89 (as
   Render 8 hits does). *The learner opens them:* a Batchcut-written PVC fit, re-scored by the learner's own
   `ref1.py`, gives 0.8539; this port gives 0.8540 for the same file with the learner's noise.
4. **The MATERIAL room** (`Source/app/MaterialRoom.*`): an audio file dropped on the room is fitted (material files
   and folders open as before); **Fit**, right of the pool list, fits the chosen pool sound; on the message line,
   the progress (percent and time left, with a thin bar) and **Cancel**; when a job ends the room opens its folder
   with the closest fit loaded. Strike, Render 8 hits, Send through, Folder and the arrows are unchanged. *Fixed
   on the way:* the room's material list was dark text on a dark list, unreadable except the loaded row (the
   snapshot showed it); it now sits on a plate like the CUT room's file list.
5. **Tests.** Host test section 11 (new): an audio file dropped at 44.1 kHz is fitted four ways into the pool and
   four files (every engine2 key, ranked, each struck again to its pool sound within 6e-8), the closest loaded;
   Render 8 hits on a fitted material; Fit and Cancel by their buttons (stopped in 63 ms, nothing added); a second
   fit refused while one runs; a fit finishing with the editor closed, into a folder of its own. The random session
   now visits MATERIAL too (fits started and cancelled, strikes, renders). Seeds 1, 7, 2026, 31337, and 5 on the
   final code: all pass.
   Snapshots 18-20 (empty, fitting, fitted) looked at. `test_engine`, `test_session`, `test_kit`, `test_gen`,
   `test_loops`, `test_keys`, `test_material`, `test_shared`: all pass. Not yet in a Batchcut download.

**Found: a fit is partly a fit to its own noise.** The body renders its strike click and dense layer from noise
given as input, and the fit is scored and tuned against one draw of it. The same material scored against the same
clip with other draws of the same colour (this port's loss; the learner's draw matches the learner's own score):

| Material | its own draw | the learner's draw | another draw |
|---|---|---|---|
| PVC pipe, fitted by the learner (recorded 0.671) | 0.669 | 0.669 | 0.986, 1.057 |
| tin can, fitted by the learner (recorded 1.381) | 1.380 | 1.380 | 2.432, 2.008 |
| tube clank, fitted by the learner (recorded 2.644) | 2.643 | 2.643 | 3.376, 3.092 |
| PVC pipe, fitted by Batchcut | 0.751 | 0.854 | 0.956 |

So the recorded losses are a little better than the material is: part of each fit tunes the noise layers to the
particular noise samples. What is heard does not depend on it (any draw is the same colour, and the pool's strikes
use a longer, different one), but it matters to 7b: ranking variants by loss against one draw rewards that tuning,
so the search should score each candidate on a draw it was not fitted to, or on a few.

**Also seen:** refitting from scratch here (JAX 0.12.1) gave PVC 0.665, tin can 1.468, tube clank 2.503 - not the
recorded losses the first chat reproduced exactly with its JAX build. The same path dependence (stage 6): a
different build rounds differently.

**Next: 7b.** Before building, show the user a breeding design - how a generation is made, how favourites are kept
and bred - across the material model, NeoBeat's voices and transforms of the file. *Reference data* is still not in
the repository: rebuild it with `tools/learner_ref/README.md` (the user's `MaterialLab.zip`, the training clips
and targets from their Learner folder, and JAX).

### 7b, the breeding design - proposed 27 Nov (evening), not built, for the user to settle

Built on what the user settled (above: breed from everything, the file itself included; every variant into the
pool) and the research (`Generative engines - Petri, PolyNodes, and what to build.md`, MidiJaQ tree, §1.2 and
§3 Box 1: population, score against the target, keep the best, mutate, repeat).

**A generation is eight children.** Each comes from the parents in one of four ways:

| Kind | What it does |
|---|---|
| **Body** | A parent material moved. Its laws and noise bands take a random step in the fit's own unconstrained numbers (so every child is still a playable body), plus one larger move drawn at random: transpose (every mode times a ratio), stretch (harmonic towards metallic, f to the power 1 + s), damping tilt, beating, the cascade's strength, glide, the contact stop |
| **Cross** | Two kept materials crossed: each law from one parent or the other; the modes split at a frequency, those below from one parent and above from the other |
| **File** | The dropped sound itself transformed - stretched (0.5-2x, pitch kept), smeared or frozen in the spectrum, or granulated (grain size, density, jitter) - or sent through a kept material (the room's Send through, used as a breeding move). These stay recognisably the recording |
| **Voice** | A NeoBeat voice patch (`ls::Voice`, its plain-text patch format) moved or crossed the same way - see question 1 |

**Parents.** At first the closest fit and the dropped sound. After that, whatever the user keeps.

**Scored, shown, kept.** Each child is struck (as long as it rings, at most 6 s) and scored against the dropped
sound with the learner's loss, on a noise draw it was not fitted to (the finding above), shown as how close it
came. Every child lands in the pool, named `<sound> g2 3` (generation 2, child 3). **Keep** on a child makes it a
parent, and a kept body is also saved as a material file beside the fits. With two or more kept, half of the next
generation are crosses.

**One knob, REACH:** how far children go from their parents, from near (variants you would mistake for the parent)
to far (wild).

**Two ways to run it,** the two tools the user named: **Grow** (Petri's "four takes climb toward it"): runs
generations by itself, keeping the closest each time, so the sound converges on the file - the search is the
learner's loss, so Grow finishes what the fit started, along the way. **Wander** (Synplant's branches): one
generation per press; only what the user keeps breeds, and closeness is shown but not used.

**Cost:** a body child strikes in 0.1-0.3 s and scores in about 20 ms, so a generation of eight takes 1-2 s and
twenty generations of Grow about half a minute.

**Questions for the user (asked 27 Nov, evening):**

1. NeoBeat's voices live only in NeoBeat's tree (`Source/dsp/Voice.h` and its patch text). Using them here means
   bringing the voice engine into the shared headers. Now, with the first build of 7b, or after body and file
   children work?
2. Every child into the pool (as decided), knowing eight per generation adds up quickly - or only kept children
   and the fits?
3. Grow and Wander both in the first build, or one first?

**Settled (the user, 27 Nov, 19:46):** *"1. After 2. Does it affect performance? If yes, then take the alternative
3. Both, but how much time will it take?"*

| Question | Answer |
|---|---|
| NeoBeat's voices | **After** body and file children work. The first build of 7b breeds bodies, crosses and the file |
| Every child into the pool? | **It does affect performance, so the alternative: only kept children (and the fits) go into the pool.** Measured: each pool sound is 0.4-2.3 MB in memory (1-6 s, stereo) and 30-45 ms of analysis on the message thread (`bc::analyseItem`, which every pool sound gets). One Grow of 20 generations would add 160 sounds: 60-370 MB, and 5-7 s of the window not answering; the kit room's auto-fill and RANDOM also go through the whole pool. Projects are not affected (they keep only the sounds on kit lanes). So a generation's eight children live in the room only, replaced by the next; **Keep** puts one in the pool and saves it as a material file |
| Grow and Wander | **Both** in the first build |

**Found while answering:** the File children need not be written from scratch. Batchcut's tree already has the
Matrixxxer's effect library (`Source/neobeat/dsp/MatrixFx.h`: 24 offline spectral and time-domain effects on one
phase-vocoder engine), which covers the transforms the user named - Spectral Blurring (smear), Freezing,
Granulation, Idee Fixer and the Grain Streamer (granular). A time stretch that keeps the pitch is a small addition
to that engine.

**Estimate given (27 Nov, 19:50):** about 3-4 hours of work, in two halves - the engine first (children, scoring
on a fresh noise draw, Grow and Wander on worker threads, its checks in `test_learner`), then the room (the
generation of eight, Keep, REACH, Grow and Wander with progress and Cancel, the host test, snapshots, docs).
**Go given 19:49** (*"Start 7b"*).

### 7b, first build - 27 Nov (night)

**The engine** (`Source/neobeat/shared/learner/Breed.h`, no JUCE). The four kinds of child as designed: *Body*
(a small step in every law, noise band and mode in the fit's own unconstrained numbers, plus one of ten larger
moves: transpose, partial spread, ring, damping tilt, beating, cascade, glide, the contact stop, the low-body
rock, the click and noise - each described in plain words on its tile); *Cross* (laws and bands from either
parent, the modes split at a frequency, at most 160); *File* (a time stretch that keeps the pitch - a phase
vocoder with identity phase locking, written here - or one of seven spectral and three granular effects from
`MatrixFx.h`, used unchanged, with their settings drawn around the defaults by REACH); *Through* (the sound
through a material's modes, each a resonator pair at its beating). A generation of eight: one material and the
sound give 5 body, 2 file, 1 through; two or more materials kept give 4 crosses. Each child has its own seed, so
a generation is the same on any number of threads. Closeness: the learner's loss against the fitted sound, level
matched, on fixed noise draws that are never a fit's (seeds 2027 and 4049).

**Found building Grow: random steps do not climb from a fit.** Twelve generations of the designed mutations from
the learner's own PVC material found nothing closer: a gradient fit sits at the bottom of its valley, and random
steps across a thousand numbers at once almost never go downhill. Grow is for climbing from *somewhere else* - a
wandered child, another material - toward the sound, as Petri's takes climb toward a pinned sound. So each Grow
child is a small Gaussian step in every number (its size adapted each generation by the one-fifth rule, a larger
move now and then), then **five steps of the learner's own fit** carry it down into the valley it landed in; two
of each eight are crosses of the two closest; the two closest are kept each generation. It chooses on one draw
and shows its eight closest measured on another that no step or choice used. Measured, 12 generations on two
threads, toward each training clip from another clip's material (closeness on the showing draw):

| Toward | From | Before | After | Time |
|---|---|---|---|---|
| PVC pipe | the tin can's material | 11.36 | 2.62 (random steps only: 6.14) | 36 s (3 s) |
| tin can | the tube clank's | 7.89 | 2.98 | 16 s |
| tube clank | the PVC pipe's | 9.15 | 4.70 | 18 s |

From the clip's own fit there is nothing left to climb (PVC: 0.94 before, 1.00 after - no pass mark).

**In Batchcut** (`Processor.*`, `MaterialRoom.*`). **Wander** and **Grow** beside Strike, with **REACH**; the
generation in a strip of eight tiles along the bottom of the picture (kind, closeness, waveform, what was done);
click a tile to hear it, **Keep** to put it in the pool (`<sound> g<n> <i>`) and, for a material, save its file
beside the fits. Progress, time left and Cancel on the message line, as for a fit; a fit and a generation never
run at once. Claude's calls in this build, any of which can change:
- *Parents:* what was kept; if no material is kept, the material loaded in the room (after a fit, the closest);
  and the fitted sound, always, for File and Through children. Clicking a material in the list starts again
  from it (the kept parents are cleared), as does a new fit.
- *Grow:* twelve generations per press; press again to climb further from what you keep.
- *A material opened from a folder* breeds too (if its file has every parameter of the learner's engine); without
  a fitted sound there is no closeness and no Grow.

**Checks.** `test_learner` stage 7b (`LEARNER_BREED=OTHER_REFDIR`), on all three clips: the moves do what they
say (transpose +5 st to 1e-15, spread 10% exactly); 72 of 72 body children playable at REACH 0.1/0.5/1.0, further
the higher the REACH (PVC: 1.33, 2.67, 3.52 from the parent); a cross takes every mode below its split from one
parent and above from the other; the stretch keeps a 440 Hz tone at 440.0 Hz and its level within 0.3 dB at 2x and
0.5x; Through rings at the material's own mode pairs; Wander's mix of kinds, closest first, identical on one
thread or two to the last sample; four crosses with two materials; Grow never loses its closest and shows
something closer than where it started; Cancel within 0.2 s. Host test section 11b: Wander by its button (eight,
closest first, none in the pool), a tile clicked plays, Keep on a material (pool and file) and on a sound (pool
only), kept once only, the next generation's material children all from the kept one, Grow, a fit refused while
breeding, Cancel on a Grow leaving the generation shown, and the pool holding only the two kept after three
generations; the random session now breeds too. Seeds 1, 7 and 2026: all pass. Snapshots 21-23 (a generation
with one kept, growing, grown) looked at. Not yet in a Batchcut download, and not yet listened to by the user.

*On the estimate (the user asked, 20:20):* built in about an hour and a half against 3-4 hours estimated. The
estimate allowed for the reference data and the JUCE build (already in place from 7a), for writing the file
transforms (the Matrixxxer's effects were already in the tree; only the stretch was new) and for tuning Grow
(one problem, solved by adding the fit's own steps).

**Next for 7b:** ~~NeoBeat's voices as children (the user: after this build works).~~ Replaced, see below.

### 7b, children from scratch - asked and built 27 Nov (evening)

**Asked (the user, 20:27):** *"Skip neobeats voices, I want to make children from scratch. Send some examples of
it"* - then, having heard them, *"continue"* (20:32) to the proposed Scratch button.

**What it is.** A material with no parent (`scratchBody` in `Breed.h`): one of eight physical shapes with its own
partial ratios - a free-free metal bar (beam ratios 1, 2.757, 5.404...), a simply supported plate (m^2 + n^2 x
aspect^2), an ideal circular drum skin (Bessel zeros: 1, 1.593, 2.136...), a stiff tube (n x sqrt (1 + B n^2)), a
closed tube (odd harmonics), a church bell (hum, prime, tierce, quint, nominal...), a cluster of metal junk, and a
rubber body that drops in pitch - with the learner's laws drawn around what its fits found in the user's real
objects (`engine_v3_materials`: base damping 13-65, cascade 0.4-1.0, a click 0.1-1% of the loudest mode, beating
mostly under 1 Hz; the damping law by what the shape is made of: metal rings, rubber and skins die fast). WILD
(REACH, for Scratch) pushes past physics: partials stretched up to 35% and jittered, shared glides up to 1.6 in
log-frequency (about 2.3 octaves; corrected 3 Dec, it had said 1.6 octaves), the elastic tension bending pitch with energy, beating to 30 Hz, swelling, and highs that ring longer
than lows. Every one passes through the learner's bounds, so it fits, grows, saves and opens like any material.

**Examples sent first** (20:30, three files of 8 + 8 + 4 strikes): the eight shapes near physical, eight wild,
and a journey - metal junk from scratch grown toward the PVC pipe clip, closeness 13.9, then 11.5 after 3
generations of Grow, 3.7 after 12 (the pipe's own fit: about 0.7).

**In the room:** **Scratch**, beside Wander and Grow, makes eight - one of each shape, in an order of its own -
scored against the fitted sound when there is one. A kept one goes into the pool as `scratch g<n> <i>`, its
material in `Materials/scratch/`, and becomes a parent: Grow then climbs from it toward the sound (Petri's
"takes climb toward it" from a random seed).

**Checks.** `test_learner` 7b: 96 of 96 playable (every shape at WILD 0, 0.5 and 1, four each); not wild, a shape
keeps its own partials (bar 2.7566, drum skin 1.5934, closed tube 3.0000); a Scratch generation is one of each
shape, closest first, identical on one thread or two. Host test 11b: Scratch by its button (eight, one of each
shape), Keep one (pool and `Materials/scratch`), Grow from the kept materials comes out closer than the scratch
one was (0.57 against 3.80 on seed 1); the random session presses Scratch too. Seeds 1, 7, 2026, and 5 on the
final code: all pass. Snapshot 24 (a Scratch generation) looked at.

**In a Batchcut download, 27 Nov 20:54** (asked: *"Go ahead"*): GitHub Actions run 46059893245 on `63212e1`,
artifact `Batchcut-Windows` (the VST3, the standalone app, the README) - everything from stage 7a (fitting any
sound) and 7b (Wander, Grow, Scratch). Windows built it after one fix (MSVC would not let a lambda use a local
constant uncaptured, C3493); every Windows test passed and pluginval at strictness 10 passed on 3 of 3 seeds.

## Batchcut MATERIAL: save the children, send them to the other rooms - asked and built 27 Nov (night)

**Asked (the user, 22:06):** *"I would like the material lab to export its sounds to a folder I select. Wav is
ok"* - and, asked which sounds: *"[give] me an option to batch save or right click save, also, I want an option to
right click send sound to (kit, keys, loops,)"*.

**Built.**
- **Save all...** on the message line (where Cancel is while something runs): every child of the generation shown,
  as a WAV, into a folder you choose. **Right-click a child's tile** for the menu: Hear it, Keep, **Save as WAV in
  a folder...**, **Save as WAV in <the last folder>**, and **Send to KIT / KEYS / LOOPS**.
- WAVs: 24-bit, 48 kHz, at the pool's level (peak -1 dB), named as Keep names them plus the kind
  (`struck pipe g4 3 body.wav`); an existing file is never overwritten (a number is added). The folder chooser
  opens where you last saved, or else at the Neosystem's assigned WAV folder.
- **Send to KIT:** the child is kept and goes on the kit lane its sound suits (its strongest role), or the next
  best lane that is not locked. **Send to KEYS:** kept, and KEYS is rebuilt from every sound sent there (pool
  source "MATERIAL to KEYS"; Undo in KEYS brings back the instrument before). **Send to LOOPS:** kept, and a
  LOOPS layer of its own (source "MATERIAL to LOOPS") is added the first time and rolled again from every sound
  sent there. A child sent to both KEYS and LOOPS is in the pool once for each. *Claude's calls, any can change:*
  a sent child counts as kept (and so becomes a parent); KEYS is rebuilt rather than added to note by note.

**Checks.** Host test 11c: Save all writes eight readable 48 kHz 24-bit WAVs, one more by the menu's "Save in" adds
a ninth (nothing overwritten); Send to KIT keeps the child and puts it on the lane its role suits; Send to KEYS
twice gives an instrument of the two sounds sent; Send to LOOPS adds one layer whose chops are all from what was
sent there. The random session saves and sends too. (The right-click menu itself cannot open on the test's
virtual display, which has no window manager; the tests drive the same actions the menu calls.) Seeds 1, 7 and
2026: all pass. Built for Windows by the push that added it (see the Actions run for `batchcut-3.0`).

## Batchcut: house and techno presets — asked 27 Nov, *built 27 Nov; in the Batchcut downloads of 27 Nov*

**Asked (the user, 27 Nov):** *"did you include the techno and house new presets for batchcut and
neobeat?"* - they were in neither. NeoBeat's sixteen were written the same day (NeoBeat table
above). Batchcut's are still to do: its patterns come from the same pattern bank file as NeoBeat's
(`PatternBank.h`, which its Kit room uses to audition a kit), so carrying the sixteen across is the
first step; whether Batchcut also needs loop or KEYS presets in these genres is a question for the
user.

**Done, 27 Nov:** the same pattern bank file carried into Batchcut's tree, and MidiJaQ's (it shares
the file, and the rule is that shared files stay identical across the family). The sixteen appear
in Batchcut's Kit room pattern list and the Loops room's rhythm list, as 129-144; the first 128 are
unchanged (checked). Batchcut's host test now draws random patterns from all 144 and passes, the
Kit room section and the long random session included. Loop and KEYS presets in these genres: not
made, and not asked yet. Earlier record of the wish: the plugin-family notes, "techno and house pattern presets in
Batchcut and NeoBeat too ... while everything stays grounded in new jack swing".

**In a download (corrected 28 Nov):** both Windows builds of 27 Nov were made from `batchcut-3.0` with the sixteen
already in it (Actions runs 46059893245 and 46069560742; `PatternBank.h`: 128 swing patterns plus the sixteen,
144 in all).

