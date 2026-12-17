# Status (handoff between Claude sessions)

Updated at the end of each session. Read it after CLAUDE.md and docs/DECISIONS.md.

## Where things are (2026-12-17)

- The repository is now **enrike/Slicer** (renamed from `enrike/slicer`; GitHub redirects the old name).
- Latest release: **v0.3.2** (https://github.com/enrike/Slicer/releases/tag/v0.3.2): static MSVC runtime on
  Windows + pluginval on the three platforms (PR #22; a friend's Windows DAW did not list the VST3, still
  unconfirmed: if it does not show either, ask which DAW, where he copied `Slicer.vst3`, and whether he
  looked among the instruments) and the common selection mark (PR #23).
- To be released as **v0.4.0** (CMake 0.4.0) once the owner tags it: the shared ixi look decided in Dec 2026
  (ixi-juce-guide §3, GrainBox's design review):
  - PR #26: Region (Start / End) from the guide's `templates/ui/RegionEditor.h` (`Source/RegionEditor.h`;
    Full button, click outside the band moves the nearest edge, double-click anywhere resets, In / Dur / Out);
    last card SETTINGS & SESSIONS; "Pitch Range" `-12 to +12 st`; "Sample" label and empty text
    "— Choose or import audio —"; Load Sample(s) without icon; the ixi logo is the site link
    (`ui::LogoLink`), no text link; play / stop / panel icons from the shared kit. The panel still fits at
    1280 x 780 (Sample and Source menus 20 px in compact mode), with 2 px to spare.
  - PR #27: no bold in the top bar's master box (Vol, dB, L / R peaks), as Lauki.
  - Lauki kept its own Region (did not adopt the template); Slicer uses the template.
- Earlier: v0.3.1 (chooser lists extensions in both cases), v0.3.0 (JACK, SAMPLING card, samples row
  with `delete`, compact right panel). See DECISIONS "Look" and "Sampling".
- Next: the owner tags `v0.4.0` on `main`.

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
