# Decisions log (draft for the shared ixi JUCE app guide)

Running list of design / behaviour / workflow decisions agreed with the user while building
Slicer (and Lauki). At the end it becomes a guide for future ixi apps, so they all look and
behave the same. Add a line whenever something new is decided.

## Workflow
- Answer in Spanish. Build + test + commit locally after each change; push only when the user
  says so ("sube"). Work on a branch; when the user says "mergea", Claude opens the PR and
  merges it (never without being told). Tags `v*` only when asked.
- Avoid unnecessary GitHub builds: cosmetic / minor changes (texts, labels, tooltips, colours,
  layout, docs) are built and tested in the session (screenshot crop) and go with the next batch
  worth trying or with the merge, not pushed on their own.
- After a UI change, show a screenshot crop. When a CI build to test finishes, give the
  per-platform artifact download links and the run page.
- Changes that affect both apps are passed to the other app's session with exact specs.

## Project / CI
- JUCE 9.0.6 via CMake (FetchContent, `-DJUCE_DIR` override); it was 8.0.12 until v0.2.x. JUCE 9
  needs `libxi-dev` (XInput2) on Linux; no source changes were needed in Slicer. Standalone + VST3 + LV2 (+ AU).
- GPL-3.0-or-later. GitHub Actions only when needed: a pushed work branch builds only the Linux
  Standalone (no plugins, no tests: the full tests run in the session); pushes to main and PRs
  build nothing; tags and manual runs build Linux / macOS (universal) / Windows (a `plan` job builds the matrix). Tests on Linux,
  Release on `v*` tags, docs-only changes skipped. Actions on Node 24 versions.
- Linux binaries are built on `ubuntu-22.04` (glibc 2.35): they run on older distros than a
  24.04 build would. Only the build job; the plan / release jobs stay on 24.04.
- README: short description of the program + screenshot (`docs/screenshot.png`).

## Standalone window
- Linux: JACK (ixi-juce-guide §4). `JUCE_JACK=1`; on the first run (flag `jackChecked`) the Standalone switches
  to JACK if a server answers (pipewire-jack included) and saves it; a device chosen later wins. One client
  with `in_N` / `out_N` ports (one per channel of the device; the extra ones stay idle).
- Maximise button (setTitleBarButtonsRequired via callAsync, or the window opens at its
  minimum size). Restore after un-maximise tracked by the app (KDE did not restore).
- Options menu only has "Audio/MIDI Settings..." (custom standalone app,
  JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP). Save/load/reset state lives in Session.
- The app reopens with the state it was closed with (settings file).

## Look
- Messages are toasts (bottom right of the main area, 16 px from the edges; dark #1e293b box,
  radius 6, white 12 px bold text; 2.4 s then a 180 ms fade; a new one replaces the old one), no
  status line. Short English sentences ending with a period, names in quotes, "·" as separator:
  `Session "drums" loaded. Missing: kick.wav.` Same component as Lauki (guide templates/ui/Toast.h).
- Randomising positions is called **Scramble** (section title); its buttons say only what they
  scramble ("White", "Layers (L)", "All (Layers + Control)"), no "Rnd" / "Random" prefix.
- No bold text in the side panel, nor in the top bar's master box (Vol, its dB value, the L / R peaks; as Lauki).
  The ixi logo (white + orange, no grey frame) is the link to the site
  (`ui::LogoLink`: tooltip "www.ixi-audio.net", pointing hand); no text link, no square before the app name.
- Destructive actions: danger style, click twice ("Sure?", armed style, 3 s) — ConfirmButton.
- Sample menu with the label "Sample" on its left; empty it reads "— Choose or import audio —".
- Samples row (same as Lauki): `Load Sample(s)` (dark, no icon, rest of the width) | `delete` | `delete all` (ConfirmButton,
  danger, a quarter of the width each, 6 px gaps). `delete` removes the sample shown in the menu from the library
  (file kept); in Slicer the next one (or the previous) becomes active and playback goes on, none left = stop.
- Compact right panel (as Lauki v0.3.0): every card fits at the default window size (1280 x 780) without
  scrolling; a tighter spacing is used only when the normal one does not fit (the Sample and Source menus are
  then 20 px high; 2 px to spare at 1280 x 780). Background and
  Hide Guides (G) share one row (the colour's hex is the swatch's tooltip); Reverse and Invert Pan share one row
  (no FORWARD / NORMAL badges); the Layers menu sits on the LAYERS & MOVEMENT title row; Scramble in two rows.
- Selection mark (common rule, ixi-juce-guide §3): a frame separate from the box, never its own border:
  1 px blue #2563eb 3 px outside the 10 px box, 1 px white just inside it; the same for one or many; selected
  boxes are drawn on top. Slicer keeps the muted fade on the frame too.
- Shared look (owner, Dec 2026; ixi-juce-guide §3, GrainBox's design review): last card **SETTINGS & SESSIONS**;
  **Pitch Range** (was "Vertical Pitch Range"), value `-12 to +12 st`; Play / Stop and Hide Panel icons from
  the shared kit (`playIcon`, `stopIcon`, `panelIcon` in UiKit.h, copied from IxiUiKit.h).
- **Region (Start / End)** as Lauki, from the guide's `templates/ui/RegionEditor.h` (`Source/RegionEditor.h`,
  namespace `ui`): title + `Full` button, 120 bars, 12 px handles, no blue top/bottom lines; a click outside the
  band moves the nearest edge, drag the band to move it, double-click anywhere or Full = 0-100 % (toast);
  `In … | Dur: … | Out …`. Values are the `clipStart` / `clipEnd` host parameters (rounded to 0.001), one
  gesture per drag / Full / double-click; at mouse-up the playheads left outside jump into the region.

## Sampling (same card as Lauki's)
- SAMPLING card between Layers & Movement and Settings: title | meter (-60...+6 dBFS, amber mark = Start at) |
  READY / WAITING / ● REC m:ss.s; Source menu (Input 1, Input 2, Input 1+2, Slicer output, Input + Slicer output);
  Start at slider (all the way left = off); button "● Sample (R)" / "■ Stop (R)" (blinks) / "Waiting… (R to cancel)".
  Instead of Lauki's "Into selected pad": a "Make it the active sample" OFF/ON row (default ON): ON = the new
  sample becomes the active one; OFF = only added to the list (active anyway if there was none). Plugin state.
- Shortcut **R** in every app (Lauki had it first; ixi-juce-guide §3). Scramble Layers moved from R to **L**
  (L = Layers, next to N = Nodes). Rec WAV in the top bar stays as it is.
- Files: `~/Music/Slicer/recordings/rec-NNN.wav`, 32-bit float, max 1 minute; loaded like an imported file, so
  sessions and the plugin state find them by path. Source and Start at are plugin state, not session data.
- Audio input: optional stereo bus, enabled in the Standalone; disabled by default in VST3 / LV2 (the host may
  enable it); none in the AU. The input is never mixed into the output, so the Standalone keeps it unmuted.
  Also when the host bypasses Slicer: `processBlockBypassed` outputs silence (JUCE's default would pass the
  input through).
- Rec WAV (top bar): **24-bit stereo** WAV, like Lauki (ixi-juce-guide §3); a mono output goes to both
  channels. The audio thread only try-locks the writer (SpinLock, as Lauki). Stopping with no frames written
  (e.g. the engine was suspended) says "Nothing was recorded." instead of offering an empty file.

## Sessions
- JSON with `"app"`, settings, `samples` [{path, name}] and `activeSample`. Sessions of
  another app are refused. Suggested name `<app>-<sample>-<date>.json`.
- Samples: absolute path, else looked for by name next to the session file; missing ones are
  reported. Same files already loaded → no reload.
- The list and the selected session are saved in the plugin/app state.
- Layout: row 1 `Session [combo][×][Save][Import]`; row 2 `[new session] ... [reset to default]`
  (sizes in the Slicer InspectorPanel). Combo texts "No sessions" / "None selected".
- Picking the current session again reloads it. × removes it from the list (file kept, no
  confirmation), enabled whenever a session is selected. Import: multi-select, only the
  chosen files. new session = no samples + defaults; reset = defaults, keeps samples.
- Switching sessions never starts or stops playback (new samples load while the old one
  plays, then the library is swapped).

## Pitfalls already hit
- `if (auto* a = juce::JSON::parse (...).getArray())` dangles: keep the var in a local.
- A plain ComboBox does not fire when the selected item is picked again.
- Hosts call get/setState and the destructor from their own thread (LV2 on Linux: always).
  Applying a session there races the editor (heap corruption). Lock the message thread, but with
  a time limit: JUCE-based hosts block their message thread during getState, so a plain
  MessageManagerLock deadlocks. Fallback: cached state / apply later on the message thread.
- Under Xvfb, JUCE desktop windows need a window manager (openbox), or X fails with BadAtom.
- A host test must never send a block larger than prepareToPlay announced (it corrupts the
  VST3 wrapper's buffers, which looks like a plugin bug).

## Animation
- Moving boxes, playheads and meters are redrawn at a fixed 15 fps (dragging at 60). No
  control in the UI and not stored in sessions.

## Playback
- A playhead never stays outside its slice: when the slice moves away from it, it jumps into the
  slice after 40 ms (5 ms fade out / 5 ms fade in). Region does it at once on mouse-up.
- Output channels = the output bus (1 or 2), not the buffer's channel count: the buffer has
  max(in, out) channels, so a mono output with a stereo input gets the mono downmix on channel 0.
- Samples are decoded whole into memory (float): files longer than **30 minutes** are refused with a
  message (a long file takes gigabytes, and a damaged FLAC / Ogg header can claim hours); an allocation
  failure is reported instead of crashing. Loading stops between files / 1M-frame chunks when the
  processor is destroyed.

## Code review (2026-12-19)
- Checked with ASan + UBSan and TSan builds of SlicerTest (see CLAUDE.md, Build & test).
- A drag cancelled by opening Help ends the node's host gestures (touch automation stopped writing).
- `StyledButton::setStyle / setFontPx / setRadius` repaint only on a real change; the Play button's
  icon is set only when the play state changes (it was repainting ~35 buttons a second while idle).

## Versions and releases
- Tags `vX.Y.Z` (0.x.y until the app is finished), CMake project version = tag, release title
  "<App> vX.Y.Z", zips `<App>-vX.Y.Z-<Platform>.zip`. The app shows "v<version>" next to its name
  (it used to say "v.25th"). The user creates the tag (from the web or the terminal); the release
  job creates the release or, if it exists, uploads the zips.

## Pitch grid
- "Grid" selector (replaces "Snap to Grid"): Off / Cents / Scale / Harmonic, plus a Scale selector
  with SonicPen's scales (same ids, names and steps; its "Free" is Grid Off). Only the Grey node
  snaps; the boxes (layer volume) never do.
- Scale: the root is the sample's own pitch (0 st). Every layer's pitch (base + i x spread) is
  quantised to the nearest scale note, so all layers always play in the scale.
- Harmonic: as SonicPen's "Harmonic series of the lowest note": harmonics h1, h2, h3... of the
  bottom of the pitch range; every layer is quantised to the nearest one.
- Cents: the old snap, Grey node only. Sessions: `pitchGrid` / `scale` (ids); `snapGrid` still
  written (true = Cents) and read from web / older sessions.
- The grid lines are drawn on the field with the guides (root / octaves stronger).
