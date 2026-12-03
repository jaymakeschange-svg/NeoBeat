# Proposed features — NeoBeat and MidiJaQ

Running list. Updated as features are proposed, built or dropped. Covers both plugins plus the
shared tree; Batchcut appears only where a change touches it.

Status key: **proposed** (not specced), **specced** (design settled, not built), **building**,
**done**, **open question** (needs a decision before it can be specced).

Last updated 28 November 2026 (two entries corrected: the dense-noise layer, the house and techno presets).
Settled 26 November: MIDI export (baked), loose pool sounds (save), BassMono (whole mix), and the IDM Jack
spec.

> **Restored 27 Nov.** On the evening of 26 Nov this file was overwritten with its 09:15 version,
> erasing five later commits: the answered IDM Jack spec, the three settled decisions, interiority,
> and detector-driven placement. This is the 16:09 version (`875ad01`) with that evening's
> decisions re-applied on top. See `DECISIONS.md` for the evening's structure; where it disagrees
> with the IDM Jack spec below, **the spec below is the user's and wins.**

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

**Open next** (from the to-do list the user asked for, 28 Nov; tables below):
- MATERIAL's own player (`nsr::Material`: Strike, Render 8 hits, Send through) lacks the 16-band dense noise. It
  must use the learner's fixed bands, `ml::bandEdges`, 60 Hz - 20 kHz.
- MidiJaQ: IDM Jack and MIDI export (specced); untested "send node to"; no shipped presets.
- Shared: loose pool sounds saved with the project; BassMono over the whole mix (both specced).
- NeoBeat: drag and drop, unaudited.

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
| Stereoroom UI | proposed | engine already in its shared tree; UI not built |
| Interiority (anti-externalisation) | proposed | see above |
| Detector-driven placement | proposed | see above |
| Drag and drop | **unaudited** | may carry the same four bugs MidiJaQ had — see HANDOFF §5 |
| Preset bar (arrows, hover audition) | **built 27 Nov** | replaces the pattern dropdown; the shared bar gained an item mode for NeoBeat's built-in patterns |
| MATERIAL engine | available | `nsr::Material` now in the shared tree; no UI in NeoBeat yet |
| Orb | deferred | from stage 2 |
| Bounce Delay smoothing | proposed | |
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
| MIDI file export | specced | yes. **Baked timing** - swing written into the note positions, so it keeps its feel when dropped into Ableton. Straight-grid export not built unless asked for later |

## Shared / both

| Feature | Status | Note |
|---|---|---|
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
(REACH, for Scratch) pushes past physics: partials stretched up to 35% and jittered, shared glides up to 1.6
octaves, the elastic tension bending pitch with energy, beating to 30 Hz, swelling, and highs that ring longer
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

