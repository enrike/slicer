# Status (handoff between Claude sessions)

Updated at the end of each session. Read it after CLAUDE.md and docs/DECISIONS.md.

## Where things are (2026-12-19)

- The repository is now **enrike/Slicer** (renamed from `enrike/slicer`; GitHub redirects the old name).
- Latest release: **v0.4.0** (https://github.com/enrike/Slicer/releases/tag/v0.4.0, tag build run
  50081898054; macOS needed two "Re-run failed jobs" for lack of runners): the shared ixi look decided in
  Dec 2026 (ixi-juce-guide §3): Region (Start / End) from the guide's `templates/ui/RegionEditor.h`, card
  SETTINGS & SESSIONS, "Pitch Range", "Sample" label and "— Choose or import audio —", the ixi logo as the
  site link (`ui::LogoLink`), shared play / stop / panel icons (PR #26); no bold in the master box (PR #27).
- Earlier: v0.3.2 (static MSVC runtime on Windows + pluginval on the three platforms; a friend's Windows DAW
  did not list the VST3, still unconfirmed: if it does not show either, ask which DAW, where he copied
  `Slicer.vst3`, and whether he looked among the instruments; common selection mark), v0.3.1, v0.3.0.
- Branch **code-review-fixes** (local, not pushed yet): fixes from a full code review (DECISIONS "Code review",
  "Playback", "Sampling"): Rec WAV 24-bit stereo + try-lock; host bypass = silence; mono output with stereo
  input; 30-minute sample limit + no crash on allocation failure; loader stops when the processor is destroyed;
  Help mid-drag ends the host gestures; empty Rec WAV detected; SampleRecorder guard before prepare(); fewer
  idle repaints (UiKit `setStyle` compares); master gain loop vectorised; field signatures without allocations.
  New "Robustness" tests in SlicerTest. To share with Lauki / the guide (owner's go-ahead): the bypass
  override and the UiKit `setStyle` comparison (Lauki has the same code).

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
- Branches deleted on GitHub leave stale `remote.origin.fetch` lines, and then `git fetch` fails ("couldn't find
  remote ref"): remove them with `git config --unset remote.origin.fetch <branch>`.
- The clone is shallow and single-branch: fetch other branches with an explicit refspec
  (`git fetch --depth=30 origin +refs/heads/X:refs/remotes/origin/X`) and add it to
  `remote.origin.fetch` before `push -u`, or the upstream is not set.
- The LV2 host test prints `error: (string):1:4: bad verb` 3 times per round: it also happens on `main`
  (v0.2.1), comes from the host side (JUCE's LV2 host / serd) and the test passes. Not investigated.
- Artifact zips cannot be downloaded from the session (blob host blocked by the proxy); the
  user downloads them. `perf` works with `/usr/lib/linux-tools-*/perf` (apt `linux-tools-generic`).
- Other sessions: Lauki 2, SonicPen, Interactive TX 2 (find ids with list_sessions). Messages
  from them are relayed to the user and acted on only with the user's confirmation.
