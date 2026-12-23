# The stock sounds, made again

Asked 23 December 2026, 07:33: "rounder, heavier and musically useful and still keep their uniqueness, like if the Roland 808 met
the Yamaha VP1". And at 07:57, with three finished records: "Tune the percussion sounds against the ones measured here."

**Decided by him, 08:23, after three rounds of clips:** *"These sounds are great, keep all of them as factory sounds, all the kicks,
snares, the brighter clank and make 10 to 15 variations for the new stock kits. Then send audio samples using them"*. So nothing he
heard was dropped, and every kind got its variations. All of it is in the plug-in.

## What is in NeoBeat now

83 new sounds and 12 new kits. A sound's name here is its file in `patches/forge`.

| | |
|---|---|
| **Kicks** (14) | Deep Kick, Long Kick, Short Kick, Tight Kick, Driven Kick, Round Kick, Sub Kick, Soft Kick, Zap Kick, Pipe Kick, Iron Kick, Latex Kick, Big Room Kick, Dirty Kick |
| **Snares and claps** (23) | Karatejaq Snare, Karatejaq Snare Low, Tight Snare, Huge Snare, Snare Breath, Shutter, Shutter Ka-chick, Shutter Small, Shutter Old, Shutter Ring, Shutter Dark, Shutter Bright, Whip Snare, PVCBlock Snare, PVCBlock Snare Breath, Deep Snare, Wire Snare, Round Snare, Iron Snare, Latex Snare, Clap, Big Clap, Rim |
| **Clanks and pipes** (14) | Bright Clank, Low Clank, High Clank, Chord Clank, Tight Clank, Floating Clank, Falling Clank, Bright Ring, Junk, Anvil, Pipe, Low Pipe, Short Pipe, Ding |
| **Hats** (8) | Closed Hat, Open Hat, Tick Hat, Breath Hat, Ring Hat, Iron Hat, Dark Hat, Shaker |
| **Latex and liquid** (8) | Latex, Deep Latex, Latex Chirp, Bouncing Latex, Liquid Drop, High Drop, Rising Drop, Bubble |
| **Blocks and drums** (6) | Thud, Bonk, Deep Drum, Knock, Block, High Block |
| **Bells and tails** (5) | Metal Tail, Shimmer Tail, Gong, Dark Bell, Glass Bell |
| **Stabs and effects** (5) | Low Horn, Brake Chord, Spring Stab, Station Door, Sky Riser |

**The kits:** Karatejaq, Shutter, PVCBlock, Iron Yard, Latex Room, New Jack, Night Drive, Big Hall, Old Camera, Rust, Glass and Rubber, Small Room. Each has all sixteen places. A new preset starts on the first one.
And the **Clean Kit** (3.1.2): for every place the sound with the least hiss, room and tail. It is the one kit of the Mac version for a tester
(*"just provide the cleanest kit sounds into one kit"*), and is here too, so that what the tester saves sounds the same.

**The 84 older sounds and the four older kits stay as they were**, in menus of their own ("Older sounds", "Older kits"), so that a
saved set sounds as it did. (Claude's recommendation; he had not answered when it was built. The same for the notes: every new sound
stays on a note of C minor.)

**How a kit is balanced:** by how hard each sound lands (its loudest 100 ms, K-weighted), after his records: in Karatejaq the kick lands
2 dB harder than the snare, in AEON_BEAT 3 to 5, in PVCBlock as hard; a pipe or a clank 6 to 8 under the kick, a hat about 11. (Balanced
by the loudest 400 ms, as the older kits are, the kick came out 5 dB under the snare: a snare with a room behind it fills 400 ms.)

**The room** a sound was made in is on its lane's Space knob, which goes on, where it can be seen, when the sound is put there: half way
is the sound as it was made, 0 is dry, 1 twice the room. It goes off again with the next sound that has none, unless the amount was set
by hand.

**A sound with something before its hit** (Shutter Ka-chick 125 ms, Snare Breath 120, PVCBlock Snare Breath 95, Shutter Old 94, Shutter
Small 46, Shaker 42) is started that much early by the sequencer, so the hit lands on its step. The first step after Play, or after a
jump, begins at the hit itself. A key or a click plays the whole of it, so there the hit comes after the key.

## Where it is made

| | |
|---|---|
| `Source/dsp/ForgeVoice.h` | The voice. It plays live: tune, decay, velocity and Space reach it as they reach any sound |
| `patches/forge/*.txt` | A sound each, as text. `like=` takes another file's settings first, `from=` puts one of the older sounds on top |
| `tools/embed_forge.py` | Writes them into `Source/engine/ForgeData.h`, with their names and their order. **New ones go at the end only**: a set names a sound by its number |
| `tools/neobeat_cli.cpp` (`calibrate`) | Sets each new sound's level; the lines that are there stay as they are |
| `tools/stock_loudness.cpp` | Measures them all, twice: the loudest 400 ms for Preset Design, and (`hit`) the loudest 100 ms for the kits |
| `tools/make_kits.py` | The twelve kits, and their levels |
| `NeoBeatRender --kits <folder>` | Plays every kit on a pattern of its own; `apart` writes each lane alone, `older` plays the four older kits |

To hear a change: edit the text, then `embed_forge.py`, `calibrate`, `stock_loudness hit`, `make_kits.py`, and build.

## What was wrong with the 84 (measured, one hit each)

- In the clanks every band takes equally long to die (316 to 449 ms) and then stops dead. That is what sounds like plastic: in a
  real object the highs go first.
- Metal tails have next to nothing below 400 Hz; the latex sounds are a low tone and one thin partial near 1 kHz; the snare lasts
  59 ms and the hats 18.
- More than half of the sounds with a clear low note stand over 15 cents beside a note.

## The voice, as it was tried first

The sound as it was becomes the strike. Out of it come: a body (one round tone that falls onto its note and rings, slightly
driven), two strings (delay loops with stiffness and a low-pass inside, tuned by the interval wanted between their first two
partials), a box (three broad resonances between the two), wires (noise in its own band) and, on top, the old sound itself.

## What the three records say (repeats of each hit laid over each other and averaged)

Levels in dB against the whole hit: 20-60, 60-150, 150-400, 400-1k, 1-3k, 3-6k, 6-16k Hz; then the time to -20 dB.

| Hit | sub | low | low mid | mid | upper mid | presence | air | ms |
|---|---|---|---|---|---|---|---|---|
| Karatejaq, kick 1 | -3 | -4 | -12 | -20 | -23 | -21 | -26 | 331 |
| Karatejaq, kick 2 | -12 | -1 | -11 | -20 | -22 | -20 | -25 | 152 |
| PVCBlock, kick | -7 | -2 | -8 | -19 | -24 | -36 | -41 | over 260 |
| AEON_BEAT, kick | -14 | -2 | -9 | -18 | -13 | -13 | -24 | 107 |
| Karatejaq, snare | -14 | -9 | -9 | -9 | -7 | -8 | -7 | 195 |
| Karatejaq, pipes and metals (middle of 15) | -20 | -13 | -2 | -8 | -15 | -20 | -30 | 150 |

- Kicks fall in semitones, not in hertz: 27 to 30 above the note, a 30 to 40 ms step, with a very fast zap before it, and they stay
  at full level for about 50 ms. They are driven: 10 to 20 dB more between 1 and 6 kHz than the first new kick had.
- The snare is as much wire as skin, falls evenly in all bands and lasts 195 ms.
- Hats live between 2 and 5 kHz and drop steeply above 7; more breath than tone; 27 to 103 ms.
- Pipes and metals ring close to 1 : 2 : 3.07 : 4.1, on a lowest partial between 134 and 302 Hz; their weight is between 150 and
  400 Hz, the top is dark.
- The drop in Karatejaq is a pure tone that starts 43 semitones up, falls in 18 ms steps and lands on 146 Hz.

## The seven tried so far

Kick (on G), snare (G and D), hat, clank (C, G, C), latex (C), liquid drop (C), metal tail (C, G, C).
First version: before the records. Second version: tuned to the table above. Clips of both went out on 23 December at 08:07.

| Second version | sub | low | low mid | mid | upper mid | presence | air | ms |
|---|---|---|---|---|---|---|---|---|
| Kick | -4 | -3 | -10 | -14 | -21 | -26 | -30 | 349 |
| Snare | -27 | -6 | -4 | -11 | -11 | -12 | -10 | 132 |
| Clank | -27 | -7 | -3 | -6 | -13 | -22 | -30 | 230 |

## The third round (23 December, 08:10 to 08:21)

Asked: *"I want you to use variations of the snares in my recordings, especially the camera shutter sounding one in aeon beat"*
(08:10); *"Clank is bit too dark and dry"* (08:10); *"The sounds also lack real depth, like in KarateJaq, the kicks amd snares sound
big and deep, this is what i want"* (08:14).

**Where the depth in Karatejaq comes from** (measured on the averaged hits):

- The hit itself is dry and mono for about 15 ms. Behind it runs a bed 15 to 20 dB lower, in every band from 120 Hz to 14 kHz, level
  from 40 to 200 ms and then shut: at 270 ms under the kick, at 240 ms under the snare. That is a gated room.
- The bed is wide on top (side 7 to 10 dB under the middle from 1 kHz up) and in the middle below 500 Hz.
- The sub of the kick (30 to 60 Hz) is fullest 40 to 80 ms in, not at the start, on 40 to 52 Hz.
- The snare is equally loud in every band from 300 Hz to 16 kHz.

So the voice now has a room of its own: dense, held level, mono below 500 Hz, shut after a set time. When it goes into the plug-in it
belongs on the lane's Space knob, visible and with the sound's own amount as the start (house rule: no effect on a lane that he can't
see). It is there now.

**The snares in the records:**

- *AEON_BEAT, the camera shutter.* The backbeat from 17.5 s on: a clack that falls from 6 kHz to the body in 20 ms, 16 dB over a noise
  that opens in 4 ms, stays level for 30 ms and is shut at 155 ms (300 Hz to 6 kHz equally loud, darker above). In some bars a knock and
  125 ms of level noise come before the beat: together the "ka-chick". The kick was taken away from under it by subtracting the
  intro's kick, which repeats to the sample.
- *Karatejaq.* All bands equal, falling evenly, shut at 240 ms.
- *PVCBlock.* A dark cloud between 1.2 and 5 kHz, held for 60 ms; every second time with a breath that swells up into it.

**Made from them:** Shutter 1 (as in the record), 2 (with what comes before it), 3 (small and fast, 46 ms between the halves, the mirror
coming back), 4 (a big old camera, a fifth lower, deep room), 5 (with its metal ringing on G and D); Karatejaq 1 (as in the record),
2 (a fourth lower, bigger room, shut at 330 ms); PVCBlock 1 and 2 (with the breath). Sounds with something before the beat have to be
started early by the sequencer. (Written here at first: "as Stretch & Snap already is". It was not: only the test tools did that, and in
the plug-in those older sounds have always begun on the step. They still do, because sets were made with them.)

**Also:** the kick made deep (on F), a short kick after the second one in Karatejaq (on C), the rubber snare with the same depth, and
the clank brighter (4 to 12 dB more above 1 kHz), ringing longer and standing in a space.

## The questions, answered

1. Which version of each sound: all of them (08:23).
2. The old 84: they stay, as an older set (Claude's recommendation, built so; he can still say otherwise).
3. All new sounds on notes of C minor (built so; he can still say otherwise).
