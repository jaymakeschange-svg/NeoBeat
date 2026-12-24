# What to bring over from NeoBeat 3.1 to Batchcut, MidiJaQ and the JaqRack

The user asked for this on 22 December 2026: *"save all changes and fixes to implement in other plugins"*. It is the list
of everything NeoBeat's audit and its two reworked effects changed that the other plug-ins need too: what, why, where it
is, and what is left to do in each. Nothing here has been built into the other plug-ins yet.

**How to take the shared part.** Every file below that stands in `Source/neobeat/` is on the `shared` branch. In a clean
tree: `git subtree pull --prefix=Source/neobeat origin shared`, then build. The build stops if a copy differs from the
list (`SHARED.sha256`). The rest of this page is what the pull alone does not do.

## 1. What the shared code brings by itself

| File | What it is |
|---|---|
| `dsp/FastMath.h` | Four numbers at a time (`F4`; SSE2 on every PC, plain code elsewhere) with quick exp, log, sine, cosine and arc tangent. Good to about a millionth. `sinCosFine` is exact to a float's last digit, for oscillators. |
| `dsp/LiveFft.h` | The transform for everything that runs live, any power of two from 16 up (`QuickFft<N>`; `LiveFft` is 2048). A quarter of the time of the old one. |
| `dsp/HitView.h`, `dsp/NoTinyNumbers.h` | How an effect sees the hit it works on; and a guard that turns off the slow handling of numbers too small to hear, for any thread that makes sound. |
| `dsp/LiveBounce.h`, `dsp/BounceSurface.h`, `dsp/RollBody.h` | Bounce Delay, live: every knob is heard at once, bounces slide to new places without a click, 3D for two ears, a room, nine surfaces that ring when it lands, pitch per bounce, low cut, duck. |
| `dsp/LiveFriction.h` | Friction Stretch, live: the hand, the glue, the rip and the roll as one model; yanks on the swung grid, Rush, pan random per yank, drive, low cut, drawn lines. |
| `dsp/LiveFx.h` | The 24 library effects, two to three times faster, with the fixes in part 2. |
| `dsp/MaterialSpace.h` | The rooms of the MaterialLab places: the same sound to -128 dB at a ninth of the cost (48 kHz), and one copy of each room for the whole computer instead of one per engine (27 MB each). |
| `shared/PlainText.h` | Numbers in text, read and written with a point whatever the computer's language settings are; and files whose names have accents in them. |
| `shared/NumberIn.h`, `shared/KeepWithin.h` | Numbers from a state or a preset; one that is none is taken as missing, and one that is far outside its knob's range is brought back into it (`tidy()` in the Bands, Jack, Bounce and Friction settings). `dropLostNumbers` does it for the host's parameters. |
| `shared/Wheel.h` | What a wheel, or two fingers on a trackpad, ask for: how far (`wheelUp`) or how many steps (`WheelSteps`). A trackpad sends dozens of small messages a second; the shared `Knob` uses it by itself. |
| `dsp/FourNeon.h`, `programData()` and `ownWork()` in `shared/Njq.h` | For a Mac: the four-at-a-time sums on Apple's processors, with the same bits as on Intel's; settings in Application Support, presets and exports in Music, which needs no permission. |
| `engine/DesignPatterns.h`, `shared/PresetDesign.h`, `shared/Vibes.h` | The designer behind NeoBeat's Preset Design room. Batchcut is not to get the room now (the user, 19 December); the code is there when it is wanted. |

**Names that are gone** (nothing in the three trees used them): `Learner::addSeed`, `chromePearlDeep`, `refreshLook`,
`Limiter::ceilingValue` and `latencySamples`, `Bands::getState`, `Generators::getDejaVu`, `Chaos::targetCount` and
`editParams`, `InstrumentPlay::hasInstrument`, `JackCore::figuresStored`, `Learner::numTaught` and `pickScore`,
`Ui::lcdEdge` and `lcdHilite`, `Rooms::kitSound`, `Sequencer::songSettings` and `patternLength`, the Doppler setter and
`RoomBus::configured` in `MaterialSpace.h`, `setInputSeconds` in `MatrixFx.h`. `LiveFxPools` takes `rolls` (what the tape is on) before `prepare`.

## 2. Faults found in NeoBeat, and where the same one is

| Fault | What it did | In NeoBeat | In the others |
|---|---|---|---|
| **Comb Filterbank ran away** | At a high base, interval and feedback the combs above half the sample rate grew without end: a number that is none, which a host answers by silencing the track. | Those combs stay silent; whatever an effect sends out is checked, and an effect that goes wrong is stopped. | **MidiJaQ** plays the same effects (the Orbs): fixed by the pull. |
| **The first hit of a wild setting** | The level trim needs a moment to settle, so a first hit could come out far too loud. | Held to 0.95 at once. | MidiJaQ: fixed by the pull. |
| **Notes that were never let go** | A key clicked on the plug-in's own keyboard sent a note on and no note off: a sequence or a held sound ran on. A note on and off in one block could also be taken in the wrong order. | The editor's notes go through one queue in order; a tap lets go by itself. | Check every on-screen keyboard and "play" button in **MidiJaQ** (Keys, the map) and **Batchcut** (Keys room). |
| **Knobs that ate events** | While a Friction Stretch knob kept moving, yanks were lost, because each change laid the plan again. | What is due is kept. | Wherever a plan is laid again on every change: MidiJaQ's Orbs and bursts. |
| **Numbers from a damaged file** | A preset with `nan` in it loaded it, and the engine with it. The host's own parameters did the same (`replaceState` takes any text as a value), and a number that is one but far too large (a band's phase, a mark's rate) went straight to the sound. | Every number read from a state or preset goes through `numberIn` (`numberOf` for one of a list), which answers with the default for anything that is not a number, and is kept to what its knob can do; the parameters go through `dropLostNumbers` before `replaceState`; indices are clamped to what exists. | The .NJQ files, the shared rooms, Bands and Jack: fixed by the pull. Their own code still reads numbers straight from the file: 35 places in **MidiJaQ's** `Processor.cpp`, 14 in **Batchcut** (`State.h`, `Processor.cpp`), and Batchcut calls `replaceState` without looking. Take the damaged-states test over (section 23 of the host test, with single words of lists damaged too). |
| **Silent until it is loaded again** | Should a number ever be lost in the sound path all the same, it stays in every filter and echo behind it, and the track is silent for good. | `processBlock` adds up what comes out: if that is not a number, the block is silent and the window's thread starts the sound path afresh (`soundLost`). Tested by losing one on purpose. | Both: ten lines each. |
| **Numbers read with the computer's language settings** | `atof`, `strtof` and the streams follow the settings of the whole program. With Italian or German ones switched on, by the host or by any other plug-in in the project, "0.35" is read as 0: 40 of the 84 stock sounds were gone and the others different. | All of them go through `PlainText.h`; `tools/test_analysis.cpp` builds every stock sound with Italian settings on. | Fixed by the pull (the learner's file, the vibes, the learned materials); there is no other place in either. |
| **A sound named by its address** | Kept renders were found again by the address of the sound they were made from. Once a sound can be let go, another may be put in the same place, and the old render plays for it. | Every sound has a number of its own (`SampleData::serial`). | Wherever a cache is keyed on a pointer. |
| **A sound that is not there** | A set opened while a drive was not plugged in played stock sounds instead, and saving it lost the names for good. | The name is kept and saved again, the lane says "(not found)", the sounds inside the preset are tried, and the file is found again when the window opens. | Both already say which file is missing. To check: that its name is saved again meanwhile. |
| **An export that does not play what is heard** | NeoBeat's own WAV and MIDI export knew nothing of muted lanes or of the levers. | Both go into what an export is given (`RenderInputs::mute`, `levers`). | **MidiJaQ**, when its MIDI export is built: take the mutes, the levers and the swing as it is heard. |
| **An export over the one before it** | The same name wrote over the file, also while Ableton was playing it. | The whole export gets the next free number. | The shared Loops room numbers its files already. **Batchcut:** a hit dragged out again after a change is written over the first one (`BcProcessor::renderToTemp`), and with it a clip that is already in a set. |
| **Sounds missing from a preset** | Whether a preset names a sound was looked up in its text, where an "&" or an accent in a folder's name is written another way; those sounds were left out. | The values are looked at, not the text. | Wherever a file's name is searched for in XML. |
| **What a removed layer leaves behind** | Key zones went on pointing at a Drums layer that was gone, or at the one that moved up into its place. | They go, or follow it up. | Everything that names another thing by its number: MidiJaQ's tracks, the JaqRack's slots. |
| **A small preset saved over another** | The key map, pattern and Matrixxxer presets wrote over one with the same name, and two different `kick.wav` became one. | Always a new file, numbered; a second `kick.wav` gets a number as well. | Every "save" that asks for a name. |
| **A menu or a question that outlives the window** | A dismissed menu still calls back, with 0, after the window is gone; what it then touched was freed memory. | Nothing is touched before the answer has been checked, and the window is held by a safe pointer (`askName` in `Source/ui`). | The shared Loops room: fixed by the pull. **Batchcut:** `Panels.cpp` (the file list's menu) and `Display.cpp` (a hit's menu) look at the window first. |
| **A host that saves from a thread of its own** | It read the project while the window's thread changed it. | Both go to the window's thread (`onWindowThread`). | Both, if `getStateInformation` reads more than the parameters. |
| **An export's first bar** | Prepared sounds come in one after the other while the set plays; an export runs through its first bars before they are made. | The first block of an export waits for them (`waitForSounds`). | **MidiJaQ**, for its prepared lanes. |
| **The editor's thread changing what another thread reads** | The learned bodies' noise and the rubbers' tables were worked out again in place at a new sample rate while the window's own threads were drawing from them. | They are made once per rate, never changed, and shared (`RateTables::of`, `Library::shared`). | Any table that `prepareToPlay` fills and the window also reads. |
| **One scratch pad for two threads** | The scenes of the later Drums layers were copied through one `Pattern` that belonged to the processor, by the window for undo and saving and by the audio thread for playing. In a bad moment each got the other's. | The audio thread keeps the member for itself; everything else makes its own on the spot. Found by `tools/PresetStress.cpp` built with ThreadSanitizer. | **Both:** look at every member that `processBlock` writes to and anything else touches (`...Tmp`, `...Copy`, `scratch`). Take the stress test over: presets tried as fast as a mouse sweeps the list, while a thread of its own plays. |
| **Shared memory that runs out** | Bounce Delay and Friction Stretch read the hit they play again from a recorder. With more of them at once than there are recorders, Bounce Delay read from nowhere and the program ended. | An effect that is given no hit does nothing (`HitView` without samples), and a hit is only given its effects if there is a recorder for each. | The effect itself: fixed by the pull. **MidiJaQ:** look at every pool that can be empty (orbs, voices, history) with more hits at once than it holds, on many seeds. |
| **A sound's number cut to the one below it** | What a plug-in first reads of a parameter that picks from a long list (23 or more) can be a hair under the whole number, and `(int)` then takes the one before it. Half of NeoBeat's first kit played the wrong sounds for it. | Rounded everywhere (`NeoBeatProcessor::whole`), the first values set right in the constructor, and a test that plays every sound and compares names. | Both: look for `(int)` in front of a parameter's value, above all where it picks from a list. |
| **A step struck twice** | A step right on the line between two blocks was in both, if the clock adds its blocks up. | A block ends a hair early, as much as the next one begins early (`Sequencer::collect`, with `slip` for a host's clock that is a little off). | The Kit room's sequencer, in both: fixed by the pull. **MidiJaQ:** the same line in whatever else asks "is this inside the block". |
| **Levers and Jack did not reach lanes with effects** | A lane with an effect played a prepared copy of its hit, so Decay, Tone and Drive from a lever or IDM Jack were not heard. | Such a hit is played by the voice into the effect. | MidiJaQ, if a lane's prepared hit is used where the lane can be moved. |
| **Tried once more after it was opened** (23 Dec, 3.1.2) | A list that plays a row the pointer rests on: the clock for the rest went on after a quick double-click had opened the row. The row was "tried" once more with the list gone, and everything after that counted as trying: not saved by the host, not undone, and taken back later. | Whatever ends the trying stops the clock, and a list that can't be seen tries nothing. | The shared `PresetBar` stops its clock when it closes. Any new list with a preview needs both. |
| **A right-click that is a click as well** (3.1.2) | JUCE calls a button's `onClick` for the right button too, after `clicked()`. Save's right-click menu saved each time. | The button calls one of two functions of its own. | None of their buttons has a right-click menu now (looked through on 23 Dec). |
| **Play and stop saved in a preset** (3.1.2) | A preset saved while it played started by itself; one saved while it stood stopped what was playing. | Like Jack's hold, it is left alone by a preset, and a set opens silent. | Wherever the plug-in has a play button of its own that is a host parameter. |
| **Fonts and pictures that last as long as the program** (3.1.2, found by the first test on a Mac) | They were kept in a `static`. On a Mac a font that goes asks JUCE's own list of fonts to forget it; at the very end that list has gone already, and the program stops with "quit unexpectedly": the music program, every time it is closed after a NeoBeat was open in it. Windows and Linux say nothing. | They are in one `juce::DeletedAtShutdown` (`Kept` in `Source/ui/Glass.cpp`): gone with the last window's JUCE, made again for the next. | Before a Mac version of either: no `static` that holds a `juce::Typeface::Ptr`, `Font` or `Image` |
| **A set saved, opened or changed from several threads of the host's at once** (3.1.2, found by `auval -stress 20`) | Each caller may end up doing it itself, two of them at the same moment, and the memory goes. | `NeoBeatProcessor::onWindowThread`: on the window's thread if it answers, else here, and always one at a time (`turn`). `setCurrentProgram` goes the same way. | **The separate Friction Stretch and Bounce Delay do it on whatever thread they are called from** (`FxProcessor::setStateInformation`, `getStateInformation`, `setCurrentProgram`): to be put right with their new look. Batchcut and MidiJaQ: look there too |

## 3. What the audio thread must not do

NeoBeat's audio thread was watched while the whole host test ran (`tools/rtguard.c`: loaded in front of a program, it
writes down every place that asks for memory, gives it back, waits for a lock, sleeps or touches a file between
`rt_guard (1)` and `rt_guard (0)`). It found five, all fixed:

- `std::stable_sort` on the block's events. The library's stable sort asks for memory: insert into place instead.
- A table built on first use (`scaleSteps`): build it before, or make it `constexpr`.
- A copy of a learned material at every hit: room for the largest one is asked for in `prepare`.
- The first hit of a living body prepared itself: everything is prepared in `prepare`.
- `std::atomic_load` of a `shared_ptr`. It looks lock-free and is not: the library takes a lock. Use `RtPublisher`
  (`Source/engine/Rt.h`), which hands over a finished object and frees the old one on the editor's thread.

**Left to do in the others:**
- **MidiJaQ:** `prepared`, `mapState` and `loadedTracks` in `Source/app/Processor.cpp` are read with `std::atomic_load`
  in every block.
- **Batchcut and MidiJaQ, shared rooms:** `rooms/Kit.h`, `rooms/Loops.h` and `shared/InstrumentPlay.h` do the same.
- **Both:** run their host tests with `rtguard` once; it takes a minute to add (see `playBlock` in `tools/HostTest.cpp`).

## 4. Speed and memory

| Change | Before | After | In the others |
|---|---|---|---|
| A room nobody sends to rests from the start | NeoBeat took a sixth of a core for its first five seconds, with nothing playing | about a hundredth | - |
| The rooms' long answers in long blocks (`RoomBus`) | 3.2 % of a core for one room at 48 kHz | 0.3 % | by the pull |
| A learned body worked out 64 samples at a time, four partials at once (`Source/dsp/MaterialBody.h`) | 4.2 % of a core per ringing body | 1.0 % | **Batchcut's** `shared/Material.h` goes partial by partial at every sample: the same rewrite applies |
| The 24 spectral and library effects | 21.4 % of a core for one of each | 9.2 % | by the pull |
| Samples read four taps at a time (`Source/dsp/SincReader.h`) | - | - | any plug-in that plays samples at another pitch or rate |
| The voices that sound are gathered once per block, not looked for at every sample | - | - | every engine with a pool of voices |
| The sound chain stands still after three seconds of silence | 1 % of a core for a NeoBeat that waits | a few hundredths | every plug-in with a master chain |
| **Memory of one NeoBeat** | 439 MB | 156 MB, about 80 more once there are effects | the causes below |

What took the memory, and is worth looking for elsewhere: engines for layers that are not there (made in the constructor);
a second full set of 48 voices for the thread that prepares single hits (8 do); effect memory asked for before there is an
effect (**MidiJaQ** asks for the Orbs' memory, about 50 MB, at every start); one copy of every table per engine instead of
one per computer; hits kept in buffers made for eight seconds.

## 5. The window

- **A still picture and one moving line.** Waves and patterns are drawn once into a picture; only the play line and what
  it passes are painted again. The user found moving waves "a bit too animated".
- **Snappy handling.** A drag lays the picture out again on the same mouse move and sends the setting at once; the sound
  slides to it. Nothing waits for the hand to stop. This is what the user asked for: *"quick and snappy response in
  panning and parameter operations and editing"*.
- **An effect's window opens on wherever the effect is**: a slot, a lane's insert, a node or a key zone (`Ctx::openEffect`),
  with the same controls everywhere.

- **Files can be dropped wherever they make sense**, several at once: on a lane, a row, a key, or beside them for what is chosen;
  a preset opens wherever it is dropped (`openIfPreset`, `importIfFolder`, `addGridSounds`, `addKeySounds`).

## 6. Tests worth taking over

- **Damaged states** (`tools/HostTest.cpp`, section 23): numbers, words and parts of a saved state go missing or wrong at
  random; each has to open, play, be shown and be saved again.
- **By hand** (section 22): the effects' windows driven with real mouse events, and undo after them.
- **Moving knobs** (`tools/test_livefx.cpp`): every knob turned while it sounds, measuring the sharpest corner against a
  knob left alone.
- **Files dropped the way the system does it** (section 24): through the window's own `handleDragMove` and `handleDragDrop`, so
  the test fails when a part of the window is not found, which is how MidiJaQ's drag and drop once shipped broken.
- **Another language** (`tools/test_analysis.cpp`): the stock sounds built with Italian settings switched on.
- **rtguard** (part 3).
- **The same sound, faster:** after every change for speed, the old and the new code play the same thing and are
  subtracted; where phases may drift, the level in every band every 20 ms is compared.

## 7. Not carried over yet: the stand-alone Friction Stretch and Bounce Delay

The two small plug-ins in `Source/fx/` work each hit out ahead: Friction Stretch with the new tape, Bounce Delay still with the older,
offline bounces (`BounceDelay::render`). Asked 23 December: *"Bounce and friction should too"*. They are the next step; what goes into
them stands in the handoff at the top of `PROPOSED-FEATURES.md`.
