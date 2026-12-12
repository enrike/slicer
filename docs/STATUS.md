# Status (handoff between Claude sessions)

Updated at the end of each session. Read it after CLAUDE.md and docs/DECISIONS.md.

## Where things are (2026-12-12)

- Latest release: **v0.3.0** (https://github.com/enrike/slicer/releases/tag/v0.3.0), tag on `main`
  f42191c (PR #19). It includes JACK on Linux in the Standalone, the SAMPLING card (R; "Make it the
  active sample"), the samples row `Load Sample(s) | delete | delete all`, the compact right panel
  (fits at 1280 x 780 with only 2 px to spare: a new row needs room found elsewhere) and their tests.
  See DECISIONS "Look" and "Sampling".
- Merged in `main` (PR #20), to be released as **v0.3.1** (CMake 0.3.1) once the owner tags it:
  the Load sample(s) chooser lists every extension in lower and upper case (on Linux zenity/kdialog
  match patterns case-sensitively, so `RIDED0.WAV` did not show; found by the SpinDrum session).
  Guide: ixi-juce-guide PR #8 (same rule in §3).
- Next: the owner tags `v0.3.1` on `main`.

## Pending / ideas

- ~~Pitch grid in Lauki~~: already done there in Lauki v0.2.0, same design (Lauki docs/STATUS.md). Nothing
  to send. The scale list and snap could still move to the guide as a template.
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
- The LV2 host test prints `error: (string):1:4: bad verb` 3 times per round: it also happens on `main`
  (v0.2.1), comes from the host side (JUCE's LV2 host / serd) and the test passes. Not investigated.
- Artifact zips cannot be downloaded from the session (blob host blocked by the proxy); the
  user downloads them. `perf` works with `/usr/lib/linux-tools-*/perf` (apt `linux-tools-generic`).
- Other sessions: Lauki 2, SonicPen, Interactive TX 2 (find ids with list_sessions). Messages
  from them are relayed to the user and acted on only with the user's confirmation.
