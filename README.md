# Shared code of the Neosystem

This folder is the code that NeoBeat, Batchcut and MidiJaQ have in common: the effects (Bounce Delay,
the live effects, the Matrixxxer's effects), the sequencer and its patterns, the .NJQ files, the
learner, IDM Jack, the Stereoroom, the rooms and the look. It lives once, on the repository's
`shared` branch, and every plugin keeps an identical copy at `Source/neobeat/`.

**Change it here, never inside a plugin's tree.** A file edited in one plugin's copy no longer
matches `SHARED.sha256`, and that plugin's build stops with a list of what differs. This is what keeps
the three programs agreeing with each other (until December 2026 the copies drifted, and two headers
became unbuildable).

## Changing shared code

```
git worktree add ../wt-shared shared              # once
cd ../wt-shared
# ...edit, then rewrite the manifest:
cmake -DNEOBEAT_SHARED_UPDATE=ON -P check-shared.cmake
git commit -am "Shared code: what changed and why"
```

## Bringing it into a plugin

From the plugin's own branch (`neobeat-3.0`, `batchcut-3.0`, `midijaq`):

```
git subtree pull --prefix=Source/neobeat origin shared -m "Shared code: pulled from the shared branch"
```

Pull without `--squash`: the folder was added that way, and the shared branch's own commits come
along, so each plugin's history shows which shared commit it carries. Then build that plugin as
usual: the check runs first, at configure time and again on every build.

## What is where

| Folder | What it holds |
|---|---|
| `dsp/` | Bounce Delay, the live effects, the Matrixxxer's effects, MaterialLab's places, the swung grid, filters |
| `engine/` | the sequencer, the pattern bank and its presets |
| `gen/` | the random number generator, scales, the generators and the dealer |
| `shared/` | .NJQ files, the sound analysis and the learner, IDM Jack's chaos, the Stereoroom, BANDS' spectral delay, loudness, the look |
| `shared/learner/` | MaterialLab's learner, ported (Batchcut's) |
| `shared/rooms/` | the rooms (CUT, LOOPS, KEYS, KIT, BANDS, JACK) and the preset bar; NeoBeat takes BANDS and the preset bar |

Not every plugin uses every file. Each plugin's `CMakeLists.txt` lists the files it compiles, and a
header that nothing includes costs nothing.

## The check

`check-shared.cmake` compares every file with `SHARED.sha256` and stops the build on a file that was
changed, added or removed in one tree alone. Line endings do not count, because a Windows checkout may
turn LF into CRLF.
