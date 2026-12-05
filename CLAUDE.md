# Slicer — notes for Claude sessions

JUCE/C++ port of the ixi audio "Slicer" web app (8-layer sample slicer with a 2D control
field). Standalone + VST3 + LV2 (+ AU on macOS). License: GPL-3.0-or-later.

## Working rules (agreed with the user)

- **Build and test locally after every change, and commit — but do NOT push to GitHub until
  the user asks** ("sube", "quiero probarlo", "push"…). Changes are batched so the
  3-platform CI (Linux / Windows / macOS, ~20 min) runs once per batch.
- Never push to `main` directly: work on a branch. When the user has tested a build and says to
  merge ("mergea"…), open the pull request and merge it with `gh`; never merge without being
  told. Then update local `main` and start the next branch from it.
- From these sessions `gh pr ...` / `gh release ...` fail (GraphQL is blocked): use the REST API,
  e.g. `gh api repos/enrike/slicer/pulls -f title=... -f head=<branch> -f base=main -f body=...`,
  `gh api -X PUT repos/enrike/slicer/pulls/<n>/merge`.
- Versions: `v0.x.y` until the app is considered finished (v1.0.0). Keep `project(... VERSION)`
  in CMakeLists.txt equal to the tag.
- Tags `v*` publish a GitHub Release (one zip per platform). Only create one when asked.
- The user writes in Spanish; answer in Spanish.
- After a UI change, show a screenshot crop of the affected area.
- When a CI build the user should test finishes, give the download links: one per platform
  (`https://github.com/enrike/slicer/actions/runs/<run>/artifacts/<id>`, from
  `gh api repos/enrike/slicer/actions/runs/<run>/artifacts`) and the run page.

## Build & test

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSLICER_BUILD_TESTS=ON
cmake --build build --parallel
mkdir -p build/test-output && xvfb-run -a ./build/SlicerTest build/test-output
```

`SlicerTest` runs the engine/model/session checks and writes `editor.png` / `help.png`
snapshots. `SlicerTest <dir> --bench <boxSpeed> <fps>` measures CPU with a real window.
`-DJUCE_DIR=<path>` uses a local JUCE checkout instead of FetchContent (JUCE 8.0.12).

## CI

`.github/workflows/build.yml`: builds the three platforms on push / PR (documentation-only
changes — `docs/**`, `**.md` — are skipped), can be started by hand ("Run workflow"), and on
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
  its Options menu only has Audio/MIDI settings; state save/load/reset lives in Session.
- `Source/FieldComponent.*` — the 2D field (cached background/foreground images,
  signature-based redraw, playhead strips, animation fps throttle).
- `Source/InspectorPanel.*`, `Source/Widgets.*`, `Source/UiKit.h`, `Source/HelpOverlay.*`.
- `Resources/ixi_logo.png` — embedded with `juce_add_binary_data`.
