# Air EQ

A 6-band parametric EQ plugin with dynamic EQ, Mid/Side processing, a spectrum analyzer and
high-frequency "air" saturation. Built with [JUCE](https://juce.com) in C++.
Formats: AU (Logic Pro, GarageBand), VST3 (Ableton Live, Cubase, Reaper, FL Studio, Bitwig...) and a standalone app.
Runs on macOS, Windows and Linux.

**Download: [Releases page](https://github.com/Bagareal/Plugins-audio/releases)** (the releases of Air EQ are called "Air EQ x.y.z"; to install several plug-ins at once use the release "Installer for all plug-ins")

![Air EQ](docs/screenshot.png)

## Features

- 6 bands: Bell, Low Shelf, High Shelf, Low Cut, High Cut, Notch
- Cut slopes 12 / 24 / 36 / 48 dB/oct, Q controls the resonance
- Per-band placement: Stereo, Mid or Side
- Dynamic EQ on bell and shelf bands: threshold, range (cut or boost), attack, release.
  The green curve on the graph shows the gain the dynamic bands are applying right now
- Air saturation: isolates the highs above a chosen frequency (4th-order Linkwitz-Riley high pass),
  drives them through a waveshaper (oversampling selectable: Off, 2x, 4x, 8x) and adds only the generated harmonics back.
  Characters: Tape and Soft (odd harmonics), Tube (odd and even harmonics). Tone and Mix controls
- Presets: factory presets plus your own (save, rename, delete), previous/next buttons, backup of all your presets in one file (export/import)
- Reset: everything, one band, or the air saturation only
- Sidechain: each dynamic band can listen to the plugin's sidechain input instead of its own signal
- Bypass per band (the band stays in place, just switched off), separate from deleting it
- Undo/redo and A/B compare (with Copy) as buttons in the top bar
- Spectrum analyzer, draggable nodes, output gain
- Latency: reported to the host so it is compensated. It depends on the saturator oversampling: 0 samples with Off, 49 with 2x (default), 61 with 4x, 65 with 8x (at 48 kHz). Change the oversampling while the transport is stopped
- The version number is shown at the top right; it turns green when a newer release is available (see [How to update](#how-to-update))

## How to install

Download the file for your system from the **[Releases page](https://github.com/Bagareal/Plugins-audio/releases)**
(open the newest release called "Air EQ x.y.z", then the "Assets" list; or use the "Installer for all plug-ins" release to choose between all the plug-ins):

| System | File |
| --- | --- |
| macOS 11 or newer, Apple Silicon and Intel | `AirEQ-<version>-macos.pkg` |
| Windows 10/11, 64-bit | `AirEQ-<version>-windows-setup.exe` |
| Linux x64 | `AirEQ-<version>-linux-x64.tar.gz` |

### macOS

1. Double-click the `.pkg` file.
2. macOS blocks it the first time (see [Security warnings](#security-warnings-on-macos-and-windows)). Allow it, then open the `.pkg` again.
3. Click Continue and Install, then type your Mac password.
4. Restart Logic Pro (or your DAW).

What gets installed (you can untick parts with the Customize button):

- Audio Unit: `/Library/Audio/Plug-Ins/Components/Air EQ.component`
- VST3: `/Library/Audio/Plug-Ins/VST3/Air EQ.vst3`
- Standalone app: `/Applications/Air EQ.app`

In **Logic Pro**: on an audio track click an **Audio FX** slot > **Audio Units** > **Bagareal** > **Air EQ** > **Stereo**.
If Air EQ is missing, open Logic Pro > Settings > Plug-in Manager, select Air EQ and click **Reset & Rescan Selection**.

### Windows

1. Double-click `AirEQ-<version>-windows-setup.exe`.
2. Windows SmartScreen may block it the first time (see [Security warnings](#security-warnings-on-macos-and-windows)). Allow it.
3. Click Yes when Windows asks for administrator rights, then follow the installer.
4. Restart your DAW and let it rescan the plug-ins.

What gets installed:

- VST3: `C:\Program Files\Common Files\VST3\Air EQ.vst3`
- Standalone app: `C:\Program Files\Bagareal\Air EQ\Air EQ.exe` (with a Start menu shortcut)

### Linux

Replace `0.2.0` with the version you downloaded:

```bash
cd ~/Downloads
tar -xzf AirEQ-0.2.0-linux-x64.tar.gz
cd AirEQ-0.2.0-linux-x64
./install.sh
```

The VST3 goes to `~/.vst3`, the standalone app to `~/.local/bin/air-eq`. No administrator rights needed.

## How to update

Download the new version from the [Releases page](https://github.com/Bagareal/Plugins-audio/releases) and install it
exactly as above: it replaces the old version. Your presets are kept. Then restart your DAW: a DAW keeps the
version it loaded at startup until it is restarted.

The security warning described below appears again for each new version you download.

**From inside the plugin (macOS and Windows).** The version number at the top right of the plugin window turns
green ("Update to x.y.z") when a newer release exists. Click it, then **Download and install**: the installer for your
system is downloaded to your Downloads folder, checked against the checksum published by GitHub, and opened.
Quit your DAW before running it, then open the DAW again. Click the grey version button at any time for
**Check for updates now**.

Privacy: to know whether a newer version exists, the plugin asks GitHub (`api.github.com`, the public releases
list of this repository) when its window opens, at most once every 6 hours. Nothing else is sent apart from the
normal web request (your IP address and the user agent `aireq/<version>`). To turn it off, click the version button and
untick **Check automatically when the window opens**; the setting is stored in a small file in your user settings
folder. On Linux the plugin does not check by itself: the version button opens the Releases page.

## Security warnings on macOS and Windows

The installers are not signed with paid developer certificates (Apple Developer ID, Windows code signing),
so both systems warn you the first time you open a newly downloaded version. The files are built
automatically by GitHub from the code in this repository.

### macOS: "Apple could not verify..." / "cannot be opened"

**macOS 15 Sequoia and newer**

1. Double-click the `.pkg`. When the warning appears, click **Done**.
2. Open **System Settings** > **Privacy & Security**.
3. Scroll down to **Security**: you will see a line saying the `.pkg` was blocked. Click **Open Anyway**.
4. Confirm with your password or Touch ID, then click **Open Anyway** again. The installer starts.

**macOS 14 Sonoma and older**

Control-click (or right-click) the `.pkg`, choose **Open**, then click **Open** in the warning.

**From the Terminal (any macOS version)**

This removes the "downloaded from the internet" mark, then the `.pkg` opens normally
(replace `0.2.0` with the version you downloaded):

```bash
xattr -d com.apple.quarantine ~/Downloads/AirEQ-0.2.0-macos.pkg
```

### Windows: "Windows protected your PC"

1. In the blue SmartScreen window click **More info**.
2. Click **Run anyway**.

If the browser warns while downloading (Edge: "isn't commonly downloaded"), open the download menu,
click the **...** next to the file, then **Keep** > **Show more** > **Keep anyway**.

## Uninstall

- **macOS**: delete `/Library/Audio/Plug-Ins/Components/Air EQ.component`, `/Library/Audio/Plug-Ins/VST3/Air EQ.vst3`
  and `/Applications/Air EQ.app`, or from the Terminal:

  ```bash
  sudo rm -rf "/Library/Audio/Plug-Ins/Components/Air EQ.component" "/Library/Audio/Plug-Ins/VST3/Air EQ.vst3" "/Applications/Air EQ.app"
  sudo pkgutil --forget com.bagareal.aireq.au; sudo pkgutil --forget com.bagareal.aireq.vst3; sudo pkgutil --forget com.bagareal.aireq.app
  ```

- **Windows**: Settings > Apps > Installed apps > Air EQ > Uninstall.
- **Linux**: run `./uninstall.sh` from the extracted folder.

Your presets are not removed (see [Presets](#presets) for the folder).

## Using the interface

| Action | Result |
| --- | --- |
| Drag a node | Frequency and gain |
| Shift + drag (node or knob) | Fine adjustment |
| Mouse wheel on a node | Q |
| Click a node | Floating box next to the node: bypass button (power icon), delete button (X), frequency, gain (slope for cut filters), Q, filter type. Click a value to type it, e.g. `2.5k` |
| Right-click a node | Menu: filter type, reset band, bypass or enable band, remove band. It opens when you release the button |
| Double-click empty graph | Adds a bell band at that point |
| Double-click a node | Deletes the band |
| Click a row in the band list | Selects the band (the knobs below follow it) |
| Double-click a row | Adds the band if the slot is empty, otherwise bypasses or enables it |
| Drag the orange dashed line | Air saturation frequency |
| Double-click a knob, or Alt/Option + click | Resets the knob to its default |
| Double-click a knob value | Type a value |
| Mouse wheel on a knob | Changes the value |
| Cmd/Ctrl + Z | Undo |
| Cmd/Ctrl + Shift + Z, or Ctrl + Y | Redo |
| Delete or Backspace | Deletes the selected band |

Keyboard shortcuts work when the plugin window has the focus (click inside it first).
Keys the plugin does not use, such as the space bar, still go to your DAW.

**Reset buttons**: **Reset** in the top bar puts everything back to default (it asks first).
The small reset icon in the band panel resets the selected band, the one in the air panel resets the saturation.

**Bypass and delete**: the power icon in the node box, the **On** switch in the band panel and a double-click on a
row only bypass the band: it stays on the graph (grey) with all its settings. To remove a band use the **X** in the
node box, a double-click on the node, the Delete key or **Remove band** in the right-click menu.

**Top bar**: the two arrows are Undo and Redo. **A/B** switches between two complete states of the plugin (the active
letter is orange), so you can compare two settings without saving a preset; **Copy** copies the current state into
the other slot. A and B are kept while the plugin stays open in the session, not saved with the project.

**Dynamic EQ**: select a bell or shelf band, turn on **Dynamic** and lower **Thresh** until the green
curve moves. A negative **Range** cuts when the signal goes above the threshold (de-essing, taming
resonances), a positive one boosts.

**Sidechain**: turn on **Sidechain** next to **Dynamic** in the band panel and that band's dynamics are triggered by
the sidechain input instead of the band's own signal. In Logic Pro choose the source track in the **Side Chain**
menu in the plugin header. With no sidechain connected the band uses its own signal.

## Presets

Click the preset name in the top bar to open the list: factory presets first, then yours. The arrows
load the previous or next preset. A `*` after the name means the settings were changed and not saved.

- **Save**: overwrites your preset; on a factory preset it asks for a name.
- **Save as, Rename, Delete**: in the preset list menu.
- **Open preset folder**: shows the files. Presets are plain files: copy them to another computer to share them.
- **Export all my presets (backup)**: saves all your presets in one `.aireqbank` file. Keep it on an external drive or in a cloud folder.
- **Import presets**: reads a `.aireqbank` backup (or a single `.aireqpreset` file). If a preset with the same name already
  exists you choose: Replace, Keep both (the new one gets "(2)" after its name) or Skip.

| System | Preset folder |
| --- | --- |
| macOS | `~/Library/Audio/Presets/Bagareal/Air EQ` |
| Windows | `Documents\Bagareal\Air EQ\Presets` |
| Linux | `~/Documents/Bagareal/Air EQ/Presets` |

Factory presets: Default, De-esser, Vocal Clarity, Drum Bus Air, Mix Bus Sweetener, Kick Tight, Acoustic Guitar.

The DAW's own preset menu (for example in Logic Pro) works too: the whole plugin state is saved with your project.

## Commercial use

- **Using Air EQ in your music**: yes, also for commercial work (records you sell, client mixes, film, ads).
  The licence covers the software, not the audio you make with it. No fee, no credit required.
- **Redistributing or selling the plugin itself, or a modified version**: the code in this repository is under the
  MIT licence, which allows it. The compiled plugin also contains JUCE, which has its own licence: whoever
  distributes it must follow either the AGPLv3 (and publish their source code under it) or the JUCE commercial
  licence (free Starter tier up to a yearly revenue limit, paid tiers above). See [juce.com/get-juce](https://juce.com/get-juce).

## Building from source

Requirements: CMake 3.22 or newer and a C++20 compiler. JUCE 8.0.10 is downloaded automatically.

- macOS: Xcode Command Line Tools (`xcode-select --install`) and CMake (`brew install cmake`).
- Windows: Visual Studio 2022 with "Desktop development with C++", and CMake.
- Linux (Ubuntu): `sudo apt install build-essential cmake git libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev libxext-dev libfreetype-dev libgl1-mesa-dev`

```bash
git clone https://github.com/Bagareal/Plugins-audio.git
cd Plugins-audio
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=ON -DPLUGINS=aireq
cmake --build build --config Release --parallel 8
```

(`-DPLUGINS=aireq` builds only Air EQ; leave it out to build every plug-in of the repository.)

On macOS and Linux the plugins are copied to your user plug-in folders after building
(`~/Library/Audio/Plug-Ins` on macOS, `~/.vst3` on Linux). On macOS, sign the Audio Unit for your Mac and check it:

```bash
codesign --force --deep --sign - "$HOME/Library/Audio/Plug-Ins/Components/Air EQ.component"
killall -9 AudioComponentRegistrar
auval -v aufx AiE2 Bgrl
```

If you built from source before installing with the `.pkg`, delete the copies in `~/Library/Audio/Plug-Ins`
so your DAW does not see two versions:

```bash
rm -rf "$HOME/Library/Audio/Plug-Ins/Components/Air EQ.component" "$HOME/Library/Audio/Plug-Ins/VST3/Air EQ.vst3"
```

### Tests

```bash
ctest --test-dir build -C Release --output-on-failure -R AirEQTests
```

They check filter gains, cut slopes, the dynamic band, Mid/Side placement, the saturator harmonics,
stability with extreme settings, state save/restore, presets and undo/redo.

### Making a release

Every push to `main` is built and tested on macOS, Windows and Linux by GitHub Actions
(`.github/workflows/build.yml` in the repository root). To publish a new version, change `version` in
`plugins/aireq/plugin.json` and push to `main`. When the builds pass, GitHub creates the release `aireq-v<version>`
with the three installers on the [Releases page](https://github.com/Bagareal/Plugins-audio/releases), and refreshes the
"Installer for all plug-ins" release. Pushes that do not change the version are built and tested, without a new release.

## Not implemented yet

Linear phase mode, resizable window.

## Licence

The code in this repository is released under the MIT licence (see `LICENSE`).
JUCE is used under its own licence; see [juce.com/get-juce](https://juce.com/get-juce).
