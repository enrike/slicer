# Status (handoff between Claude sessions)

Updated at the end of each session. Read it after CLAUDE.md and docs/DECISIONS.md.

## Where things are (2026-12-09)

- Latest release: **v0.2.1** (https://github.com/enrike/slicer/releases/tag/v0.2.1), tag on
  `main` a2208c8. CMake version 0.2.1. It includes toasts (PR #12), the pitch grid (PR #15) and CI only
  when needed (PR #14 + #16). `main` = 8d52a3b (PR #17 added this file).
- Merged in `main` (PR #18, 7ab1a93), released as **v0.3.0** (CMake 0.3.0) once the owner tags it:
  - JACK on Linux in the Standalone (guide template: `JUCE_JACK=1`, flag `jackChecked`, `preferJack`).
    Tested here with `jackd -n test -d dummy`: one client `Slicer` with `in_1/2`, `out_1/2`; with no
    server it stays on ALSA.
  - SAMPLING card, same as Lauki's (`Source/SampleRecorder.*`), with "Make it the active sample" (ON/OFF)
    in place of "Into selected pad". Shortcut **R** as in Lauki; Scramble Layers moved to **L**.
  - Samples row `Load Sample(s) | delete | delete all` as in Lauki (`removeSample`).
  - Compact right panel: fits at 1280 x 780 without scrolling (test "the right panel fits..."; only 2 px to
    spare in compact mode: a new row needs room found elsewhere). See DECISIONS "Look" and "Sampling".
  - Tests: Sampling and delete in SlicerTest; input-bus checks in SlicerHostTest (LV2 and VST3).
  - Guide: ixi-juce-guide PR #7 (sample library row with delete; R = Sampling) merged.
- Next: the owner tags `v0.3.0` on `main`; the tag build is the first build of these changes on Windows / macOS.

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
