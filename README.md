# Slicer (JUCE / C++)

**Slicer** is a sample-slicing instrument by [ixi audio](https://www.ixi-audio.net): it cuts one
audio file into one to eight looping slices that play at the same time, and lets you shape them by moving
things around on a 2D field instead of editing numbers. Out of a single sound it builds evolving rhythmic
loops, granular-like textures and drones, and it is meant to be played live.

![Slicer](docs/screenshot.png)

It is a new version of an ixi audio classic. Slicer started as a Python / OpenGL
desktop app ([slicer-python](https://github.com/enrike/slicer-python)); this is a native rewrite in C++ with [JUCE](https://juce.com), so it now runs as a standalone app and as a VST3 /
LV2 / AU plugin inside a DAW, on Windows, macOS and Linux.

### How it works

- **Layers.** The field is split into 1 to 8 horizontal layers. Each one loops its own slice of the sample.
- **Boxes.** Each layer has a coloured box: moving it left / right pans the layer, up / down sets its volume.
  Boxes can also move by themselves (Box speed), bouncing or wrapping around at the edges, so the mix keeps
  changing on its own.
- **Control nodes.** Three nodes shape the slices of all the layers at once, through their position
  relative to each box: **White** sets where each slice starts, **Black** how long it is, and **Grey** the
  pitch (vertically) and how much it spreads between layers (horizontally).
- **Scramble** throws the nodes, the boxes or everything to random places; the X / Y locks keep chosen
  axes still. Layers can be muted with a right-click (or double-click) or the keys 1-8.
- **Region, Reverse, Invert Pan** limit the slices to part of the sample, play them backwards or swap the
  stereo image.
- **Sessions** store the whole state, samples included, and you can switch between them while playing
  without stopping the sound.
- **Sampling** records an audio input, Slicer's own output or both into a new sample (up to 1 minute), which
  is added to the library and starts playing at once. **Start at** waits for the sound before recording.
- **Rec WAV** records what you hear to a WAV file. In a DAW, the main settings are automatable parameters.

Press **Help** in the app for the full description of every control.

| Platform | Formats |
|----------|---------|
| Windows  | Standalone (.exe), VST3 |
| macOS    | Standalone (.app), VST3, AU (universal arm64 + x86_64 in CI) |
| Linux    | Standalone, VST3, LV2 |

### Installing the plugins

Download the zip for your system from the [Releases](https://github.com/enrike/Slicer/releases) page and copy the
**whole** plugin folder (`Slicer.vst3` is a folder, not a single file):

| Platform | VST3 | Other |
|----------|------|-------|
| Windows  | `C:\Program Files\Common Files\VST3\` | |
| macOS    | `~/Library/Audio/Plug-Ins/VST3/` | AU: `Slicer.component` to `~/Library/Audio/Plug-Ins/Components/` |
| Linux    | `~/.vst3/` | LV2: `Slicer.lv2` to `~/.lv2/` |

Then let the DAW rescan its plugins. Slicer is an **instrument** (VST3 category Instrument / Sampler), so it is
listed with the instruments or generators, not with the audio effects; it is 64-bit only.

## Building

Requirements: CMake ≥ 3.22, a C++17 compiler (VS 2022, Xcode 14+, GCC 11+/Clang 14+).
JUCE 9.0.6 is downloaded automatically. To use your own checkout: `-DJUCE_DIR=/path/to/JUCE`.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

Results end up in `build/Slicer_artefacts/Release/{Standalone,VST3,AU,LV2}`.
Add `-DSLICER_COPY_AFTER_BUILD=ON` to install the plugins into your user plugin folders.

On Linux, install first:

```bash
sudo apt install libasound2-dev libjack-jackd2-dev libx11-dev libxext-dev libxinerama-dev libxrandr-dev libxcursor-dev libxcomposite-dev libxrender-dev libxi-dev libfreetype-dev libfontconfig1-dev
```

Offline tests (render audio, sessions, plugin state, editor screenshot):

```bash
cmake -S . -B build -DSLICER_BUILD_TESTS=ON && cmake --build build --target SlicerTest
./build/SlicerTest out/        # on a headless Linux box: xvfb-run -a ./build/SlicerTest out/
```

`.github/workflows/build.yml` builds on GitHub Actions and uploads the binaries (see below).

## Building on GitHub (Windows / macOS / Linux)

`.github/workflows/build.yml` (tab **Actions**; the binaries are under **Artifacts** of each
run) builds only when needed: a push to a work branch builds the Linux Standalone; `v*` tags and
manual runs ("Run workflow") build every format on the three platforms, and the Linux job also
runs the tests. Pushes to `main` and pull requests build nothing.

To publish a **Release** with one zip per platform (Standalone, VST3, LV2 and AU on macOS,
plus `LICENSE` and this README), create a tag `vX.Y.Z` on `main` (equal to the version in
`CMakeLists.txt`), either on the web ("Draft a new release") or from a terminal:

```bash
git tag v0.3.2 origin/main
git push origin v0.3.2
```

The binaries are not code-signed: on macOS run `xattr -dr com.apple.quarantine <file>`
(or right-click > Open) the first time.

## Code structure

| File | Contents |
|------|----------|
| `Source/SlicerModel.h` | Pure maths ported 1:1 from the JS (`sl`, `getRate`, pitch ↔ Y mapping, snap, bounce/warp) |
| `Source/PluginProcessor.*` | Audio engine (8 looping voices = `AudioBufferSourceNode` + `StereoPannerNode`), parameters, sample library, JSON sessions, WAV recording, Sampling, plugin state |
| `Source/SampleRecorder.*` | Sampling recorder (input / output into `Music/Slicer/recordings/rec-NNN.wav`), same as Lauki's |
| `Source/FieldComponent.*` | The 2D control field (canvas): layers, nodes, links, guides, marquee, HUD |
| `Source/InspectorPanel.*` | Right panel: Samples / Layers & Movement / Sampling / Settings & Sessions |
| `Source/Widgets.*` | VU meter, pitch range |
| `Source/RegionEditor.h` | Region (Start / End) editor, the shared ixi template |
| `Source/PluginEditor.*` | Top bar, layout, shortcuts, file dialogs, sessions |
| `Source/UiKit.h` | The shared ixi look: palette, buttons, badges, top-bar icons, logo link, LookAndFeel |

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
* On Linux the standalone app uses JACK (also PipeWire's JACK) the first time it finds a JACK server running, so it
  shows up as one client with its inputs and outputs; a device chosen later in Audio/MIDI Settings always wins.
* Sampling (not in the web version): the standalone app opens the sound card's inputs for it; as a plugin the
  input bus starts disabled and the host may enable it (the AU has none). The input is never sent to the output.
* Stopping does a 30 ms fade-out (the web version cuts dry).
* When a slice moves away from its playhead (control node dragged, Scramble, automation, session switch,
  Region), the playhead jumps into the new slice after 40 ms with a 10 ms crossfade. In the web version it
  kept playing outside the slice until it reached the slice's end.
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
