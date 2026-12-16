# Status (handoff between Claude sessions)

Updated at the end of each session. Read it after CLAUDE.md and docs/DECISIONS.md.

## Where things are (2026-12-16)

- The repository is now **enrike/Slicer** (renamed from `enrike/slicer`; GitHub redirects the old name).
- Latest release: **v0.3.2** (https://github.com/enrike/Slicer/releases/tag/v0.3.2), tag on `main`
  0148443 (PR #24); tag build 49741106411, the three platforms and pluginval passed. It brings:
  - PR #22: a friend's Windows DAW did not list the VST3. v0.3.1's Windows binaries were linked against
    the dynamic MSVC runtime (MSVCP140 / VCRUNTIME140(_1).dll); now static (as Lauki), and the Package
    step fails if a Windows binary still names those DLLs. pluginval (VST3, strictness 5) runs on the
    three platforms in full builds. `.lib` / `.exp` removed from the Windows zip; README "Installing the
    plugins". The friend's case is still unconfirmed (he probably had the redistributable already): if
    v0.3.2 does not show either, ask which DAW, where he copied `Slicer.vst3`, and whether he looked
    among the instruments.
  - PR #23: the common selection mark from the guide (1 px blue #2563eb frame 3 px outside the box,
    white inside, selected on top).
- Earlier: v0.3.1 (chooser lists extensions in both cases), v0.3.0 (JACK, SAMPLING card, samples row
  with `delete`, compact right panel with only 2 px to spare). See DECISIONS "Look" and "Sampling".
- `main` has no open work.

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
