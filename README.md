# Slicer (JUCE / C++)

Port of the old Slicer app (www.ixi-audio.net) to a native plugin and standalone app.

Slicer slices an audio sample across 1 to 8 horizontal layers on a 2D control field. Each layer has a
coloured box: left / right sets its stereo pan and up / down its volume. Three control nodes shape the slices
of all layers: White = start, Black = length, Grey = pitch (vertically) and pitch spread between layers
(horizontally). The boxes can move by themselves (bounce or warp at the edges), and the whole state can be
saved as sessions and switched live.

![Slicer](docs/screenshot.png)

| Platform | Formats |
|----------|---------|
| Windows  | Standalone (.exe), VST3 |
| macOS    | Standalone (.app), VST3, AU (universal arm64 + x86_64 in CI) |
| Linux    | Standalone, VST3, LV2 |

## Building

Requirements: CMake ≥ 3.22, a C++17 compiler (VS 2022, Xcode 14+, GCC 11+/Clang 14+).
JUCE 8.0.12 is downloaded automatically. To use your own checkout: `-DJUCE_DIR=/path/to/JUCE`.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

Results end up in `build/Slicer_artefacts/Release/{Standalone,VST3,AU,LV2}`.
Add `-DSLICER_COPY_AFTER_BUILD=ON` to install the plugins into your user plugin folders.

On Linux, install first:

```bash
sudo apt install libasound2-dev libjack-jackd2-dev libx11-dev libxext-dev libxinerama-dev libxrandr-dev libxcursor-dev libxcomposite-dev libfreetype-dev libfontconfig1-dev
```

Offline tests (render audio, sessions, plugin state, editor screenshot):

```bash
cmake -S . -B build -DSLICER_BUILD_TESTS=ON && cmake --build build --target SlicerTest
./build/SlicerTest out/        # on a headless Linux box: xvfb-run -a ./build/SlicerTest out/
```

`.github/workflows/build.yml` builds all three platforms on GitHub Actions and uploads the binaries.

## Building on GitHub (Windows / macOS / Linux)

`.github/workflows/build.yml` builds the three platforms on every push (tab **Actions**;
the binaries are under **Artifacts** of each run). The Linux job also runs the tests.

To publish a **Release** with one zip per platform (Standalone, VST3, LV2 and AU on macOS,
plus `LICENSE` and this README), push a tag that starts with `v`:

```bash
git tag v1.0
git push origin v1.0
```

The binaries are not code-signed: on macOS run `xattr -dr com.apple.quarantine <file>`
(or right-click > Open) the first time.

## Code structure

| File | Contents |
|------|----------|
| `Source/SlicerModel.h` | Pure maths ported 1:1 from the JS (`sl`, `getRate`, pitch ↔ Y mapping, snap, bounce/warp) |
| `Source/PluginProcessor.*` | Audio engine (8 looping voices = `AudioBufferSourceNode` + `StereoPannerNode`), parameters, sample library, JSON sessions, WAV recording, plugin state |
| `Source/FieldComponent.*` | The 2D control field (canvas): layers, nodes, links, guides, marquee, HUD |
| `Source/InspectorPanel.*` | Right panel: Samples / Layers & Movement / Settings |
| `Source/Widgets.*` | VU meter, region waveform, pitch range |
| `Source/PluginEditor.*` | Top bar, layout, shortcuts, file dialogs, sessions |
| `Source/UiKit.h` | The web version's palette, buttons, badges and LookAndFeel |

## Differences from the web version

* **Automatable parameters**: nodes (X/Y), region, pitch range, mutes, layers, reverse, invert pan, bounce, snap,
  box speed, master and play. Layer box positions are state (not parameters), because the automatic motion moves them.
* Box motion runs on the audio thread, so it also works with the editor closed and when rendering offline.
* Sessions `.json` use the same schema (v2) as the web version: they can be swapped between the two. The native
  version adds `samples` (paths of the loaded files) and `activeSample`, which the web version ignores. Applying a
  session reloads its samples (unless they are already loaded) and looks for moved files next to the session file.
  Switching sessions never starts or stops playback: while the new samples load the old one keeps playing, then
  the library is swapped in one go.
* The session list and the current session are saved with the plugin state (DAW project) and with the standalone
  app, so they are still there when it is reopened. "reset to default" (Session section) restores the default state
  but keeps the samples and the list.
* Choosing the session that is already selected in the list reloads it (handy to go back to it after changing
  things). Suggested file names start with `slicer-`, and sessions whose `"app"` is another app (e.g. Lauki) are
  refused, so the two apps' sessions do not get mixed up.
* "Import" adds the .json sessions you select (one or several) to the list.
* The "x" next to the session list removes the selected session from the list (the file is not deleted), and
  "new session" starts from scratch: it removes the loaded samples and goes back to the default settings.
* The standalone "Options" menu only has the audio/MIDI settings (custom `Source/StandaloneApp.cpp`); saving,
  loading and resetting is done in the Session section.
* Stopping does a 30 ms fade-out (the web version cuts dry).
* In the standalone app, the engine badge (running/suspended) opens the audio device settings.
* The standalone window has a maximise button (JUCE only shows minimise and close by default).
* Ctrl+click on a layer = Cmd+click on macOS (Ctrl+click there is the right click).
* The ixi logo is embedded from `Resources/ixi_logo.png` (`juce_add_binary_data`).

Before distributing, review `COMPANY_NAME`, `BUNDLE_ID`, `PLUGIN_MANUFACTURER_CODE`/`PLUGIN_CODE` and `LV2URI` in `CMakeLists.txt`.

## License

Copyright (C) 2026 ixi audio (www.ixi-audio.net)

Slicer is free software: you can redistribute it and/or modify it under the terms of the
**GNU General Public License** as published by the Free Software Foundation, either
**version 3** of the License, or (at your option) any later version. See [`LICENSE`](LICENSE).

Slicer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without
even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

Third-party code used by the builds keeps its own license:
JUCE 8 (AGPLv3 or commercial JUCE license — the AGPLv3 is compatible with the GPLv3),
the VST3 SDK (MIT), and the LV2 headers (ISC).
