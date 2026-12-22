# Decision log — Neosystem

Every decision, who made it, and where it is recorded. Append-only: a superseded decision is struck
through and the superseding one added below it, never deleted.

**Why this file exists.** On 26 November, three separate wrong answers were given about this
project's own history — the origin of a feature, the reason for a parameter count, and whether two
questions had been answered — in every case by recollection, while the document holding the answer
sat unopened. Two of those documents were Claude artifacts, invisible to `grep` from a build
container; the third was a committed file that had gone stale within two hours of being written and
was read in preference to the newer document that superseded it.

**The rule this imposes:** before stating where a design came from, what was decided about it, or
whether a question is still open — grep `docs/`. Not memory. If the answer is not in `docs/`, it
is not a decision yet, and the thing to do is ask and then record it here.

Dates are when the decision was made, not when it was written down.

---

## 26 November 2026

### BANDS — the spectral delay room

| | |
|---|---|
| **Decided** | Build it, from the Chimecho control list |
| **By** | The user, selecting item 2 off the priority ranking |
| **Recorded in** | [`research/transferable-mechanisms.md`](research/transferable-mechanisms.md) — "Chimecho", and "Shared — the convergence room" |
| **Built** | `shared/SpectralDelay.h`, `shared/rooms/Bands.h`, `shared/rooms/BandsRoom.h`, `BandsRoomUi.cpp` |

Sixteen bands is Chimecho's own band count, fixed in the research document before the learner's
noise layer was mentioned. An earlier account in chat claimed the count was derived from the
Batchcut learner's 16-band noise; that was wrong and is recorded here so it is not repeated.

**Control provenance.** Start/Finish Freq, Q, Start/Finish Len, Start/Finish feedback,
Start/Finish volume, Start/Finish LFO Speed and Width, Pan Width/Speed, Side Delay, Side Feedback,
Dry — all from Chimecho's published list. Side Delay is a *band offset*, confirmed against the
published description. The per-band interaural offset is from the SOPHIE research, not Chimecho.

### BANDS — a global Length control

| | |
|---|---|
| **Decided** | Add one; default the bank to the very short end |
| **By** | The user, from using Chimecho |
| **Reason given** | Chimecho's initial settings make the delay very long and loud, and reeling them in for the short bubbly effect is almost impossible — the controls are confusing and there is no global delay length option |
| **Shape** | Start/Finish keep their job (the shape across the spectrum); Length scales the whole bank, 1× to 80×. Defaults 1.6–14 ms |

### BANDS — the defaults, set by listening

| | |
|---|---|
| **Decided** | Feedback 0.80 / 0.90, Wet 1.0, Dry 0.4, Length 0 |
| **By** | The user, choosing render `11-ringing-wet-forward` from a set of four |
| **Settled by** | Listening. The first defaults were inaudible and no numeric check had caught it |

**The failure the harness found.** The first defaults — feedback 0.25/0.45, wet 0.45 — produced
nothing a person could hear. The user reported dry, the short default and the interaural split as
identical. They were not identical: the render measured 2.76 dB of difference from the dry
reference. But the *kind* of difference was wrong.

Two measurements explain it. Sixteen bands spread over 1.6–14 ms is a 12 ms total spread, which
sits inside the window where the ear fuses arrivals into one event. And at feedback 0.25–0.45,
band 8 damped out in four repeats — 33 ms, still inside the transient. So the bank was acting as a
comb filter: the same drum, differently coloured. Measurable, inaudible.

**Short delays only work as an effect if the bands ring.** The same band at 0.85 feedback rings for
189 ms instead of 33 — a 5 ms delay at high feedback is a tuned resonator, and that is where the
bubble comes from. The fix was feedback, not longer delays.

**Wet is not a taste control on this effect.** Measured against the dry reference:

| Setting | Distance from dry |
|---|---|
| feedback 0.80/0.90, wet 0.45 | **−3.3 dB** — the bank rings, the dry buries it |
| same, wet 0.9 | **+2.7 dB** — crosses over |
| same, wet 1.0, dry 0.4 | **+4.2 dB** — chosen |
| feedback 0.88/0.93, spread 0.8–26 ms, dry 0.5 | +6.4 dB, but peaks at 1.10 — clips |

That sign change is the finding. Below it you are equalising the drums; above it you are hearing
the bank. A polite 0.45 wet is what made the first set inaudible, so the default sits well clear of
the line rather than near it.

**Length stays at 0.** Every approved render was at the short end, and that was the original
instruction: open extremely short, reach echoes by turning one knob.

### BANDS in NeoBeat — per-pad send, not a master send

| | |
|---|---|
| **Decided** | A small send knob on each kit sound, alongside the standard utilities |
| **By** | The user |
| **Supersedes** | ~~Master send off the finished mix~~ — chosen earlier the same evening on a bad cost estimate: per-pad was priced as "days, high risk", but `renderVoices` already accumulates per-voice sends into buses for the MaterialLab rooms, so it is the existing mechanism with one more bus |
| **Status** | Not built |

### The interaural window

Fixed at 0.7–10 ms, which is what the research document specifies. An earlier build used 12 ms,
which was unjustified.

### IDM Jack — the two questions were answered on the morning of 26 Nov

~~An entry here previously claimed the answers were "held, non-destructive takeover" and
"whatever is sounding".~~ That was written from a stale copy of `PROPOSED-FEATURES.md`: the file had
been overwritten that evening with its 09:15 version, erasing the commits that recorded the real
answers. See *Restored 27 Nov* below. The answers, from the spec:

- **Overlay or replace — both, as a toggle.** Keep the written pattern and glitch over it, or clear
  it and run on kit sounds alone.
- **Source — everything in the kit.** Any lane is fair game; a burst picks from the whole kit.

### The randomiser and IDM Jack are different things

The **RANDOM room** is built, in **MidiJaQ** — one roll that reaches every room, with a per-target
reach, an on/off per target, and two hard exclusions. It does **not** exist in NeoBeat.
**IDM Jack** is a separate, unbuilt glitch mode. Conflating them was an error.

RANDOM's target list, from `midijaq/Source/app/Processor.cpp`:

| Room | Target | Reach | Default |
|---|---|---|---|
| KEYS | Zone mapping | 0.35 | on |
| KEYS | Attack / release | 0.20 | on |
| LOOPS | Chop order | 0.60 | on |
| LOOPS | Chop pitch | 0.25 | on |
| MAP | Which degrees | 0.45 | on |
| MAP | Note length | 0.30 | on |
| MAP | Traffic | 0.50 | on |
| MOD | Orb position | 0.70 | on |
| MOD | LFO rates | 0.15 | off |
| STEREOROOM | Chop places | 0.40 | on |
| STEREOROOM | Mono locks | — | **never** |
| RANDOM | Its own controls | — | **never** |

Two exclusions, with the reasons as given in the source: randomising a mono lock turns a mix
inside out and has to be undone by hand; letting the randomiser reach its own rate means its rate
randomises its rate. The struct comment names a third never-category, "the low end", which has no
entry in the list — **open: should it have one?**

### Chaos and randomisation — the settled structure

Decided 26 Nov, and it **supersedes the entry made earlier the same evening** which recorded the
randomiser as dropped outright. It was not dropped; the 19 November spec **split**. Its "one press
randomises everything" half became the global randomiser; its "speed, swing, extremity, cycling
rhythmically, landing back on the original" half became IDM Jack. What is dropped is MidiJaQ's
RANDOM room *implementation*, because it was laggy and was not controlling much.

Three separate things:

#### A — Sequence and sample randomisers. Untouched.

Batchcut's RANDOM (deals from the pool without repeating a sound until all have played), KIT's
Auto-fill / Shuffle / Random, MidiJaQ's per-row seeds and chop order. These pick **content**.
**No touching.**

#### B — The global randomiser. NeoBeat and MidiJaQ.

One press randomises the parameters of every single thing in the plugin, **once**. It is for
auditioning: press, listen, press again, until something lands. Modelled on Batchcut's kit
randomiser. In NeoBeat it reaches further than in MidiJaQ — each kit sound's own parameters, plus
the effects on the lanes. Not in Batchcut, which already has its own.

**Built clean.** `Source/app/RandomRoom.cpp` and its processor wiring (`makeRandomTargets`,
`rollRandom`, `toggleRandomTarget`) are to be **deleted**, not rebuilt on. The deletion happens as
part of building B, so MidiJaQ does not sit with a dead slot in its room list in the meantime.

#### Built 27 Nov — `nsr::Chaos`, the shared spine

`Source/neobeat/shared/Chaos.h`. One engine, two entry points: `rollOnce()` is the global
randomiser, `engage()`/`release()` is IDM Jack. What it may touch is a registered list of live
parameters — each with a range, a reach and a never-flag — which is the only way one engine can
seize "every imaginable parameter" in programs whose parameters have nothing in common.

Twenty-two assertions. Three bugs it caught, all in code written the same hour:

- **The randomiser stuck at the rails.** `rollOnce` moved each parameter *relative* to where it
  already sat, so after one press a value was at 0 or 1 and the next press clamped it to the same
  place about half the time — pressing again stopped changing anything, which defeats auditioning.
  The randomiser is a **destination** and IDM Jack is a **disturbance**; they need different
  functions, and the comment saying so was already in the file while both used the same one.
- **Repeat probability did nothing.** The window seed was mixed with the *absolute* lattice step,
  so two windows sharing a seed still produced different figures. Mixed with the step's position
  *within* the window it works: 100% recurrence at 1.0 against 0% at 0. That knob is the whole
  difference between motifs and noise.
- **One test error of mine**: a fresh rig starts at seed 1, so 200 "samples" of a reach
  measurement were 200 copies of a single draw.

**Closed 27 Nov — the RNG.** `gen/Rng.h` is now in NeoBeat's tree as `Source/shared/Rng.h`, so
`Chaos.h` and `Ceiling.h` are in all three and each compiles in each.

**Closed 27 Nov — level.** Limiting on the output, decided by the user over a feedback ceiling.
`nsr::Limiter` in `shared/Ceiling.h`: lookahead with a flat peak hold, fast attack, slow release,
and the knee underneath as a last resort. The moderate render needed 5.2 dB and now lands exactly
on the ceiling instead of at 1.75.

Three faults on the way, all in the limiter and all mine. The envelope started at **zero**, so
every render opened by fading up from silence through the release time and the "worst reduction"
reading was that startup ramp rather than anything the music did. Then the gain was computed from
the sample arriving rather than the loudest in the lookahead window, so a peak landing late in the
window had no time left to be reduced. Then the peak hold **decayed during** the window, so the
gain chased a target rising away from it and never arrived. A hold has to stay flat until the
delayed output has passed the peak.

**The knee is now shared.** `nsr::safetyKnee` in `shared/Ceiling.h`, lifted from NeoBeat's
`Engine::safety` with the arithmetic unchanged; `Engine::safety` is a one-line alias. Note that
`dsp/Metal.h` has a function of the same name doing a different job — it bends toward 1.8, not 1.0
— and is deliberately **not** merged.

**The panel, 27 Nov.** `shared/rooms/JackRoom.h` and `JackRoomUi.cpp`: ON, ROLL, RESTORE, the
lattice division, the seven settings, the five axis toggles, and the target list with the
never-targets struck through. Plain on purpose — enough to play with, so the room it becomes can
be drawn once it is known what the thing wants.

#### Wired into MidiJaQ, 27 Nov

JACK is room 6 of 7, in RANDOM's slot. `Source/app/RandomRoom.cpp` and `.h` are **deleted**, with
`makeRandomTargets`, `rollRandom` and `toggleRandomTarget` gone from the processor. The panel's
ROLL button is the global randomiser.

**What the old randomiser actually did**, found on reading it before deleting it. Of its twelve
listed targets:

| Target | What it did |
|---|---|
| KEYS zone mapping | **nothing** — no handler |
| KEYS attack / release | **nothing** — no handler |
| MAP traffic | **nothing** — matched no branch |
| LOOPS chop pitch | fell into the `room == "LOOPS"` branch and re-rolled the chop order |
| MOD LFO rates | fell into the `room == "MOD"` branch and moved the orb |
| the other five | worked |

Six of the ten active targets were dead or duplicated a sibling, and it used
`juce::Random::getSystemRandom()`, so no pass was ever reproducible and "landing back on the
original" was never possible. That is the whole of "wasn't really controlling much", and it
settles the delete-and-start-clean decision.

**What is registered now.** Eleven targets, every one of which does something: `LINE` traffic,
dialect, accent, gate and swing as plain floats — traffic included, which the old list named and
never touched — plus `MAP` which-degrees and note-length, `MOD` orb position, `LOOPS` chop order
and `STEREOROOM` chop places as actions, and the two never-targets. Four are **deliberately left
out and named in the source**: KEYS zone mapping and attack/release (the instrument is a const
`shared_ptr`), LOOPS chop pitch and MOD LFO rates (no handle on the processor). A registered
target that silently does nothing is the bug this replaces.

**`nsr::ChaosTarget` grew an escape hatch** for this: `apply`, `keep` and `giveBack`, for the
things that are not a single float — a permutation, an integer row, a pair of orb coordinates.

**Jack runs on the message thread**, driven by the panel's timer from a transport position the
processor publishes. `advance()` walks a vector of `std::function` and can allocate, so it has no
business in `processBlock`. It seizes parameters, which need the right beat rather than the right
sample. The retrigger and micro-timing events it reports have **no audio-thread path yet**.

**Pre-existing, found not caused.** MidiJaQ's host test fails 5 of its checks on every seed — and
fails identically at the commit before any of this work. Notes not sending, accent not changing,
undo and redo, two lines on their own channels. Unrelated to Jack, and it means pushes have been
going out with it red.

#### Where `nsr::Chaos` conflicts with the IDM Jack spec

Found 27 Nov, once the spec was restored. The engine was built the evening before against the stale
file and gets four things wrong. **The spec is the user's and wins.**

| The spec says | `nsr::Chaos` does |
|---|---|
| Parameter chaos **must be an overlay applied at playback — per-hit offsets over the stored values, never written back.** "Cheap to get right at design time and expensive afterwards." | **Writes back** to the live values and restores them on release. Saving a project while held saves the scrambled values; editing a parameter while held is clobbered on release; closing the editor while held (it is driven by the panel's timer) leaves them scrambled |
| **Each repeat in a burst gets its own parameter offsets** — what separates it from an ordinary stutter | Seizes globally at a lattice step; every hit until the next step shares one value |
| **Motifs need a memory, not just a seed.** Per-position randomness gives texture. A **figure buffer** stores which lanes, which positions, how many retriggers *and the parameter moves*, and replays stored figures with some probability | Seed plus repeat probability only. The claim made that evening — that repeat probability "is what makes motifs rather than noise" — is contradicted by the spec |
| **Overlay or replace, as a toggle** | Not built |

What survives unchanged: the lattice, the seed per window, density, extremity, the never-list,
self-randomise, and the global randomiser's `rollOnce()` — which **should** write back, because the
randomiser is a destination and the spec's overlay rule is about Jack.

**Consequence for the architecture.** An overlay applied per hit belongs where hits happen: in the
engine, on the audio thread, at voice trigger. That also removes the message-thread driving, the
save-while-held problem and the editor-closed problem in one move — they all came from writing
back.

#### C — IDM Jack. A room. NeoBeat and MidiJaQ, later JaqRack. Not Batchcut.

Switch it on and it takes over: continuous, uncontrollable seizures of every parameter and feature
in the plugin. The chaotic version of B, with options.

Settings, all approved 26 Nov:

| Setting | What it does |
|---|---|
| **Seizure targets** | Which of pitch, parameter, effect, retrigger, micro-timing it may grab — with a never-list for what it must not |
| **Density** | How often the lattice fires at all |
| **Extremity** | How far each seizure goes when it fires |
| **Repeat probability** | Whether the next window re-rolls or repeats — this is what makes motifs rather than noise |
| **Lattice division** | 16th-triplet is the default; 32nds and straight 16ths are different characters |
| **Self-randomise** | It rolls its own settings on switch-on, with a depth control so it can be mild or total |
| **Recovery** | How it lands back on release: hard cut, or decay over a bar |

Plus the base behaviour already specced: the invisible swung lattice (randomness decides whether
and how much, never where), held control with the original pattern restored on release and never
altered, seeded so a pass can be recovered, and three randomisation axes — pitch, parameter and
micro-timing in the 1–100 ms window.

### What NeoBeat has instead

A random *modulation source* (`ModSrc::Random`), draggable from the dock onto any knob, with
`randBeats` and `randScope`, saved in project state. Plus `panRandom` on Bounce Delay. No
randomiser.

### Documentation discipline

| | |
|---|---|
| **Decided** | Everything discussed gets a record in a document, and that document gets referenced specifically. Everything from November onward backed up into the repo |
| **By** | The user |
| **Implemented** | This file, [`REFERENCES.md`](REFERENCES.md), provenance headers in each module naming the spec it was built to, and the research documents committed as markdown |

---

### Restored 27 Nov — `PROPOSED-FEATURES.md`

On the evening of 26 Nov, rebuilding the docs, the file was taken from its 09:15 commit and copied
over all three trees. That erased five later commits: the answered IDM Jack spec (849e695,
db02512), the three settled decisions (eed01a7), interiority and detector-driven placement
(6851506). It is why the user had to say "I already answered those questions" while the answers
could not be found — they had been deleted.

Restored from the 16:09 version (`875ad01`) with the evening's decisions re-applied on top. The
lesson is the same one this file exists for, one level down: the newest version of a document has
to be found by asking git which commit is last, not by remembering which one was read first.

## 27 November 2026 — the test build: the randomiser and IDM Jack in NeoBeat

**Asked (the user, 27 Nov):** both today, to test. *"Do rando first, and after that do jack. Do not
give two separate downloads. Only ship when both are finished."* The repo is made public so the
Windows build runs. On Jack's targets: *"per pad. So in the jack room, there should be an option to
choose which pads are going in. Meaning, if I choose the kick, all its parameters are affected."*
On the panel: *"no need for a fancy UI, just make it usable for a test."*

Both live in a fifth NeoBeat room, **JACK** (`Source/ui/JackRoom.cpp`). MidiJaQ is not in this
build — see the end of this section.

### B — the global randomiser: ROLL

`NeoBeatProcessor::roll()` → `nsr::Chaos::rollOnce()` over sixteen lane targets → `rollPad()`.
One press, every included lane once: its own parameters, through the host parameters so the host
sees them, and the parameters of every effect already on that lane (library effects, Bounce Delay,
Friction Stretch). It **writes** - a destination, not a visit - and each press is **one undo step
in the JACK room**. Left alone, deliberately: which sound is on a lane, which effects are on it,
choke, mute. Changing those is rebuilding the kit, not auditioning it.

| Parameter | How far one press moves it |
|---|---|
| tune | half its range (±12 st of travel) from where it is |
| decay, drive, hollow | 80 % of range, from where it is |
| tone, evolve | anywhere |
| pan / width | 60 % / 70 %, from where it is |
| level | **a fixed window, −9 to +1 dB, picked fresh each press** (see below) |
| lane effects | library effects 80 % of each declared range; Bounce and Friction across set ranges |

**Changed during testing — level.** First built as a walk (reach 0.2, about ±6 dB from wherever it
was). The first snapshot landed a lane on +6.0 dB, the ceiling, at the first press; a walk drifts
some lanes towards silence and pins others over a dozen presses. Claude's call, recorded here.

### C — IDM Jack, built to the spec in `PROPOSED-FEATURES.md`

**Where it runs.** On the audio thread, in the workstation (`Source/engine/Workstation.h`), with
the engine in `Source/shared/JackCore.h` (`nsr::JackCore`: lattice, windows, figure buffer, per-hit
offsets; realtime-safe, no allocation). Not on `nsr::Chaos`, which was ruled out for Jack on 26
Nov because it writes parameters back.

| Spec item | How it is built |
|---|---|
| Parameter chaos is an overlay, never written back | Offsets go onto the copy of a hit's settings `hitPad` already makes. Nothing stored is touched; release is the return to the original by construction. **Tested** (below). |
| Each repeat its own offsets | Every hit of a burst carries its own drawn offsets. Pattern hits of an included lane get offsets too, keyed on where they fall, so a pass replays the same from its seed |
| The lattice: 16th-triplet swung, invisible | `division` per beat (1/4, 1/6, 1/8, 1/12; 1/6 default), swing within the group. Bursts are planned when their step is reached and fire sample-accurately, however a step falls across blocks |
| Density, extremity, repeat probability, windows | As specced: a window of steps shares a seed; repeat decides whether the next window reuses it |
| Figure buffer (motifs need a memory) | RECALL: how often a burst replays a stored figure instead of a new one; MEMORY: how many it keeps (1–16). Recalled figures drop lanes no longer included |
| Overlay or replace — both, as a toggle | OVERLAY / REPLACE. Replace silences the written pattern (sequencer, Layermax, follows) while held. KEY MAP marks keep playing: they are held notes with their own endings, and cutting them could leave one sounding |
| Held primary | ON. Chaos while on; let go, the original back on the next block |
| Recovery | 0 = hard cut. Above that: no new bursts, and pattern-hit offsets fade out over that many bars. Without a transport there is nothing to fade over, so it cuts |
| Self-randomise, with depth | Rolls Jack's own settings at switch-on, at that depth, **seeded by the pass** - so a locked seed replays the same rolled settings too. Never reaches itself, the lanes or the seed |
| Seizure targets — per pad | LANES: sixteen toggles, ALL, NONE. A lane in is all of its parameters in. Nothing in + overlay = the plain kit, sample for sample (tested) |
| Never-list | The lane toggles plus the axes. Never seized at all: which sound, which effects, choke, mute |
| Micro-timing 1–100 ms | TIMING sets the latest a hit may land |
| Capture in Ableton | ON is also the host parameter **"IDM Jack"** - map it to a pad or a key, or automate it, and record the output |

**What reaches which lane.** Pitch, pan and level reach every hit. Decay, tone, drive, hollow,
evolve and width shape the synthesis, so they reach live voices only: a lane whose effects need its
sound **prepared ahead** (Friction Stretch, the spectral library effects) hears pitch, pan and level
from Jack and not the rest. Said in the PARAM axis's tooltip.

**Burst hits enter as played hits, not as pattern hits.** Two consequences. A burst hit on a lane
whose spectral effect has no prepared copy of the sound yet can be late by up to 43 ms per effect,
and NeoBeat's existing notice about that ("ONE HIT NEEDED A SHORT BUFFER") may appear once - the
same as for a key press. And hits played by hand (KEY, PADS) get their offsets keyed on the hit
count as well as the position: they all arrive at the block's position, so without it every press
on a lane would get the same offsets (found reading the code, 27 Nov, before testing).

**The EFFECT axis is off in NeoBeat.** Lane effects are prepared ahead of the hit, so there is no
per-hit effect parameter for Jack to move; the switch is left off the panel rather than shown doing
nothing. In MidiJaQ it has things to act on.

**Output limiting** (asked 26 Nov: *"Limiting on the output"*): `nsr::PeakLimiter` in
`Ceiling.h` - zero latency, instant attack, 120 ms release - sits in front of the safety knee in
`Engine::finishMix`, in only while Jack works and for a second after. Off, it multiplies by exactly
1. At full density and extremity on the test kit it never acted (peak 0.60): it is a guard.

### Claude's calls in this build — for the user to keep or overrule

1. **A new seed at every switch-on**, shown on the panel; **LOCK** keeps it, so a take worth keeping
   can be played again. The spec says "seeded so a pass can be recovered" and nothing about when the
   seed changes.
2. **Self-randomise does not move the knobs.** The panel keeps the user's settings; what the pass is
   actually using is shown on the status line. Moving the knobs would make the settings drift
   further with every switch-on.
3. **ON as a host parameter.** For mapping and for capture. It is saved with the session like any
   host parameter, so **loading a state lets it go** - a session saved mid-seizure would otherwise
   open seizing (found by the host test, below).
4. **Jack's lane list is ROLL's lane list.** One list of which lanes are in, for both. The user
   asked for per-pad choice in the Jack room; sharing it with ROLL was not asked.
5. **Burst hits play through the same path as any played hit**, so they advance the per-hit random
   seed the kit's own variation uses. After a release the stored parameters are exactly as they
   were; the hits after it are not sample-identical to a run that never engaged Jack, in the same
   way any extra played note makes them differ.

### Tests

| Test | Result |
|---|---|
| Jack off vs the engine before any of this work (`7a3835b`), three presets, and kit 3 (14 body lanes) | **Bit-identical** |
| `tools/test_jack.cpp` - the real workstation: overlay never written back (after a held pass, after release); nothing included = the plain kit, sample for sample; replace silences the pattern; same seed = same pass, sample for sample, and a different seed differs; hard cut idle next block; recovery idle after its bar; no transport = no bursts; one-bar loop keeps firing; full density and extremity under full scale | **All pass**, added to the Windows CI |
| `NeoBeatHostTest` with ROLL, Jack held/let go, random Jack settings and lanes in its random edits, the JACK room in its room tour and monkey, and a check that a held state opens let go. Now takes a seed (`NeoBeatHostTest 20 <seed>`) and replays a saved state (`--state file`) | Seeds 7, 2026, 31337, 5, 1234 on the final code: **all pass**. Seed 7 failed before the body fix below |
| The existing engine tests: `test_sequencer`, `test_room`, `test_analysis`, `test_livefx`, `test_fx`, `test_workstation` | **All pass** |
| `NeoBeatSnapshot` 19–21: the room idle, held (bursts and seizures counting, three lanes out, self-rolled settings shown), and a lane after ROLL | Looked at |

### Found and fixed on the way

- **Pre-existing: MaterialLab body sounds went NaN at +72 st and above.** Found by the host test on
  seed 7, in KEY mode: a high MIDI note transposes a lane by up to about +67 st on its own. Eleven of
  the forty body and rubber sounds broke (Clank and PVC Pipe variants). Cause: the body model
  (`Source/dsp/MaterialBody.h`) scales an elastic pitch term by energy relative to frame 1; that far
  up every mode is damped to nothing by frame 1, the ratio runs to 1e19, and `log1p` is handed less
  than −1. Bounded both; all forty finite at every transposition tried; output **bit-identical** to
  before on the kit with fourteen body lanes. Jack made it easier to reach (its pitch axis adds up to
  ±12 st), which is how it surfaced. A NaN in a DAW can silence the track it sits on until reload.
- **A one-bar loop stalled the lattice** (mine): a jump back re-aimed only when more than four
  beats out. Now any jump back re-aims. Test 7.
- **A test of mine was wrong**: its "plain kit" reference had Jack held from −1 s, which made three
  checks fail against a corrupted reference. Fixed before any result was used.

### Not in this build

- **MidiJaQ's Jack** still runs on `nsr::Chaos`, which writes back - the flaw recorded above. It is
  to move onto `JackCore` next; not touched here, so MidiJaQ is unchanged by this build.
- The EFFECT axis in NeoBeat, and offsets on lanes with prepared effects beyond pitch, pan and level.
- The panel is a test panel, per the user.

---

### Next in the same build: BANDS with per-lane sends, and the preset bar (27 Nov, 11:38)

**Asked (the user):** *"I want you to include the bands, per pad sending, and preset menu."* In
the same NeoBeat build as ROLL and Jack - still one download.

| Question | Answer (the user, 27 Nov) |
|---|---|
| Which preset menu? | **Batchcut's preset bar** - arrows, and a list that auditions on hover and puts back what was loaded if nothing is clicked. The shared component, so the family stays standardised. Not the category browser (still proposed) |
| Where does BANDS live? | **A window**, opened from the header next to FRICTION and BOUNCE, as NeoBeat's effects already are. Not a sixth room |
| The send | A small knob per lane, with the lane's standard utilities (decided 26 Nov, "BANDS in NeoBeat - per-pad send"), plus an ALL control so every lane can go through at once |

**Then, 27 Nov 12:47-14:42 (the user):** *"did you include the techno and house new presets for
batchcut and neobeat?"* - no, in neither. *"Finish working on neobeat, dont build yet, and ship it
with those presets."* So NeoBeat ships with them; Batchcut's are on the to-do list
(`PROPOSED-FEATURES.md`, last section).

#### How BANDS was built

- **A lane's send keeps the by-ear balance.** The defaults were chosen with the drums going
  *through* the bank (wet 1.0 over dry 0.4). As a send, a lane at *s* puts *s* of itself on the bus
  and keeps `1 - s(1 - Dry)` of its direct path; the bank adds wet only. So a lane at full sounds
  the way the bank was set by ear, and at 0 nothing about it changes. The window's **Dry** knob is
  therefore "how much of a fully-sent lane's own sound remains". Claude's call.
- **Where the send taps**: at the one place each sound path adds a lane to the mix - live voices,
  prepared copies, live effect units (`BandSend` in `Rt.h`). So a lane with effects sends its
  *effected* sound. Not lane-separated, so not sent: a MaterialLab place's room return, and
  MATRIXXXER marks.
- **ALL** (host parameter "Bands All") sends every lane at least that much. Each lane's knob is the
  host parameter "N Bands"; the bank's settings and band positions save with the session.
- **Costs nothing unused**: the bank runs only while something sends or its tail rings, and stops
  after half a second of silence. **Exports include it** (stems too).
- **ROLL leaves the send alone**: it is a routing utility, like mute or choke, not a sound
  parameter. Claude's call.
- **Header re-spaced** to fit the BANDS button: the LCD keeps its width (a first try narrowed it
  and truncated the pattern name - caught in the snapshot), the space came from around MASTER.

#### How the preset bar was built

- It is Batchcut's shared component. NeoBeat's patterns are built in, not files, so the bar gained
  an **item mode** (a list of names, loaded by index) beside its folder mode; Batchcut and MidiJaQ
  use the folder mode, unchanged. **The audition length became settable**: Batchcut's 1.2 s is under
  a bar of a NeoBeat pattern, so NeoBeat plays one bar at the current tempo.
- **What it lists**: the 144 factory patterns, then the ones saved with SAVE (still marked MINE |).
- **Hover**: a row loads into the current scene and plays; moving off the list puts back the
  pattern, swing, tempo and number that were there; a click keeps it. With the host stopped, the
  audition runs NeoBeat's own transport (a flag, not the host parameter "Run", so nothing is written
  to the host's automation). Hovering loads count as edits, so they can leave steps in the room's
  undo history.

#### The house and techno patterns — 129 to 144

Written from `docs/research/New jack swing parts and grooves.md` (MidiJaQ tree), "House and techno
invert which lane carries the motion". **Appended after the 128**, so no existing pattern or number
changes (checked: the first 128 are identical to before).

| # | Name | Style it follows | BPM | Swing |
|---|---|---|---|---|
| 129 | Chicago Jack | Chicago house: 4-floor + extra offbeat + ghost kick, snare and clap on 2 and 4, clap on step 16, alternating 16th hats, 707-style rim on even 16ths | 122 | 0.52 |
| 130 | Piston Floor | Chicago house | 124 | 0.54 |
| 131 | Warehouse Stab | Chicago house, stabs between the kicks | 123 | 0.53 |
| 132 | Garage Shuffle | Garage house: the shuffled one; extra kick in bar 2; clap 4 % of a step early, beat 4 of bar 2 pushed 12 % (the "jack"); noise hit after kick 1 | 122 | 0.74 |
| 133 | Jersey Sunday | Garage house, stabs | 121 | 0.72 |
| 134 | Night Bus Garage | Garage house | 123 | 0.70 |
| 135 | Pearl Basement | Deep house, Detroit-style cross-rhythm rim | 120 | 0.56 |
| 136 | Swing House | **Crossover**: house skeleton + new jack swing's snare on 2 late / 4 straight, swung pickup kick at the bar's tail, triplet hat roll at the phrase end | 120 | 0.66 |
| 137 | Motor Grid | Detroit techno: invariant kick, two hat layers, a dotted-eighth clank layer | 124 | 0.57 |
| 138 | Belleville Steel | Detroit techno: cross-rhythm rim never on a kick | 122 | 0.58 |
| 139 | Assembly Line | Detroit techno, 5- and 7-step layers | 125 | 0.56 |
| 140 | Clank Polymeter | Detroit techno: 3, 5 and 7-step layers at once | 126 | 0.58 |
| 141 | Minimal Rubber | Minimal techno | 128 | 0.55 |
| 142 | Click Floor | Minimal techno | 130 | 0.56 |
| 143 | Tunnel Pressure | Club techno: a low lane kept off the kick steps (a contemporary tech-house rule, not 1980s practice - the research says so) | 132 | 0.57 |
| 144 | Swing Techno | **Crossover**, as Swing House, on a techno skeleton | 124 | 0.62 |

Rules every one holds (checked by a program, not by eye): the kick on every beat; the open hat on
every offbeat eighth; the rim never on a kick; swing inside NeoBeat's 0.50-0.75. **No fills** - the
research's techno arrangement rule is that a fill every 8 bars is already too many. Swing is
NeoBeat's own scale, the MPC one (0.50 straight); the skeleton sits on even 16ths, which swing never
moves, so only the 16th hats swing, which is the scope the research describes for these genres.

**Limits, said plainly.** The figures are magazine craft recipes, not measurements (the research
found none), so they are defaults to trust your ears over. A pattern can't tune a lane, so garage's
"extra kick tuned down two semitones" is on the Kick 2 lane at whatever the kit has there. The
garage "jack" push is on the Snare lane, because a nudge applies to a whole lane and that one hit
needed more than the clap's. Nobody has listened to them yet.

#### Found on the way

- **The host test died, not stalled**: the monkey clicked the preset bar, whose list opens as a
  desktop window; the test's virtual display has no window manager and refused it (X `BadAtom`),
  and the process exits. A test-environment limit - the same list works on Windows in Batchcut.
  The monkey now leaves the bar's list alone, as it already did combo boxes, and section 6b tests
  the bar's real wiring in NeoBeat: load, put back (pattern, swing, number), audition on and off.

### Tests for this part of the build

| Test | Result |
|---|---|
| Every send at 0 (BANDS in the build) vs the engine before any of this work, kits 0 and 3 | **Bit-identical** |
| `test_jack` section 9 - BANDS: sends at 0 = the plain kit and the bank never runs; a lane sending runs it and changes the sound; ALL; wet 0 leaves a fully-sent lane at its Dry level (measured 0.0234 against 0.0225 expected - the difference is the room returns and marks, which are not sent); the bank stops once its tail dies | **All pass** |
| House and techno rules, by program; the first 128 patterns unchanged | **Hold** |
| All engine tests | **Pass** |
| Host test with the bar's item mode (4b), its wiring (6b), BANDS sends and ALL in the random edits and the window in the room tour | Seeds 7, 2026, 31337, 5, 1234 on the final code: **all pass** |
| Snapshots 22-25: a lane's BANDS knob, the window, ALL following its parameter (it did not at first - fixed), the bar at 1/144 | Looked at |


## 18 December 2026 — NeoBeat 3.0, step 2: the sound engine, built

The design is the user's (`PROPOSED-FEATURES.md`, "The sound engine (step 2), decided 18 Dec", and his words in
"The sound engine (the user, 18 Dec, 12:26 and 12:29)"). What follows is how it was made, and the calls made on the
way, each with what was measured. Code: `Source/dsp/MasterChain.h` (the chain), `Source/dsp/ChainSettings.h`,
`Source/dsp/airwindows/` (the five ports), `Source/dsp/Disperser.h`, `Source/dsp/SincReader.h` (fix N1),
`applyLaneTone` and `LaneOut` in `Source/engine/Engine.h` and `Rt.h`, `LaneTone` in `Project.h`,
`Source/ui/ToneWindow.cpp`, the lane effects in `Source/ui/Inspector.cpp`. Tests: `tools/test_chain.cpp`,
`tools/airwindows/null_test.sh`, section 13 of `tools/HostTest.cpp`.

### Claude's calls in this step - for the user to keep or overrule

| Call | Why, and what was measured |
|---|---|
| "Kit bus" in the chain read as the point where the lanes meet, not as the old glue | The old `KitBus` (compression and saturation at 0.4, no control) is gone; the bus compressor has its place. The project's `glue` value is still read and saved so old projects load, but it is not heard. N1 found the glue to be the third hidden effect. |
| The transient knobs (the mix's and each lane's) read -1 to +1, and above zero stop at Point +0.8 | Measured on single hits and on factory patterns: the lift of the attacks grows up to Point +0.8 (a kick's crest +4.1 dB, a snare's +4.5 dB); past it Point's slow follower never catches up and it lifts the whole sound instead (+6 dB of level at +1, the crest back where it was). |
| The mix's transient designer starts at +0.50 (Point +0.4) | On 12 factory patterns: +0.43 dB of crest on average at +0.25, **+1.17 dB at +0.50**, +2.51 dB at +0.75. "A moderate attack lift": the middle one. |
| A lane's transient knob works on the lane's own bus, after everything the lane plays | Its voices, its prepared hits (inserts made ahead, windows) and its live effect units all sum there (`LaneOut`), so the knob is never silently bypassed when the lane has inserts. Measured in all three cases (`test_chain`, section 3). |
| The EQ's harmonic stage: a soft curve (tanh, drive 2) on each band, weighted by the fourth power of the boost | Stonefire's own filters already add harmonics as a band is boosted (a loud 100 Hz tone's 3rd at -33 dB with Stone at 0.75, -30 dB at full). The stage adds 0.1 dB to that at 0.75 and takes the 3rd to -17 dB at full: "without audible distortion, unless the knobs are pushed to their limit". |
| ClipOnly2's look-ahead is reported to the host | ClipOnly2 delays the sound by one 44.1 kHz sample (1 at 48 kHz, 2 at 96 kHz). NeoBeat reports it (`setLatencySamples`), so Ableton lines the track up; the WAV export drops it, so a file starts on the grid. |
| Amounts below 0 mean "the sound's own" | A lane's Body, Fat and Space start at the sound's own amount when first switched on (a sample's: Body 35%, Fat 35%, Space 20%); turning the knob sets the lane's own. |
| The old "the sound's own room" (place -2) plays dry | The user, 18 Dec: a MaterialLab sound no longer brings its own room. A project that stored -2 now plays with no room. |
| Fix N1's resampler: 24 taps, Kaiser window, 16 cutoff tables | 16 taps left 18-20 kHz 1-3.6 dB down; 24 taps are flat to 18 kHz (-0.04 dB), -0.4 dB at 19 kHz, -1.7 dB at 20 kHz, and a 20 kHz tone in a sample tuned up 7 semitones folds back at -73 dB (linear interpolation: -4.2 dB). Used for the voices, prepared hits, the render worker's sample conversion. Not yet for an effect unit playing a prepared hit at another pitch: it copies the whole hit at once on the audio thread, where 24 taps would cost too much at once. |

### Found and fixed on the way

- **A sample could play in a room nobody chose.** A voice set its MaterialLab place only for the built-in sounds, so a
  sample kept the place of whatever that voice had played last: after a MaterialLab kit, a dropped sample could come
  out of the "calibrated" room (RT60 1.4 s, 30% wet). It fits the "weird reverb" the user heard (N1). Every voice now
  takes its lane's Place as it starts; `test_chain` checks a sample after a MaterialLab sound in a room.
- **The IDM Jack test caught the lane switches being written into the stored kit** (the first version laid them
  over the engine's pads every block). They are now laid over each voice as it starts, and by the render worker over
  each hit it prepares (`RenderService::laneOf`), so the kit itself is never written.

### Measured (tools/test_chain.cpp and the preset renders)

| What | Result |
|---|---|
| The five Airwindows ports against the originals (`tools/airwindows/null_test.sh`) | Sample-identical: BussColors4 27.1 M samples, Logical4 15.0 M, Point 13.5 M, Stonefire 22.6 M, ClipOnly2 1.5 M; a changed exponent in Point is caught |
| A raw kick on a lane with every effect off | The kick itself: the difference is -112 dB, the crest 15.33 dB both |
| Each lane switch: Hollow, Body, Fat, Space, Place | On: the sound changes. Off with its amount set: bit-identical to the raw kick |
| The chain at Colour 0%, the rest off, the EQ flat | The mix unchanged (-145 dB, after the one-sample look-ahead) |
| The eight colours | All differ; the closest two, Vibe and Tube, by -33 dB |
| The master volume after the colour | Half the master is the same sound 6 dB down, exactly |
| The transient designer's ceiling (6 dB) | Holds: clicks after silence come out +6.00 dB |
| The peak control | A mix 12 dB over full scale comes out with its peak at 0.955 |
| The disperser (32 stages at 200 Hz) | Every level within 0.0000 dB; 200 Hz arrives 276 ms late, 5 kHz 0.03 ms |
| The chain at its defaults, against no chain | Level +0.4 dB, crest +1.1 dB; it costs 0.9% of one core (1.2% with the EQ boosted) |
| All 251 factory presets against step 1 | Every one changes. Patterns: 3.5 dB quieter on average (2.9 to 4.5), peaks 2.2 dB higher: the crest 18.9 -> 24.6 dB. The quieter level is the character stage being off: with Body, Fat and Space on at the sounds' own amounts the same patterns measure -25.0 dB, without them -28.4 dB; the chain itself adds 0.4 dB |
| The busiest factory pattern | 16.5% of one core, down from 20.8% (the character stage off saves more than the chain costs) |

## 22 December 2026 — NeoBeat 3.1 after the first tries: every key, at once, and an empty start

What the user asked for once NeoBeat 3.1 was in Ableton, and how each was made. Code: `Workstation.h` (`KeyRun`,
`armRun`, `gridRun`, `scheduleGrid`), `Project.h` (`gridKeys`, `inUse`), `PluginProcessor.cpp` (`startEmpty`),
`ProjectIO.h`, `Inspector.cpp`, `Frame.cpp`. Tests: section 19 of `tools/HostTest.cpp`.

| Asked | Made |
|---|---|
| 19 Dec, evening: *"The plan was for Key mode to allow any sequence to play from whatever key I want, not just from c3"*, then *"no, key mode auto maps across the entire range, not just from c3 up"* | KEY mode maps every key the layer hears; C3 plays the sequence as written, C1 two octaves down. A key map zone "A Drums sequence" narrows it to that zone's keys, with the zone's root as written. |
| 19 Dec, evening: *"there's a slight delay when pressing the key"* | A sequence starts at once by default; the wait for the next bar (or beat) stays as a choice. |
| 19 Dec: *"I want the plugin to start fresh everytime"*; 22 Dec: *"100% clean and empty, only with the tab of the function I choose from the startup, or whatever architecture a preset has"* | A new NeoBeat holds nothing from its very first block, before any window opens: no layer, no pattern, nothing sounding, even inserted while Ableton plays. The layer panel shows only what was chosen or what the preset holds. Saved while still empty, it reopens empty on its start screen. |
| 22 Dec: *"Always save as a numbered file"* | As it was: no "Save over" item. |
| 22 Dec, latch: a different key moves the pitch and keeps playing, only the same key stops it: *"Yes"* | Made so, for Drums sequences and for Layermax patterns. |
| 22 Dec, Layermax patterns on keys get hold or latch, a start and a group: *"Yes"* | One set of these for the Layermax layer, shown on a key map zone "A Layermax pattern". |

**What had to change to do it.** A Layermax pattern played from a key used to run only while the main sequence ran, on
the main sequence's position, and could skip its first column. It now has a clock of its own, as a Drums layer's keys
have: from its first column, with Ableton stopped or playing, whether or not the main sequence runs, and each stops the
other when they share a group.

**Measured.** Host test, 145 checks a run. A Layermax pattern on E1 with Ableton stopped: silent before the key, 0.145 at
its peak in the 85 ms after it. A new NeoBeat inserted while Ableton plays: no hits in three seconds, the loudest sample
at -145 dB (the dither).

## 19 December 2026 — NeoBeat 3.1, steps 7 and 8: presets and sequence keys, built as one

**Asked (the user, 19 Dec, 11:06):** *"combine steps 7 and 8, then give me a working windows version to test before
step 9 preset design"*, and (11:09) *"put a notation with the neobeats build so it doesnt replce my current working
one. neobeats version3.1"*. So this build is **NeoBeat 3.1**, a plugin of its own beside the installed NeoBeat: plugin
code `Nb31`, bundle id `com.marbelite.neobeat31`, files `NeoBeat 3.1.vst3` and `NeoBeat 3.1.exe` (`CMakeLists.txt`).
Ableton lists both; a set saved with 3.1 opens in 3.1, an old set keeps opening in NeoBeat. The presets folder is the
same one. The Windows download holds NeoBeat 3.1 and `docs/INSTALL-3.1.txt` only: Friction Stretch and Bounce Delay
are left out so the installed copies stay as they are (`.github/workflows/build.yml`, artifact `NeoBeat-3.1-Windows`).

The designs are the user's: fix 7 (*"an omnisphere style preset menu with genres and hashtags"*, *"NOT A DROPDOWN"*,
the pattern menu as a small window, the kit menu gone), fix 8 (audition only once the mouse rests, never a queue,
the host told nothing until a click), fix 1 (a taken name gets 01, 02), and fix N2 with his answers of 18 Dec (held by
default; *"On the bar, meaning wherever the bar is in ableton, is where the sequence starts. Transpose is an option,
starts auto on"*). Code: whole presets in `Source/plugin/PluginProcessor.cpp` (`savePreset`, `openPreset`,
`readPresetInfo`, `applyState`, `setQuietly`, `endAudition`, `saveLayer`, `kitIntoLayer`, `editPresetInfo`, the
ratings); the browser in `Source/ui/Browser.cpp`; SAVE and its menu in `Source/ui/Shell.cpp` (`Header`); the pattern
window in `Source/ui/KitRoom.cpp`; the sequence keys in `Source/engine/Project.h` (`SeqKeys`), `Workstation.h`
(`KeyRun`, `keyDown`, `keyBlock`), `ProjectIO.h`, the Drums room and the keyboard strip (`Frame.cpp`). Tests: sections
6b, 18 and 19 of `tools/HostTest.cpp`; snapshots 46 to 49.

### Claude's calls in step 7 (presets) - for the user to keep or overrule

| Call | Why |
|---|---|
| The format | A whole preset is one .NJQ: the shared format (version 2) with a `NEOBEAT` part, format 3, holding every layer's state and every sound it plays as FLAC inside the file. Batchcut and MidiJaQ read its first Drums layer as a kit, as before; a kit without the part (Batchcut's, an older NeoBeat's) loads as it always did; a format newer than 3 is refused with a message. |
| SAVE never overwrites | One click saves at once under the next free name (`Name`, then `Name 01`, `Name 02`); for 8 seconds the status line becomes a name box and a #tags box (Return renames the file or keeps the tags). Saving over the loaded preset is not offered: asked below. |
| Tags and genre to start with | The tags NeoBeat can tell (drums, layers, layermax, matrixxxer, sampler, stereoroom, samples) plus the loaded preset's own; the genre is the stock pattern's family, or the loaded preset's genre. |
| The console's window | A window over the rooms, not a dropdown: search (words and #tags), Type (presets, layers, kits, patterns), stock or yours, favourites, genre, tempo range; sort by name, genre, tempo, newest or rating, yours before stock; five rating dots and a favourite star on every row (the same dot again takes the rating off); SIMILAR lists the ones sharing the most tags and the genre; the details panel loads it whole, as a new Drums layer, or in place of the Drums layer that is open, edits tags and notes (yours only), and shows the file. Right-click a row: load, add as a layer, favourite, rename, show in folder, delete (to the bin). The start screen has the same browser on its right. |
| Stock kits in the browser | Under KITS, since the console's window replaces the kit menu (fix 7 left it open). |
| Hover | A row plays once the pointer has rested on its name for 250 ms (the stars never play); the arrow keys step and play where they stop; Return loads; Escape or X closes and puts back what was there. While browsing, values change without telling Ableton and nothing becomes an undo step; the load that ends it is one undo step and tells Ableton once. With Ableton stopped, a row plays NeoBeat's own transport for about a bar, as the old bar did. |
| Lock | LOCK KIT and LOCK PATTERN act on the first Drums layer. |
| The pattern window | The Drums room's top left: < and > load the pattern before or after at once; the name opens the small window (stock patterns and yours, the same hover rules); a click loads into the Drums layer shown; Escape or a click anywhere else puts back what was there. The kit menu is gone. |
| FILE went | Its items are under right-click SAVE: make this a default sequence, start with the stock pattern again, open a .NJQ, the preset folder, import a folder of samples, export WAV and MIDI, MIDI out; with two new ones: save the open Drums layer on its own (a "layer" in the browser), and save the kit for Batchcut and MidiJaQ (the old dialog). |
| Rows are named by their file | What Save numbered, so two presets never show the same name. |
| Ratings | In `NeoBeat ratings.xml` beside the presets, by file name (stock patterns as `stock:<n>`), so they follow the folder. |

### Claude's calls in step 8 (sequence keys) - for the user to keep or overrule

| Call | Why |
|---|---|
| Per Drums layer | Each Drums layer in KEY mode has its own: HELD or LATCH, NEXT BAR, NEXT BEAT or AT ONCE, TRANSPOSE, and a GROUP (none, 1-4). They show in the lane box when KEY is on, and on the keyboard strip a right-click on a key opens them for the layer that key starts. Saved with the project and in presets; an older project gets the defaults, which play as KEY mode did. |
| The next bar | The next multiple of four beats in Ableton's song position (4/4, as scene changes already wait). The sequence starts from its step 1 on that bar, on the sample, and stays in time with Ableton. Before this, a key joined the pattern wherever Ableton's position had it. |
| Ableton stopped | No bar to wait for: it starts at once, from the key's own sample, on NeoBeat's clock. |
| Latch | *Changed 22 Dec: another key moves the pitch and it plays on; only the same key stops it (above).* Any key press while it plays or waits stops it; Ableton stopping stops it too (fix N2's proposal). Held: lifting the last key stops it; if Ableton stops while a key is down it plays on from where it was. |
| Groups | A layer that starts stops the others in its group, even if their key is still down. |
| The first Drums layer's key range | It now listens only within its Layer tab key range, as the other Drums layers already did, so C3 can start Drums 1 and D3 Drums 2. Its default range is every key, so nothing changes until it is set. |
| Shown on the keyboard | Keys that start a sequence show that Drums layer's colour; the editor's own keyboard now starts sequences as a MIDI key does. |
| Ableton loops back | Past where a sequence started: it carries on from that bar. |
| Layermax pattern zones | Unchanged (they play while held): asked below. |

### Found and fixed on the way

- An audition wrote the host's parameters' raw values, but `setValue` on a parameter does not move them: auditions now
  store the raw values only, and closing the browser reads them back from the parameters (`endAudition`).
- The shell's own 15-tick undo commit would have turned what was being tried into undo steps: no commit while
  browsing.
- Two presets saved under one name showed twice with the same name: rows take the file's name.
- The host test made seven NeoBeats at once in its preset section and ran out of memory here: each is freed when done.
  One NeoBeat measures about 420 MB playing (here, Linux); made and freed four times over, memory stays level.

### Measured

| What | Result |
|---|---|
| A sweep across 60 rows of the pattern window, one row every 4 ms | None of them played |
| The pointer resting on the last row a quarter of a second | That row played, and only it |
| 40 rows tried one after another, then the window closed | Ableton told nothing; no undo step; the pattern, swing, tempo and number put back |
| A row clicked | Loaded, the window closed, Ableton told once |
| A whole preset tried from the console's window, then closed | Played at its own tempo (133 BPM); closing put back the tempo and the layers; Ableton told nothing |
| A preset saved, its sound file deleted, opened in a new NeoBeat | Both Drums layers, the levers, the Stereoroom, tempo and swing, and the sound from inside the file |
| One click on SAVE with "Renamed Room" loaded | Saved as "Renamed Room 01"; nothing overwritten |
| Held, next bar: a key on beat 1.3 | Silent until the bar line at beat 4, then step 1, the kick on it |
| Next beat: a key on beat 9.3 | Starts on beat 10, from step 1 |
| Latch | Plays on with no key down; the next press stops it; Ableton stopping stops it |
| Ableton stopped | A key starts it at once, on NeoBeat's clock; E3 moves it 4 semitones, 0 with TRANSPOSE off |
| Groups: C3 on Drums 1, D3 on Drums 2, both in group 1 | D3 starts Drums 2 and stops Drums 1 while C3 is still down |
| Tests | The eight test programs pass (`test_chain` 114 s); the host test passes on seeds 7, 2026, 31337, 5 and 1234 with 136 checks each (37 new); pluginval strictness 10 on seeds 1, 2 and 3 (`NeoBeat 3.1.vst3`); snapshots 46 to 49 |
| All 251 factory presets against step 6 | Bit-identical, all 251 (HOST mode plays as before) |
| CPU, `NeoBeatRender --bench` (share of one core here) | A Drums layer 7.7% typical; four Drums layers 72.5%; Layermax 7.4%; Matrixxxer 3.8%; a Sampler 2.2%. Nothing added to playback cost: presets and keys work outside the audio path, and KEY mode's start is a few comparisons a block |

## 19 December 2026 — NeoBeat 3.0, step 6: the Stereoroom, built

The design is the user's (the plan doc, "The Stereoroom": *"One stage, with every lane of every layer standing
somewhere on it: left to right, how wide, how far away, and how much of the shared room is heard around it. Drag a
sound to place it; draw a path to make it travel in time with the song. Moving it does not change its loudness. Lock
the kick, the snare or anything else: centred, mono and still, whatever its path says. Below a crossover the whole
stage stays mono. Paths are saved with the preset."*; his answer of 18 Dec: *"Stereoroom yes"*, as a room of its
own). The law is the shared engine's (`Source/neobeat/shared/StereoRoom.h`: `placementFor`, `placeAt`, `RoomVerb`,
`BassMono`), unchanged. What follows is how NeoBeat runs it and the calls made on the way. Code: the nodes, places
and drawn paths in `Source/engine/Project.h` (`StereoSettings`, `StagePlace`, `stagePlaceAt`); NeoBeat's strip and
the stage bus in `Source/engine/Stage.h`; the stage in `Workstation.h` (`beginStage`, `aimStage`, `stageLayers`,
`finishStage`); the lane buses in `Engine.h` (`routeLanes`, `mixLanes`) and `Rt.h` (`LaneOut`); saving in
`ProjectIO.h` (`writeStereo`, `readStereo`); the room in `Source/ui/StereoRoom.cpp`. Tests: section 9 of
`tools/test_chain.cpp`, section 17 of `tools/HostTest.cpp`, snapshot 45, and a benchmark case in
`tools/RenderPresets.cpp`.

### Claude's calls in this step - for the user to keep or overrule

| Call | Why, and what was measured |
|---|---|
| What stands on the stage | Every lane of every Drums layer is a node of its own (16 each, 64 at most). Matrixxxer, Layermax and each Sampler are one node each: their sounds are not lanes, and one place per layer is what MidiJaQ's instrument had. 70 nodes in all. |
| A node off goes out untouched | Nothing on the stage, and the stage is not worked at all: all 251 factory renders are bit-identical to step 5's. |
| A node put on the stage starts where it lands | At the front, in the middle, as wide as it was recorded: the same sound (-140 dB difference). The shared engine starts a node as a point (mono) and filters the front at 20 kHz; NeoBeat starts it as recorded and leaves the front unfiltered, so switching a node on changes nothing until it is moved. |
| The kick of every Drums layer starts locked | So that when it is put on the stage it stays centred, mono and still (the plan: *"Lock the kick"*). Spread leaves a locked lane in the middle. Unlock it to move it. |
| The room starts on | Nothing reaches it until something is placed, so it changes no preset; once a node is moved back, the room is what tells the ear it is further away (a burst at the back: +14 dB more room after it than at the front). Size, Decay and Damp start at half, Level at 35% (the shared defaults); Decay runs from a quarter of a second to three seconds, Damp from 24 kHz to 1.5 kHz. |
| Mono below acts on the stage only | The placed nodes and their room, not the whole mix: what is not placed keeps the panning presets already depend on (MidiJaQ's reasoning). Default 120 Hz; off at the bottom of its knob. |
| Mono below keeps the shared engine's one-pole crossover | It is gentle: a 30 Hz tone that is all side loses 12 dB of it, and a 1 kHz tone placed hard left still comes out 24 dB louder on the left than on the right with Mono below at 120 Hz (with it off, 185 dB). A steeper crossover was worked out and set aside: taking the low side out by subtraction, a second-order one at 120 Hz keeps the left-right separation at 1 kHz to -43 dB but clears only 9 dB at 30 Hz and lifts the side 2 dB around 120 Hz. Kept the shared one, the same in all three plugins. |
| NeoBeat's own strip | The shared strip works out a cosine and a sine for every sample of every node. NeoBeat's works the gains out once per segment and moves to them in a straight line; a node swaying ear to ear once a beat keeps its power within 0.01 dB. A placed lane or layer gets a bus of its own only while it is placed. |
| Paths | The five ready-made ones (Sway, Swing, Circle, Drift, Still) and PATH: drawn on the stage with the mouse, kept as 32 points spread evenly along it, gone round once a lap (a beat to 16 bars) and back to where it starts. A drawn path left to right and back in two beats measured 26 dB left at the start, 34 dB right halfway, 33 dB left at the end. |
| In time with the song | A travelling node follows Ableton's song position, or NeoBeat's own while it runs alone; with the transport stopped it holds still. |
| Spread this layer | Puts all 16 lanes of a Drums layer on the stage, neighbours apart (lane number × 7 round the 16 places), from 10% to 40% back, as wide as recorded. |
| Removing a layer | A removed Drums or Sampler layer's places go; the later layers' places move up with them; Undo brings them back. |
| The room's layout | The nodes listed on the left (double-click one on or off), the stage in the middle seen from where you sit (the back narrow, the front wide) with the room under it, the chosen node's place and path on the right. Each node shows its lane number; the chosen one its name and its path for a lap. |
| The room's tail | When the last node is taken off the stage the room rings out, then the stage stops costing anything. |

### Measured

| What | Result |
|---|---|
| Nothing on the stage, the room and Mono below on | No change (bit-identical) |
| A node put on the stage and left where it lands | -140 dB difference |
| Hard left | The right 126 dB down, the power within 0.00 dB |
| Swaying ear to ear once a beat | The balance moves 110 dB, the power within 0.01 dB |
| As wide as it goes | The side 6.0 dB up, the mono sum the same (-136 dB) |
| Locked | Mono and in the middle, its place and path ignored |
| A burst at the back of the stage | High share -1.7 dB, +14.0 dB more room after it |
| A tone that is half side, at the back, the room off | -6.1 dB (-4.2 dB of level, the side narrowed to 55%) |
| Drums 2's lane 1, the Sampler, each hard left | The right 126 dB and 185 dB down |
| All 251 factory presets against step 5 | Bit-identical, all 251 |
| The listening clip (pattern 1, kit 1; level, share above 4 kHz, side share) | Nothing placed -28.8 / -11.4 / -8.4 dB; every lane spread -29.7 / -12.6 / -8.5 dB; hats swaying and snare circling -30.1 / -13.2 / -9.2 dB; everything at the back -31.2 / -17.8 / -12.0 dB. This kit is already wide above 1 kHz (left-right correlation 0.41 there), so spreading its lanes moves them more than it widens them; the movement and the distance are what is clearest |
| CPU, `NeoBeatRender --bench` (share of one core here) | Four Drums layers 79.4% typical; the same four with all 64 lanes on the stage and travelling and the room on 77.5%: the stage costs less than this machine's spread between runs. A Drums layer 9.6% typical, the busiest 25.2%; Layermax 8.7% (9.3% at step 5, 7.9% at step 4: the spread, not a change); Matrixxxer 3.8%; the Sampler 3.7%; idle 3.7% |
| Tests | `test_chain` 94 checks (14 new); the seven others pass; the host test 99 checks on seeds 7, 2026, 31337, 5 and 1234 (6 new); pluginval strictness 10 on seeds 1, 2 and 3; snapshot 45 |

## 19 December 2026 — NeoBeat 3.0, step 5: the Mod room and the levers, built

The design is the user's (the plan doc's levers and Mod room; `PROPOSED-FEATURES.md` step 5 and the 17 December notes:
*"instead of calling them macros, use another term thats simple and design them so they they feel common sense"*).
What follows is how it was made and the calls made on the way. Code: `kLevers`, `ModSrc::Lever1`-`Lever8`,
`LeverTarget`, `Lever` and `defaultLevers()` in `Source/engine/Project.h`; `leverValue`, `copyOfDest` and the new
destinations (lane Space, the swing, IDM Jack) in `ModSystem.h`; the levers' routes in `RenderService.h` (`swingRoutes`,
`jackRoutes`, `copyRoutes`); the glide in `Engine.h` (`applyMod`, `stepMod`), `Players.h` and `FxUnits.h`; `padMods`, `applyPadRoutes`, `copyTrigger`
and the swing and Jack pushes in `Workstation.h`; Ableton's Lever 1-8 in `PluginProcessor.cpp`; `writeLevers` and
`readLevers` in `ProjectIO.h`; the lever bank in `Source/ui/Frame.cpp` (`LeverBank`), the Mod room's rows in
`Source/ui/Shell.cpp` (`Dock::buildRows`, `paintRows`), the knob's lit ring and its "Put on a lever" menu in
`Source/ui/Look.cpp`. Tests: section 8 of `tools/test_chain.cpp`, section 16 of `tools/HostTest.cpp`, snapshots 40-44.

### Claude's calls in this step - for the user to keep or overrule

| Call | Why, and what was measured |
|---|---|
| A lever moves things from its middle | The middle moves nothing, up adds, down takes away, as far either way. Ableton's Lever 1-8 start in the middle, so a project that never touches them sounds exactly as before (measured: -400 dB difference with all eight in the middle). |
| The first eight's depths | Tone, Decay, Drive and Hollow move half their knob's range at the top; Tune a quarter (six semitones up or down); Swing half (from 50% to 75% swing); Jack half of IDM Jack's density, while Jack is held. Space moves its whole range: at half, a lane whose Space is off got too little room to hear (+0.3 dB in the first test); at full it is +0.9 dB late in each beat and +1.8 dB wider. |
| What a lever reaches | A lever on every lane moves the lanes of every Drums layer. A lane of Drums 2-4 can be put on a lever too (right-click its knob), which reaches only that layer: this is how the extra layers' lanes are automated in Ableton (step 4 left that to the levers). The dock's sources still work on the first layer only. Removing a Drums layer takes its lanes off the levers and moves the later layers' lanes up with them; Undo puts them back. |
| Tone, Drive, Level and Pan follow a lever while a hit rings; the rest take its value when the hit starts | Tone, Drive, Level and Pan are worked out every 32 samples of a playing voice, so a lever sweeps them live. Decay, Tune, Hollow, Space and Evolve are set when a hit starts, as their knobs are. |
| Touching a lever does not move it | It lights what it moves and the status line says what that is and where the lever sits ("LEVER 1 \| TONE \| +60 %"). It moves when dragged, by how far it is dragged (150 pixels for the whole range, shift for a quarter of that), not to where the pointer landed, so its short travel still gives fine control. Double-click returns it to the middle. |
| The levers' names are the project's | Renamed in place by double-clicking the name (a small text box, not a separate window); saved with the project, in undo and in Ableton's state; where the levers sit is saved by Ableton as parameters. A project saved before the levers opens with the eight a new preset starts with. |
| A knob put on a lever moves half its range at the top | Tune a quarter, as the Tune lever does. How far can be changed in the Mod room: click a lever in its list. |
| The keyboard strip's colour legend went | The levers took its place at the strip's left end; the layer cards already show each layer's colour. |
| Eight new colours, one per lever | They mark the lever, its fill, and the ring on every knob it moves while it is touched. |
| Modulation glides | Each voice still works its modulation out every 32 samples, and now glides to each new value across those 32 samples instead of jumping (the plan's "quicker to respond"): Tone, Drive, Level and Pan on a synthesized hit; Level and Pan on a sample, a prepared hit or a lane's effects. Pitch on a sample still steps every 32 samples: a read speed changing that often does not click, and gliding it would mean choosing a new resampling filter on every sample. A hit starts at its first value. |

### Found and fixed on the way

- **Renaming a lever first opened a separate window**, the only one the keyboard strip opened; the host test's
  monkey double-clicked a lever's name on seed 5 and its display, which takes no separate windows, ended the test.
  A lever is now renamed in place, in a small text box over its name.

- **A voice could start at the level the last voice on its slot ended at** when a route moved its Level: the stored
  level carried over to the next hit until the next 32-sample update. Every voice now starts at full level and takes
  its first modulated value at once; only later changes glide.

### Measured

| What | Result |
|---|---|
| Every lever in the middle | The sound as it was: -400 dB difference |
| Tone, down / middle / up | Share above the high split -13.1 / -8.7 / -5.3 dB |
| Decay up | +2.2 dB late in each beat |
| Space up (lanes with Space off) | +1.8 dB wider, +0.9 dB late in each beat |
| Swing up | The off-beats move (-4.8 dB difference) at the same level (-0.00 dB) |
| A lever with nothing on it | Changes nothing |
| A lever on lane 1's level, pulled down | -2.7 dB for the whole beat |
| Drums 2: Tone up | Its lanes brighter too (-5.3 against -8.7 dB) |
| A lever on Drums 2's lanes only | Drums 2 -12.0 dB pulled down; the first layer unchanged |
| Drive swept up and down four times a second | Plays, every sample finite |
| State round trip | Names, targets, depths, an emptied lever and the levers' positions come back; an old project gets the eight defaults |
| All 251 factory presets against step 4 (levers in the middle) | Bit-identical, all 251 |
| The listening clip (pattern 1, kit 1) | Middle -29.0 dB; Tone sweeping up: above 4 kHz -9.2 dB against -11.3 dB; Decay at the top -26.5 dB, at the bottom -30.5 dB; Space at the top: side -6.6 dB against -8.2 dB; peak 0.71 |
| A lever on a lane's level flipped between its ends ten times a second | The level swings 24.0 dB and moves at most 13.8% of that from one sample to the next (all of it, before) |
| CPU, `NeoBeatRender --bench`, two runs (share of one core here; step 4 in brackets) | Idle 3.5% and 3.5% (3.4%). A Drums layer: 8.5% and 8.8% typical (8.6%), the busiest 24.0% and 24.0% (25.1%). Matrixxxer 3.7% and 3.8% (3.8%). Four Drums layers 70% and 77% typical (73%). Layermax 9.4% and 9.3% (7.9%) and the Sampler 4.5% and 3.8% (2.9%) are one case each and moved by about a point between runs; a run with every lever's targets taken off measured Layermax at 10.0% against 8.9% with them on, so the levers themselves cost nothing this machine can measure. Whether the rest of the Layermax difference is real is open; step 6's benchmark will show it again. |
| Tests | `test_chain` 80 checks (12 new); the seven others pass; the host test 93 checks on seeds 7, 2026, 31337, 5 and 1234 (7 new); pluginval strictness 10 on seeds 1, 2 and 3; snapshots 40-44 |

## 19 December 2026 — NeoBeat 3.0, step 4: several Drums and Sampler layers, built

The design is the user's (the plan doc's layers; `PROPOSED-FEATURES.md` step 4 and "Asked 18 Dec, step 4"). What
follows is how it was made and the calls made on the way. Code: the layer slots in `Source/engine/Rt.h`
(`drumsLayer`, `samplerLayer`, `layerKind`), `DrumsLane`, `DrumsCopy`, `Project::drums` and `samplers`,
`layerExists`, `zoneLayer` in `Project.h`; the copies in `Workstation.h` (`DrumsLive`, `DrumsCopyRt`, `copiesNoteOn`,
the copies' sequencers in `process`, `Engine::renderAdd`); the processor's API (`addDrumsLayer`, `laneValue`,
`setLaneValue`, `loadKitInto`, `loadPresetInto`, `publishDrums`, `writeCopyScenes`); the editor's single door to "the
Drums layer shown" (`Ctx::drums` and its helpers in `Source/ui/UI.h`); the layer panel in `Source/ui/Frame.cpp`.
Tests: sections 6 and 7 of `tools/test_chain.cpp`, section 15 of `tools/HostTest.cpp`, snapshots 36-39,
`NeoBeatRender --bench`.

### His answers (18 Dec, 23:11 to 23:16)

- *"Shouldn't it just be the same code, but with an allowance of multiple instances?"* - yes, and that is how it is
  built: a Drums layer after the first is a second `Engine` and `Sequencer`, unchanged, fed its own lanes and scenes.
  The work was the places that assumed one copy.
- *"being able to layer 4 of every kind is good enough"*, then *"There only needs to be multiple layering for drums"*
  and *"Sampler can stay at 4 layers"*: four Drums, four Samplers, one Matrixxxer, one Layermax.

### Claude's calls in this step - for the user to keep or overrule

| Call | Why, and what was measured |
|---|---|
| Ten fixed layer slots | Drums 2-4 and Sampler 2-4 are slots 4-9; the first four keep their numbers, so step-3 projects load unchanged. Fixed slots keep the audio thread free of lists that grow. |
| The copies share the first engine's built sounds | A copy builds nothing and holds no second set of synthesized sounds; all copies play on the same thread, so sharing is safe. |
| A copy's lanes are kept in the project, not as Ableton parameters | Ableton sees only what exists when NeoBeat loads (risk 2 in the plan doc); the levers (step 5) are the answer for automating them. |
| A copy's samples come from the files the project already holds | So a sample is never freed on the audio thread; a sample's loudness is measured once per file. |
| A new Drums layer starts blank | The stock kit and four empty two-bar scenes, so adding one never doubles the beat by surprise (the plan's "a blank start"). |
| Keys play a copy's lanes from C1 by default | Like the first layer's drum map, so two kits on the same keys layer at once; a lowest key in its Layer tab moves its 16 lanes there, to split the keyboard. |
| Key mode per layer | Each Drums layer holds its sequence on its own keys from C3 up (its key range and channel); a key one layer takes still reaches the others. |
| Removing a layer moves the later ones up | With their level, ranges and scenes; Undo restores it. |
| Copies' patterns use their own pattern store | The same lock-free hand-over to the audio thread as the first layer's scenes. |
| A copy is prepared only when a preset holds it | Preparing an engine builds its rooms (about 0.2 s here); preparing all three up front made every NeoBeat take about 0.9 s to start and the host test four times slower. Adding a Drums layer now takes about 200 ms on the editor's thread; the audio thread leaves a copy alone until it is ready, and a copy never touches the shared sounds' tables. |
| The first Drums layer keeps the tempo and swing | A copy's pattern preset loads its steps only. |

### Found and fixed on the way

- **A project that loads with a layer muted played a short fade of it** at the start, because every layer began at
  full level and glided to its setting. Each layer now starts at its level; a change while playing still glides.
- **A host-test line from step 3 was commented out** by a comment placed in the middle of it (the disperser and stone
  round trip). It runs again and passes.
- **Preparing all three copies at every start** cost about 0.9 s per NeoBeat (seen as a host-test seed taking 11
  minutes instead of under 3). A copy is now prepared when a preset first holds it (about 200 ms).
- **The host test's monkey ended the test on two seeds** by clicking + LAYER: its menu opens as a desktop window,
  which the test's display cannot take (the same reason it leaves FILE and the preset list alone). + LAYER is now a
  real button, which the monkey skips; it can also be reached from the keyboard.
- **The copies' scenes were written twice into a saved state** (once inside Ableton's parameter tree); caught by the
  host test's state round trip and fixed.

### Measured

| What | Result |
|---|---|
| A second Drums layer holding the first one's kit and pattern, the first muted | The same level as the first alone (-29.14 dB both) |
| Both together | 5.9 dB louder than one (they line up) |
| Its mute; its solo; its level at -6 dB | Silence; only it plays (-400 dB from it alone); exactly half |
| Pads mode | Its sequencer stays still; C1 from MIDI plays its lane 1; with its lowest key at C3, C1 passes it by and C3 plays lane 1 |
| Key mode | Waits for a key; holding C3 runs its sequence (the same level as Host mode) |
| The Layer tab's ranges on the Sampler (note 92) | Heard; silent with its keys ending at G5; velocity 100 silent and 110 heard with softest 101; channel 1 silent, channel 2 and NeoBeat's own keys heard on channel 2 |
| Drums' key range narrowed to one key | The sequencer's own hits are unchanged |
| State round trip with four Drums and four Samplers | Kits, lanes, lane effects, modes, scenes, patterns, levels, ranges and a zone's Sampler come back |
| All 251 factory presets against step 3 (no extra layers) | Bit-identical, all 251 |
| CPU, `NeoBeatRender --bench` (share of one core here; idle 3.4%) | A Drums layer: 8.6% typical, 16.5% for 9 patterns in 10, 25% the busiest (Belleville Steel); by kit on the first pattern: Rubber City 10.5%, Clank Yard 8.2%, Latex Float 9.1%, MaterialLab 21.9%. Four Drums layers: 45.7% on one kit and pattern (each copy costs what the first does), 72.7% with four kits and patterns, MaterialLab among them. Layermax, half its cells lit: 7.9%. Matrixxxer: 3.8% typical, 16.9% the busiest Draw preset. Sampler, four-note chords on 8ths: 2.9%. Adding a Drums layer: about 200 ms on the editor's thread. |
| Tests | `test_chain` 68 checks; the seven others pass; the host test 86 checks on seeds 7, 2026, 31337, 5 and 1234; pluginval strictness 10 on seeds 1, 2 and 3 |

## 18 December 2026 — NeoBeat 3.0, step 3: the frame, built

The design is the user's (the plan doc's "The main window" and "Start screen", `PROPOSED-FEATURES.md` step 3). What
follows is how it was made and the calls made on the way. Code: `Source/ui/Frame.cpp` (start screen, layer panel,
keyboard strip, the FX, Mod and Mix rooms), the top bar and layout in `Source/ui/Shell.cpp`, the Layer tab in
`Source/ui/Inspector.cpp`; the layers in the engine: `Layer` and `LayerGains` in `Source/engine/Rt.h`, `LayerMix` in
`Project.h`, `beginLayers` in `Engine.h`, the gains worked out in `Workstation::applyLaneTone`. Tests: section 6 of
`tools/test_chain.cpp`, section 14 of `tools/HostTest.cpp`, snapshots 00 and 29-35.

### Answers to step 2's questions (18 Dec, 22:14)

- The colour a new project starts with: *"color should start with steel"*. `ChainSettings::colourMode` now defaults
  to Steel (6). A project or preset that saved a colour keeps it; everything else, the factory presets included,
  starts on Steel. Measured on the 144 patterns against Dark: 0.35 dB quieter on average (0.26 to 0.45 dB), peaks within 0.5 dB, a little less below 120 Hz (-0.6 dB) and a little more above 12 kHz (+1.0 dB, on 24 of the patterns).
- The quieter level: *"keep it"*. Master's default stays at 0 dB.

### Claude's calls in this step - for the user to keep or overrule

| Call | Why, and what was measured |
|---|---|
| Which sound belongs to which layer | Drums: the lanes' voices, their prepared hits, Friction Stretch and Bounce Delay windows and effect units. Matrixxxer: the Draw view's marks. Layermax: its rows, the rows that follow a lane, and the rows' windows. Sampler: sample zones on keys, and a kit spread across keys. The Sample view reworks one lane's sound and plays on that lane, so it counts as Drums, like One Shot (the plan moves One Shot into Drums). |
| A layer's level runs from -60 dB (off) to +12 dB | The same range as a lane's level knob plus headroom to bring a quiet layer up; the peak control catches the rest. |
| Mute and solo work as on a mixer | A muted layer is silent; when any layer is soloed, only soloed layers play (a muted solo stays silent). |
| A change glides over one render segment | Jumping a level makes a click on a held sound; the glide is one segment (at most a block), measured in `test_chain`: no step at the change, silence after it (-145 dB, the dither). |
| The start screen shows on a new NeoBeat only | A project Ableton reopens goes straight to the room it was saved in, so a set with several NeoBeats does not open on several start screens. HOME brings it back. |
| Recent keeps eight, in the shared user folder | The plan says "the last eight"; one list for every NeoBeat on the computer, like the user presets. |
| The window size is saved in each project | The plan's proposal ("a project reopens at its last size"); a new NeoBeat opens at today's 1440 x 900. |
| The console and SAVE keep working until step 7 | The console opens the start screen's preset list and SAVE the .NJQ dialog, so nothing is lost before the browser and one-click Save exist. |
| The keyboard strip shows C0 to C6 | Six octaves fit at a readable key width; the names are Ableton's (C3 = middle C), as everywhere else in NeoBeat. Keys outside it still play from MIDI. |
| The layers are shown in the plan's order | Drums, Layermax, Matrixxxer, Sampler, on the start screen, the layer panel, the legend and the Mix room; the engine's own numbering differs and is mapped. |

### Found and fixed on the way

- **Layermax's windows counted as Drums.** A Layermax row's Friction Stretch and Bounce Delay windows played as Drums
  sounds, so muting Layermax left them playing (and muting Drums silenced them). They now carry Layermax's layer;
  `test_chain` checks a row with a live Bounce Delay window: silent with Layermax muted, unchanged with Drums muted.
- **A lane hit started from a Sampler key** (a kit spread across keys) put its voice on the Sampler but its windows and
  effect units on Drums. They now follow the layer that started the hit.
- **The mod route rows** drew their depth number under the slider; the slider now ends before it.

### Measured

| What | Result |
|---|---|
| All 251 factory presets with every layer at 0 dB, against step 2 | Bit-identical, all 251 (rendered before Steel became the default) |
| Drums at -6 dB | The same sound at half the level (difference -400 dB once the level has glided) |
| Drums muted; another layer soloed | Silence (peak -145 dB, the dither) |
| A Sampler key with Drums muted; then the Sampler muted too | Its tone heard (-24 dB); then silence |
| A Layermax row with a live Bounce Delay window | Unchanged with Drums muted (-400 dB); silent with Layermax muted |
| Steel against Dark, 144 patterns | 0.35 dB quieter on average (0.26 to 0.45 dB), peaks within 0.5 dB, a little less below 120 Hz (-0.6 dB) and a little more above 12 kHz (+1.0 dB, on 24 of the patterns) |
| Tests | `test_chain` 54 checks; the seven others pass; the host test 77 checks on seeds 7, 2026, 31337, 5 and 1234; pluginval strictness 10 on seeds 1, 2 and 3 |

## Still open — questions asked and not yet answered

| Question | Asked | Where it blocks |
|---|---|---|
| IDM Jack's third axis (micro-timing 1–100 ms) — confirmed? | 26 Nov | It came from research, not from the brief |
| The five calls in "Claude's calls in this build" (27 Nov): seed per switch-on with LOCK, self-randomise not moving the knobs, ON as a host parameter, one lane list for Jack and ROLL, burst hits advancing the per-hit seed | 27 Nov | Nothing - built that way for the test; any can change |
| NeoBeat's flat `Source/shared/` vs the other two trees' nested `Source/neobeat/shared/rooms/` | 26 Nov | **Closed 18 Dec:** the shared code lives on the `shared` branch and NeoBeat uses `Source/neobeat/` like the other two (`house-rules.md`, "The shared code") |
| Save over the preset that is loaded: one-click SAVE always makes a new numbered file; is a "Save over <name>" item in SAVE's right-click menu wanted? | 19 Dec (steps 7 and 8) | **Closed 22 Dec:** *"Always save as a numbered file"*; no such item |
| Latch: any key press stops a latched sequence. Should a different key instead move it to that key's pitch and keep playing, with only the same key stopping it? | 19 Dec | **Closed 22 Dec:** yes, a different key moves the pitch; built |
| Layermax pattern zones in the key map: give them HELD/LATCH, the start and groups too (they play while held now)? | 19 Dec | **Closed 22 Dec:** yes; built |
