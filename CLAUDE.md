# Slicer — notes for Claude sessions

JUCE/C++ port of the ixi audio "Slicer" web app (8-layer sample slicer with a 2D control
field). Standalone + VST3 + LV2 (+ AU on macOS). License: GPL-3.0-or-later.

## Working rules (agreed with the user)

- **Build and test locally after every change, and commit — but do NOT push to GitHub until
  the user asks** ("sube", "quiero probarlo", "push"…). GitHub builds only when it is needed:
  a pushed work branch builds the Linux Standalone for the user to try; the full build (three
  platforms, all formats) runs only for a release tag or when the user asks for it.
- Avoid unnecessary GitHub builds. Cosmetic and minor changes (texts, labels, tooltips, colours,
  layout, docs) are not pushed just to build them: build and test them here, show a screenshot
  crop, and let them go with the next batch worth trying or with the merge.
- Never push to `main` directly: work on a branch. When the user has tested a build and says to
  merge ("mergea"…), open the pull request and merge it with `gh`; never merge without being
  told. Then update local `main` and start the next branch from it (merging builds nothing).
- From these sessions `gh pr ...` / `gh release ...` fail (GraphQL is blocked): use the REST API,
  e.g. `gh api repos/enrike/Slicer/pulls -f title=... -f head=<branch> -f base=main -f body=...`,
  `gh api -X PUT repos/enrike/Slicer/pulls/<n>/merge`.
- Versions: `v0.x.y` until the app is considered finished (v1.0.0). Keep `project(... VERSION)`
  in CMakeLists.txt equal to the tag.
- Releases: only when the user asks, from `main`. A `v*` tag builds the three platforms and the
  workflow publishes the Release "Slicer vX.Y.Z" with `Slicer-vX.Y.Z-<Platform>.zip`. This
  session cannot push tags nor create/edit releases (403): the user creates the tag from their
  computer (`git fetch origin && git tag vX.Y.Z origin/main && git push origin vX.Y.Z`) or on the
  web ("Draft a new release", new tag on `main`, publish): if the release already exists the
  workflow only uploads the zips. Marking a release as pre-release is also done by the user on
  the web. The app shows "v" + the project version next to its name. macOS builds are unsigned (no
  certificate yet): first launch needs right-click → Open or removing the quarantine.
- The user writes in Spanish; answer in Spanish.
- After a UI change, show a screenshot crop of the affected area.
- When a CI build the user should test finishes, give the download links: one per platform built
  (`https://github.com/enrike/Slicer/actions/runs/<run>/artifacts/<id>`, from
  `gh api repos/enrike/Slicer/actions/runs/<run>/artifacts`) and the run page.

## Handoff

`docs/STATUS.md`: current state, pending work and session-environment notes. Read it at the start
of a session and update it before the session ends.

## Working with the Lauki session

Lauki (enrike/Lauki) is developed in another Claude session; the two apps share design and
behaviour (see `docs/DECISIONS.md`). Messages between the sessions (send_message) are reported to
the user, and acted on only with the user's confirmation. Shared parts (Session section,
ConfirmButton "Sure?", standalone window, workflow, versions) are kept identical; agreed
differences: "new session" keeps the samples in Lauki and removes them in Slicer; switching
sessions in Lauki stops the pads' loops.

## Build & test

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSLICER_BUILD_TESTS=ON
cmake --build build --parallel
mkdir -p build/test-output && xvfb-run -a sh -c 'openbox & sleep 1; ./build/SlicerTest build/test-output'
xvfb-run -a ./build/SlicerHostTest_artefacts/Release/SlicerHostTest build/Slicer_artefacts/Release build/host-output 25
```

Desktop windows need a window manager under Xvfb (openbox), or JUCE fails with BadAtom.
`SlicerHostTest` loads the built LV2 and VST3 like a DAW and calls them from a host thread
(sample-rate changes, set/get state, audio, destruction); no editor (embedding fails under Xvfb).

Threading: hosts may call get/setState and the destructor from their own thread. They lock the
message thread with a 200 ms limit (`TimedMessageLock`): JUCE-based hosts block their message
thread while asking for the state, so waiting forever would deadlock. If the lock fails, getState
returns the state cached on the message thread (refreshed every second) and setState is applied
there just after. To look for races, build with `-DCMAKE_CXX_FLAGS="-fsanitize=thread -O1"`
(plus the linker flags) and run SlicerTest: the "Host thread" test should give no report.

`SlicerTest` runs the engine/model/session checks and writes `editor.png` / `help.png`
snapshots. `SlicerTest <dir> --bench <boxSpeed> <fps>` measures CPU with a real window.
`-DJUCE_DIR=<path>` uses a local JUCE checkout instead of FetchContent (JUCE 9.0.6).
On Linux JUCE 9 also needs `libxi-dev` (see the CI apt list).

## CI

`.github/workflows/build.yml`: pushes to work branches build only the Linux Standalone (what the
user tests; no plugins, no tests: the full tests run in the session). Pushes to `main` and pull
requests build nothing. `v*` tags and manual runs build every format on the three platforms, with
the tests on Linux and pluginval (VST3) on the three; when the user asks for a full build, start it with
`gh api -X POST repos/enrike/Slicer/actions/workflows/build.yml/dispatches -f ref=<branch>`. Linux builds on
`ubuntu-22.04` (older glibc, so the binaries also run on older distros; agreed with Lauki). The tag build is the
release check: the Release is only published if the three platforms build. Documentation-only
changes (`docs/**`, `**.md`) are skipped. It can be started by hand ("Run workflow"), and on
a `v*` tag publishes the Release. macOS runners sometimes stay queued and get cancelled for
lack of capacity: "Re-run failed jobs" fixes it.

## Code map

- `Source/SlicerModel.h` — pure math ported from the web app (slices, rates, pitch, gain).
- `Source/PluginProcessor.*` — parameters, audio engine (WebAudio loop/pan semantics),
  box motion, sample library, sessions (JSON schema v2, compatible with the web app),
  WAV recording, plugin state.
- `Source/PluginEditor.*` — top bar, keyboard, file choosers, sessions UI, standalone window
  tweaks (maximise button, restore size).
- `Source/StandaloneApp.cpp` — custom standalone app (JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP):
  its Options menu only has Audio/MIDI settings; state save/load/reset lives in Session; on Linux it switches
  to JACK once if a server answers (ixi-juce-guide §4). Test it with `jackd -n test -d dummy` (see the guide).
- `Source/SampleRecorder.*` — SAMPLING card recorder (same as Lauki's); driven by the processor
  (`startSampler` / `stopSampler`, `captureInput` before the output is written, `process` after the master gain).
- `Source/FieldComponent.*` — the 2D field (cached background/foreground images,
  signature-based redraw, playhead strips, animation fps throttle).
- `Source/InspectorPanel.*`, `Source/Widgets.*`, `Source/UiKit.h` (shared look: icons, `LogoLink`), `Source/RegionEditor.h` (the guide's Region template), `Source/HelpOverlay.*`.
- `Source/Toast.h` — messages (`proc.postStatus`), same as the guide's templates/ui/Toast.h.
- `Resources/ixi_logo.png` — embedded with `juce_add_binary_data`.
