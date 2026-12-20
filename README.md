# Plugins audio

Audio plug-ins by Bagareal, built with [JUCE](https://juce.com) in C++. Formats: AU (Logic Pro, GarageBand),
VST3 (Ableton Live, Cubase, Reaper, FL Studio, Bitwig...) and a standalone app. macOS, Windows and Linux.

| Plug-in | What it is | Folder |
| --- | --- | --- |
| **Air EQ** | 6-band parametric EQ with dynamic EQ, Mid/Side and high-frequency "air" saturation | [plugins/aireq](plugins/aireq) |
| **goldRack** | Vocal channel strip: EQ with console colours, saturation, de-esser, de-ploser, compressor with gate | [plugins/goldrack](plugins/goldrack) |
| **Emulamic** | Free vocal colour: the response, proximity effect and tube stage of a large-diaphragm tube condenser, for recorded voices, with a menu of seven microphones | [plugins/emulamic](plugins/emulamic) |

### Air EQ

[![Air EQ](plugins/aireq/docs/screenshot.png)](plugins/aireq)

### goldRack

[![goldRack](plugins/goldrack/docs/screenshot.png)](plugins/goldrack)

### Emulamic

[![Emulamic](plugins/emulamic/docs/screenshot.png)](plugins/emulamic)

**Download: [Releases page](https://github.com/Bagareal/Plugins-audio/releases)**

## How to install

There are two ways, both on the [Releases page](https://github.com/Bagareal/Plugins-audio/releases):

- **One installer for all plug-ins** (release **Installer for all plug-ins**): you choose which plug-ins and which formats to install.
- **One installer per plug-in** (releases called **Air EQ x.y.z**, **goldRack x.y.z**, **Emulamic x.y.z**): installs only that plug-in.

| System | General installer | Single plug-in |
| --- | --- | --- |
| macOS 11 or newer, Apple Silicon and Intel | `Plugins-audio-installer-macos.pkg` | `<name>-<version>-macos.pkg` |
| Windows 10/11, 64-bit | `Plugins-audio-installer-windows-setup.exe` | `<name>-<version>-windows-setup.exe` |
| Linux x64 | `Plugins-audio-installer-linux-x64.tar.gz` | `<name>-<version>-linux-x64.tar.gz` |

### macOS

1. Double-click the `.pkg` file. macOS blocks it the first time: see [Security warnings](#security-warnings-on-macos-and-windows).
2. Click Continue. In the step **Installation Type** click **Customize** to tick the plug-ins and formats
   (Audio Unit, VST3, Standalone app) you want. Then Install, and type your Mac password.
3. Restart Logic Pro (or your DAW).

### Windows

1. Double-click the `.exe`. SmartScreen may block it the first time: see [Security warnings](#security-warnings-on-macos-and-windows).
2. Click Yes when Windows asks for administrator rights.
3. In the general installer, choose **Custom installation** and tick the plug-ins in the list (VST3 and Standalone app for each).
4. Restart your DAW and let it rescan the plug-ins.

### Linux

```bash
cd ~/Downloads
tar -xzf Plugins-audio-installer-linux-x64.tar.gz
cd Plugins-audio-installer-linux-x64
./install.sh                      # shows the list and asks which plug-ins to install
./install.sh --plugins aireq      # or choose on the command line (ids: aireq, goldrack, emulamic)
./install.sh --all --no-standalone  # everything, VST3 only
```

VST3 goes to `~/.vst3`, standalone apps to `~/.local/bin`. No administrator rights needed.
`./install.sh --list` shows what is in the package; `./uninstall.sh` removes plug-ins (same options).

## How to update

Install the new version over the old one: it replaces it, presets are kept. On macOS and Windows the version number at
the top right of each plug-in window turns green when a newer version of *that plug-in* exists; click it to download
and open its installer. See each plug-in's README for details and privacy.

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

```bash
xattr -d com.apple.quarantine ~/Downloads/Plugins-audio-installer-macos.pkg
```

### Windows: "Windows protected your PC"

1. In the blue SmartScreen window click **More info**.
2. Click **Run anyway**.

If the browser warns while downloading (Edge: "isn't commonly downloaded"), open the download menu,
click the **...** next to the file, then **Keep** > **Show more** > **Keep anyway**.

## Uninstall

- **macOS**: delete the plug-in files (see the plug-in's README for the exact paths), for example for Air EQ:
  `/Library/Audio/Plug-Ins/Components/Air EQ.component`, `/Library/Audio/Plug-Ins/VST3/Air EQ.vst3`, `/Applications/Air EQ.app`.
- **Windows**: Settings > Apps > Installed apps > the plug-in (or **Bagareal Audio Plugins** if you used the general installer) > Uninstall.
- **Linux**: run `./uninstall.sh` from the extracted folder.

## Building from source

Requirements: CMake 3.22 or newer and a C++20 compiler. JUCE 8.0.10 is downloaded automatically.

- macOS: Xcode Command Line Tools (`xcode-select --install`) and CMake (`brew install cmake`).
- Windows: Visual Studio 2022 with "Desktop development with C++", and CMake.
- Linux (Ubuntu): `sudo apt install build-essential cmake git libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev libxext-dev libfreetype-dev libgl1-mesa-dev`

```bash
git clone https://github.com/Bagareal/Plugins-audio.git
cd Plugins-audio
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=ON
cmake --build build --config Release --parallel 8
ctest --test-dir build -C Release --output-on-failure
```

`-DPLUGINS="aireq"` builds only the listed plug-ins. To make the installers from your build:
`python tools/package.py --build-dir build --out dist` (needs `pkgbuild`/`productbuild` on macOS,
[Inno Setup](https://jrsoftware.org/isinfo.php) on Windows).

## Repository layout

```
plugins/<id>/        one folder per plug-in: plugin.json (name, version, codes), CMakeLists.txt, Source/, tests/, README.md
shared/src/          code used by every plug-in: update check, dialogs, version button
cmake/               CMake helpers used by the plug-ins
tools/               package.py (installers), release.py (GitHub releases), plugins.py (reads plugin.json)
packaging/           files used by the installers (Linux scripts, macOS install script)
.github/workflows/   build, test and release on macOS, Windows and Linux
```

## Contributing

Rules every plug-in follows (structure, update button, installers, releases, what must never change, credits):
[CONTRIBUTING.md](CONTRIBUTING.md). Read it before adding or changing a plug-in.

## Adding a plug-in

Copy the structure of an existing plug-in folder and fill in its `plugin.json`: the build, the installers (single and
general), the CI and the releases pick it up without other changes. Step by step: [docs/adding-a-plugin.md](docs/adding-a-plugin.md).

## Making a release

Every push to `main` is built and tested on macOS, Windows and Linux. To publish a new version of a plug-in,
change `version` in `plugins/<id>/plugin.json` and push to `main`. When the builds pass, GitHub creates the release
`<id>-v<version>` (for example `aireq-v0.4.4`) with that plug-in's installers, and refreshes the release
**Installer for all plug-ins** (tag `installer`) with the current versions of all plug-ins.

## Licence

The code in this repository is released under the MIT licence (see `LICENSE`). A plug-in folder with its own
`LICENSE` file is credited to the author named there.
JUCE is used under its own licence: free for open-source use under the AGPLv3, or under the JUCE commercial licence
(free Starter tier up to a yearly revenue limit, paid tiers above). See [juce.com/get-juce](https://juce.com/get-juce).
