# House rules

From *MidiJaQ and Batchcut: handover*, 16 November 2026
(https://claude.ai/artifact/DXuWnTuGspj4sHv4anHgeN). These are Marbelite's, and they hold whoever
is doing the work.

## How to work with him

- He brings the ideas; the assistant writes the code and offers information that strengthens an
  idea or a better way to build it. **Don't redesign his idea — improve how it is made.**
- **Ask before starting anything long**, and say roughly how long it will take.
- **Questions go in the chat**, pasted in full and numbered (his request, 18 December 2026). Docs keep
  them as a record, with the answers.
- He reads on a phone much of the time. Lead with the answer, keep it short, and send a picture
  when the thing is visual.
- Commit and push only when he asks, always to the plugin's own branch, **never to `main`**.
  Every commit ends with the session's co-author lines.

## What must never be done

- No circumventing copy protection or licensing of any kind, and no reproducing another program's
  proprietary code. The research is in *principles*, reimplemented.
- Don't read the licence or key files of commercial plugins he owns, and don't enter serial
  numbers for him.
- The Wave emulator source he has is AGPL: learn from how it works, don't copy it in.
- Sting is studied **by its output only** — record what it sends and measure that. Its code stays
  closed.
- His email address is private.

## Working on his computer

He is on Windows. A session can reach his laptop when the desktop app is connected. Two things
learned the hard way: Windows blocks input to an app running as administrator, and it never allows
typing into a save dialog — so **leave saving files to him**.

## The house style

Plain words in the interface and in comments — no jargon where an ordinary word will do, and no
exclamation marks or sales talk. Comments explain *why* a thing is done, not what the line says.
Tooltips are written for someone who has never seen a sequencer. Tests print a sentence a person
can read, with the measured number in it, so a passing test still says something.

## The shared code

Each plugin is its own tree, but the code they have in common lives **once, on the repository's
`shared` branch** (his choice, 18 December 2026), and every tree keeps an identical copy of it at
`Source/neobeat/`, pulled in with git subtree. **Shared code is changed on the `shared` branch, never
inside a plugin's tree**; each plugin then takes it with
`git subtree pull --prefix=Source/neobeat origin shared` (without `--squash`). Every build checks the
copy against `Source/neobeat/SHARED.sha256` first and stops on a file changed in one tree alone. The
commands are in `Source/neobeat/README.md`.

Until 18 December NeoBeat kept its copies in a flat `Source/shared/`, so they could never match the
other two byte for byte, and two headers became unbuildable (the defect noted on 26 November). NeoBeat
now uses `Source/neobeat/` like the other two.

## And look at the snapshots

The window is written without seeing it; a PNG catches overlapping controls and unreadable text
that no test will. **Always run the host test on several seeds before pushing** — it is what
catches the things unit tests do not.
