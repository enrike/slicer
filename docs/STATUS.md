# Status (handoff between Claude sessions)

Updated at the end of each session. Read it after CLAUDE.md and docs/DECISIONS.md.

## Where things are (2026-12-09)

- Latest release: **v0.2.1** (https://github.com/enrike/slicer/releases/tag/v0.2.1), tag on
  `main` a2208c8. CMake version 0.2.1. It includes:
  - Toasts instead of the status line (`Source/Toast.h`, same as Lauki / the guide), PR #12.
  - Pitch grid (PR #15): "Grid" selector Off / Cents / Scale / Harmonic + Scale selector with
    SonicPen's 9 scales; only the Grey node snaps, boxes (volume) never; Scale / Harmonic
    quantise every layer's pitch. See DECISIONS "Pitch grid". Tested by the user on Linux.
  - CI only when needed (PR #14 + #16), same as the shared guide (enrike/ixi-juce-guide PR #5).
- `main` has no open work; no unmerged branches worth keeping (old branches can be deleted).

## Pending / ideas

- **Pitch grid in Lauki**: the user wants it there too ("aquí y en lauki"). Not sent yet: when
  the user confirms, send the Lauki session the spec (DECISIONS "Pitch grid" + `SlicerModel.h`
  `kScales` / `snapToScale` / `snapToHarmonic` / `quantisePitch`). Lauki's pitch model may differ
  (ask that session first). The scale list and snap could move to the guide as a template.
- Possible later: a Key / "sample is in" root offset for the Scale grid; just-intonation grid.
- CPU (asked 2026-12-07): antialiasing cannot be turned off in JUCE's software renderer and
  path rasterisation is only ~8–10 % of the paint time (5–10 % of one core at 15 fps). If CPU
  ever matters: repaint only the moving boxes' areas instead of the whole foreground.

## Session environment notes

- A fresh container lacks the Linux build packages: install the CI apt list
  (`.github/workflows/build.yml`) before configuring. If CMake was configured before ALSA was
  installed, delete `build/CMakeCache.txt` and `build/CMakeFiles` (link errors `snd_seq_*`).
- The clone is shallow and single-branch: fetch other branches with an explicit refspec
  (`git fetch --depth=30 origin +refs/heads/X:refs/remotes/origin/X`) and add it to
  `remote.origin.fetch` before `push -u`, or the upstream is not set.
- Artifact zips cannot be downloaded from the session (blob host blocked by the proxy); the
  user downloads them. `perf` works with `/usr/lib/linux-tools-*/perf` (apt `linux-tools-generic`).
- Other sessions: Lauki 2, SonicPen, Interactive TX 2 (find ids with list_sessions). Messages
  from them are relayed to the user and acted on only with the user's confirmation.
