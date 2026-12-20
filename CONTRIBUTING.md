# Contributing

This repository is a suite of audio plug-ins that share one build, one installer and one release system. Every
plug-in lives in its own folder, has its own author, and follows the same rules so that it installs, updates and
looks like the others. These rules are written for people and for AI assistants (Claude, Codex...) that add or
change plug-ins: read this file and [docs/adding-a-plugin.md](docs/adding-a-plugin.md) before writing code.

Collaborators push directly to `main`. There are no pull requests or branch protection, so check your work locally
(see "Before you push") and do not break the other plug-ins.

## What every plug-in must follow

These rules are always the same and are not negotiable per plug-in.

1. **Technology**: JUCE/C++ with CMake. Formats: AU (macOS only), VST3 and Standalone. Systems: macOS, Windows, Linux.
   Licence: MIT.
2. **Layout**: one folder `plugins/<id>/` with `plugin.json`, `CMakeLists.txt`, `README.md`, `Source/`, `tests/`,
   `docs/screenshot.png`. Start by copying `plugins/goldrack` (the newest one).
3. **`plugin.json` is the single source of truth** for name, version, codes, bundle id and Windows GUID. The version
   is written only there. Do not edit `tools/package.py`, the CI workflow or the release scripts to add a plug-in:
   a new `plugin.json` is picked up automatically.
4. **Two installers per plug-in**: its own installer (`.pkg`, `-setup.exe`, `.tar.gz`) and its entry in the general
   installer "Installer for all plug-ins". Both come from `plugin.json`, nothing to do by hand.
5. **Version button inside the plug-in**: always `UpdateButton` from `shared/src`, in the top right of the header, at
   the same height as the preset bar, in the same position as in the other plug-ins. It shows the installed version in
   grey and turns green ("Update to x.y.z") when a newer version exists; a click downloads and opens that plug-in's
   installer. Its menu is always the same: check now, automatic check on opening (on by default, can be turned off),
   open the releases page. Do not write a different update UI.
6. **Separate releases per plug-in**: tag `<id>-v<version>`. The update button of a plug-in only reads tags with its
   own prefix. Release asset names do not change: `<installerPrefix>-<version>-macos.pkg`,
   `-windows-setup.exe`, `-linux-x64.tar.gz` (the updater matches the end of the name).
7. **Shared code requirements**: the plug-in provides `Source/GUI/Theme.h` (`namespace theme` with `background`,
   `panel`, `panelEdge`, `text`, `textDim`, `dynamic`, `font()`) and `Source/GUI/PresetBar.h` (which defines
   `IconButton`). Each plug-in keeps its own theme, preset bar and preset manager: plug-ins are meant to look
   different from each other.
8. **Tests**: DSP tests in `tests/DspTests.cpp`, a console program using `check(ok, name, value)` that prints
   PASS/FAIL (filter gains and slopes, saturation harmonics, stability with extreme values, state save/restore,
   presets, CPU). It runs with `ctest`. Given a path as argument it draws the plug-in window to a PNG: this is how
   the screenshots are made.
9. **Documentation**: the plug-in `README.md` is in English (how to use it, presets, CPU, latency) with a screenshot
   in `docs/screenshot.png`. Add a row to the table and the screenshot to the root `README.md`.

## How a plug-in is built (same scheme for all)

- `Source/Parameters.h`: parameter ids and list names (`namespace params`), used by an `AudioProcessorValueTreeState`
  in the processor.
- `Source/DSP/*.h`: the audio engine, header-only, with no dependency on the GUI, so it can be tested offline. Write
  the DSP and its tests first, the interface after.
- `Source/PluginProcessor.*`: buses, `isBusesLayoutSupported`, latency declared with `setLatencySamples` (it changes
  with oversampling/HQ mode; update it with `handleAsyncUpdate`), state saving and restoring.
- `Source/PluginEditor.*` and `Source/GUI/*`: the interface.
- `Source/PresetManager.*`: factory presets in code, user presets on disk. macOS:
  `~/Library/Audio/Presets/Bagareal/<plug-in name>`; Windows and Linux: `<Documents>/Bagareal/<plug-in name>/Presets`.
  Each plug-in has its own file extensions (`.aireqpreset`, `.goldrackpreset`...). Include backup of all presets in
  one file, a way to save presets, and a reset button for the controls.
- Settings (for example the automatic update check) go in a `.settings` file in `Bagareal/<plug-in name>` in the user
  settings folder.
- HQ/Eco mode with oversampling (HQ by default) where the processing needs it, with the latency declared to the DAW.
  Measure the CPU and write it in the plug-in README.

## What never changes after the first release

Changing any of these makes DAWs see a different plug-in, breaks presets and sessions, or installs a second copy
instead of updating the first:

- `id`, `bundleId`, `pluginCode`, `manufacturerCode`, `windowsAppId`
- the plug-in `name` / `product` (the preset and settings folders depend on it)
- parameter ids
- preset file extensions
- installer asset names

`pluginCode` is 4 characters and must be unique among all plug-ins in this repository (used so far: `AiE2`, `GdRk`).
`manufacturerCode` is always `Bgrl`, and bundle ids are `com.bagareal.<id>`: the suite shares one brand, so that all
plug-ins go in the same installer and the same preset folders.

## Authors and credits

The suite brand is shared, but every plug-in is credited to the person who wrote it:

- Put the author's name in the plug-in `README.md` ("Author: ...") and in its about/credits text if it has one.
- Put a `LICENSE` file in `plugins/<id>/` with the MIT text and the author's own copyright line
  (`Copyright (c) <year> <author name or GitHub nick>`). The root `LICENSE` covers the rest of the repository.
- Do not change the author of an existing plug-in.

## Versions and releases

- Change `version` in `plugins/<id>/plugin.json` (`major.minor.patch`) and push to `main`. The CI builds and tests on
  macOS, Windows and Linux; when it passes it creates the release `<id>-v<version>` with that plug-in's installers and
  refreshes the release **Installer for all plug-ins** (tag `installer`). Without a version change the CI builds and
  tests but publishes nothing.
- If the release for a tag already exists the CI does not touch it. To republish the same version, delete the release
  and the tag on GitHub, then run the workflow again.
- Windows installers keep the same `windowsAppId`, so a new installer updates the old one. macOS packages have ids
  `<bundleId>.au|vst3|app`, are not relocatable, and always replace what is installed. The general installer uses the
  same ids as the single installers, so they update each other.
- In-plug-in update (macOS and Windows): it reads the releases of this repository whose tag starts with `<id>-v`,
  picks the highest version, downloads the asset ending in `macos.pkg` or `windows-setup.exe`, checks the SHA-256
  published by GitHub and only accepts URLs under `https://github.com/bagareal/plugins-audio/releases/download/`.
  On Linux it does not check by itself: the button opens the releases page.
- The installers are not signed with paid certificates. macOS packages are ad-hoc signed (`codesign --sign -`); the
  security warnings are explained in the root `README.md`.

## Before you push

```bash
python3 tools/plugins.py list                      # your plug-in must appear here
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=ON
cmake --build build --parallel 8
ctest --test-dir build --output-on-failure
```

Build requirements are in the "Building from source" section of the root `README.md`. The full build of all plug-ins
with LTO takes around 15 minutes on 2 CPU cores.

If you change anything in `shared/`, `cmake/`, `tools/` or `packaging/` you change it for every plug-in: build and
test all of them, and do not edit the folder of a plug-in that is not yours except for the shared parts you changed.

## Known traps

- **Logic (Audio Unit)**: `isBusesLayoutSupported` must accept any main layout (like JUCE's NoiseGate example) and the
  sidechain bus must be active by default, otherwise Logic does not show the Side Chain menu. After a bus change Logic
  keeps the old configuration; the only fix so far is a new `pluginCode`, which makes it a different plug-in, so get
  the buses right before the first release. Check with `auval -v aufx <pluginCode> Bgrl` (the CI does it).
- **Windows**: the shared VST3 folder needs administrator rights, so the copy after the build is turned off on Windows
  (`COPY_PLUGIN_AFTER_BUILD FALSE`) and the installer does it. On macOS and Linux the build copies to the user folders:
  anyone who also installed with the pkg must delete the copies in `~/Library/Audio/Plug-Ins` to avoid two versions.
- **macOS scripts**: the runners have bash 3.2, which is why the packages are built with Python (`tools/package.py`).
- **Linux build packages**: `libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev
  libxcomposite-dev libxext-dev libfreetype-dev libgl1-mesa-dev` (after `apt-get update`).
