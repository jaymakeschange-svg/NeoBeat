# The stock sounds, made again

Asked 23 December 2026, 07:33: "rounder, heavier and musically useful and still keep their uniqueness, like if the Roland 808 met
the Yamaha VP1". And at 07:57, with three finished records: "Tune the percussion sounds against the ones measured here."
Nothing of this is in the plug-in yet. The trial voice and its settings are in `tools/forge`.

## What was wrong with the 84 (measured, one hit each)

- In the clanks every band takes equally long to die (316 to 449 ms) and then stops dead. That is what sounds like plastic: in a
  real object the highs go first.
- Metal tails have next to nothing below 400 Hz; the latex sounds are a low tone and one thin partial near 1 kHz; the snare lasts
  59 ms and the hats 18.
- More than half of the sounds with a clear low note stand over 15 cents beside a note.

## The new voice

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
  at full level for 50 to 75 ms. They are driven: 10 to 20 dB more between 1 and 6 kHz than the first new kick had.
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

## Open

1. Which version of each of the seven, and what should change.
2. The old 84: stay as an older set, so that saved sets sound as before (recommended), or go.
3. All new sounds on notes of C minor, so that kits don't rub (as done in the seven), or every one on C.
