# goldRack

A vocal channel strip plugin: EQ with selectable console colours, Vintage/Modern saturation, de-esser,
de-ploser and a one-knob compressor with gate. The five modules can be put in any order.
Built with [JUCE](https://juce.com) in C++.
Formats: AU (Logic Pro, GarageBand), VST3 (Ableton Live, Cubase, Reaper, FL Studio, Bitwig...) and a standalone app.
Runs on macOS, Windows and Linux.

**Download: [Releases page](https://github.com/Bagareal/Plugins-audio/releases)** (the releases of goldRack are called "goldRack x.y.z"; to install several plug-ins at once use the release "Installer for all plug-ins")

![goldRack](docs/screenshot.png)

## Modules

| Module | What it does | Controls |
| --- | --- | --- |
| **EQ** | Fixed vocal bands: high-pass filter, low shelf, sweepable mid bell, high band, air shelf. The **colour** changes the band frequencies, the curve shapes and the saturation of the console style | Colour, HPF, Low, Mid, Mid freq, High, Air, Color sat |
| **Saturate** | Vocal saturation. **Vintage**: warm, tube-like, mostly 2nd and 3rd harmonics. **Modern**: hard, gritty clipping focused on the upper mids (the aggressive rap vocal sound) | Mode, Drive, Tone, Mix, Output |
| **De-ess** | Turns down sibilance above the chosen frequency. **Split** reduces only that band, **Wide** the whole signal. **Listen** plays only the band the detector hears | Mode, Freq, Thresh, Range, Listen, Sidechain |
| **De-plose** | Fast reduction of the low band (below Freq) when a plosive ("p", "b") pushes it over the threshold | Freq, Thresh, Range, Listen |
| **Comp** | One-knob vocal compressor: **Comp** lowers the threshold and adds make-up gain together. Gate/expander for breaths and noise between phrases, peak limiter at -1 dBFS | Comp, Gate, Output; Advanced: Attack, Release, Ratio; Auto release, Sidechain |

### EQ colours

The names describe a style of console; they are not affiliated with any manufacturer.

| Colour | Curves | Saturation (Color sat) |
| --- | --- | --- |
| Clean | Transparent, no extras | None |
| British E | Constant Q, bright bell high band, 18 dB/oct HPF | Soft, odd harmonics |
| British G | Proportional Q (narrower with more gain) | Lighter, odd harmonics |
| Class A | Broad curves, low shelf with the dip above the boost | Transformer style, even + odd harmonics |
| American | Strongly proportional Q, punchy | Harder knee, odd harmonics |

**Color sat** adds the saturation of the colour after the filters (0 % = off). It has no effect with Clean.

### Order, Eco / HQ, CPU and latency

- The cards under the display show the processing order from left to right. Drag a card left or right to move the
  module. Click the LED on a card to switch the module on or off (a 10 ms crossfade, no clicks).
- **HQ** (default) runs the whole chain at twice the sample rate: cleaner saturation and high EQ bands.
  Latency: 4 samples at 48 kHz, reported to the DAW so it is compensated. Turn HQ off (**Eco**) for zero latency
  and half the CPU. Switch it while the transport is stopped.
- CPU, measured on one core with all modules on (stereo, 48 kHz): about 1.6 % in Eco, 3.5 % in HQ.

## How to install

Download the file for your system from the **[Releases page](https://github.com/Bagareal/Plugins-audio/releases)**
(open the newest release called "goldRack x.y.z", then the "Assets" list; or use the "Installer for all plug-ins" release to choose between all the plug-ins):

| System | File |
| --- | --- |
| macOS 11 or newer, Apple Silicon and Intel | `goldRack-<version>-macos.pkg` |
| Windows 10/11, 64-bit | `goldRack-<version>-windows-setup.exe` |
| Linux x64 | `goldRack-<version>-linux-x64.tar.gz` |

### macOS

1. Double-click the `.pkg` file.
2. macOS blocks it the first time (see [Security warnings](#security-warnings-on-macos-and-windows)). Allow it, then open the `.pkg` again.
3. Click Continue and Install, then type your Mac password.
4. Restart Logic Pro (or your DAW).

What gets installed (you can untick parts with the Customize button):

- Audio Unit: `/Library/Audio/Plug-Ins/Components/goldRack.component`
- VST3: `/Library/Audio/Plug-Ins/VST3/goldRack.vst3`
- Standalone app: `/Applications/goldRack.app`

In **Logic Pro**: on an audio track click an **Audio FX** slot > **Audio Units** > **Bagareal** > **goldRack** > **Stereo** (or Mono).
If goldRack is missing, open Logic Pro > Settings > Plug-in Manager, select goldRack and click **Reset & Rescan Selection**.

### Windows

1. Double-click `goldRack-<version>-windows-setup.exe`.
2. Windows SmartScreen may block it the first time (see [Security warnings](#security-warnings-on-macos-and-windows)). Allow it.
3. Click Yes when Windows asks for administrator rights, then follow the installer.
4. Restart your DAW and let it rescan the plug-ins.

What gets installed:

- VST3: `C:\Program Files\Common Files\VST3\goldRack.vst3`
- Standalone app: `C:\Program Files\Bagareal\goldRack\goldRack.exe` (with a Start menu shortcut)

### Linux

Replace `0.1.0` with the version you downloaded:

```bash
cd ~/Downloads
tar -xzf goldRack-0.1.0-linux-x64.tar.gz
cd goldRack-0.1.0-linux-x64
./install.sh
```

The VST3 goes to `~/.vst3`, the standalone app to `~/.local/bin/goldrack`. No administrator rights needed.

## How to update

Download the new version from the [Releases page](https://github.com/Bagareal/Plugins-audio/releases) and install it
exactly as above: it replaces the old version. Your presets are kept. Then restart your DAW: a DAW keeps the
version it loaded at startup until it is restarted.

**From inside the plugin (macOS and Windows).** The version number at the top right of the plugin window turns
green ("Update to x.y.z") when a newer release exists. Click it, then **Download and install**: the installer for your
system is downloaded to your Downloads folder, checked against the checksum published by GitHub, and opened.
Quit your DAW before running it, then open the DAW again. Click the grey version button at any time for
**Check for updates now**.

Privacy: to know whether a newer version exists, the plugin asks GitHub (`api.github.com`, the public releases
list of this repository) when its window opens, at most once every 6 hours. Nothing else is sent apart from the
normal web request (your IP address and the user agent `goldrack/<version>`). To turn it off, click the version button and
untick **Check automatically when the window opens**. On Linux the plugin does not check by itself: the version
button opens the Releases page.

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

**From the Terminal (any macOS version)** (replace `0.1.0` with the version you downloaded):

```bash
xattr -d com.apple.quarantine ~/Downloads/goldRack-0.1.0-macos.pkg
```

### Windows: "Windows protected your PC"

1. In the blue SmartScreen window click **More info**.
2. Click **Run anyway**.

## Uninstall

- **macOS**:

  ```bash
  sudo rm -rf "/Library/Audio/Plug-Ins/Components/goldRack.component" "/Library/Audio/Plug-Ins/VST3/goldRack.vst3" "/Applications/goldRack.app"
  sudo pkgutil --forget com.bagareal.goldrack.au; sudo pkgutil --forget com.bagareal.goldrack.vst3; sudo pkgutil --forget com.bagareal.goldrack.app
  ```

- **Windows**: Settings > Apps > Installed apps > goldRack > Uninstall.
- **Linux**: run `./uninstall.sh` from the extracted folder.

Your presets are not removed (see [Presets](#presets) for the folder).

## Using the interface

| Action | Result |
| --- | --- |
| Click a module card | Shows its controls below and its graph in the display |
| Click the LED on a card | Module on / off |
| Drag a card left or right | Changes the processing order |
| Drag an EQ node in the display | Low, High, Air: gain. Mid: gain and frequency. HPF (the "/" node): frequency |
| Double-click an EQ node | Resets that band |
| Shift + drag a knob | Fine adjustment |
| Double-click a knob, or Alt/Option + click | Resets the knob to its default |
| Reset icon in the module panel | Resets that module |
| Cmd/Ctrl + Z | Undo |
| Cmd/Ctrl + Shift + Z, or Ctrl + Y | Redo |

The window can be resized from the bottom-right corner.

**The display** follows the selected module: EQ curve with the output spectrum, the saturation transfer curve
(input level to output level, the dot is the current input peak), or the history of the gain reduction (gold, from the
top) over the input level (grey) for De-ess, De-plose and Comp, with the threshold as a dashed line.

**VU meters**: **VU IN** shows the input level (0 VU = -18 dBFS RMS). The second meter shows the gain reduction of the
selected dynamics module (the compressor when EQ or Saturate is selected).

**Top bar**: Undo, Redo, **A/B** (two complete states to compare without saving a preset), **Copy** (current state to the
other slot), the preset browser, Save, Reset (everything back to default), **HQ**, and the version / update button.

**Sidechain**: the de-esser and the compressor can listen to the sidechain input (switch **Sidechain** on in the module).
In Logic Pro choose the source track in the **Side Chain** menu in the plugin header. With nothing connected the
module uses its own signal.

## Presets

Click the preset name in the top bar to open the list: factory presets first, then yours. The arrows load the
previous or next preset. A `*` after the name means the settings were changed and not saved.
The menu also has Save as, Rename, Delete, Open preset folder, **Export all my presets** (one `.goldrackbank` backup file)
and **Import presets**. Presets include the module order.

| System | Preset folder |
| --- | --- |
| macOS | `~/Library/Audio/Presets/Bagareal/goldRack` |
| Windows | `Documents\Bagareal\goldRack\Presets` |
| Linux | `~/Documents/Bagareal/goldRack/Presets` |

Factory presets: Default, Lead Vocal Clean, Rap Vocal Grit, Warm Vintage, Airy Pop, Podcast Voice, Background Vocals.

## Commercial use

- **Using goldRack in your work**: yes, also for paid work (client mixes, records you sell, film, ads, podcasts).
  The licence covers the software, not the audio you make with it. No fee, no credit required.
- **Redistributing or selling the plugin itself, or a modified version**: the code in this repository is under the
  MIT licence, which allows it. The compiled plugin also contains JUCE, which has its own licence: whoever
  distributes it must follow either the AGPLv3 or the JUCE commercial licence. See [juce.com/get-juce](https://juce.com/get-juce).

## Building from source

Requirements: CMake 3.22 or newer and a C++20 compiler. JUCE 8.0.10 is downloaded automatically.

- macOS: Xcode Command Line Tools (`xcode-select --install`) and CMake (`brew install cmake`).
- Windows: Visual Studio 2022 with "Desktop development with C++", and CMake.
- Linux (Ubuntu): `sudo apt install build-essential cmake git libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev libxext-dev libfreetype-dev libgl1-mesa-dev`

```bash
git clone https://github.com/Bagareal/Plugins-audio.git
cd Plugins-audio
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=ON -DPLUGINS=goldrack
cmake --build build --config Release --parallel 8
```

(`-DPLUGINS=goldrack` builds only goldRack; leave it out to build every plug-in of the repository.)

On macOS and Linux the plugins are copied to your user plug-in folders after building. On macOS, sign the Audio Unit
for your Mac and check it:

```bash
codesign --force --deep --sign - "$HOME/Library/Audio/Plug-Ins/Components/goldRack.component"
killall -9 AudioComponentRegistrar
auval -v aufx GdRk Bgrl
```

### Tests

```bash
ctest --test-dir build -C Release --output-on-failure -R goldRackTests
```

They check the module order encoding, transparency with default settings, EQ gains for every colour, the colour and
saturator harmonics, de-esser, de-ploser, compressor, gate and limiter levels, module order effects, presets,
state save/restore and the CPU use. With a file path as argument the program renders the plugin window to PNG files.

### Making a release

Every push to `main` is built and tested on macOS, Windows and Linux by GitHub Actions
(`.github/workflows/build.yml` in the repository root). To publish a new version, change `version` in
`plugins/goldrack/plugin.json` and push to `main`. When the builds pass, GitHub creates the release `goldrack-v<version>`
with the three installers on the [Releases page](https://github.com/Bagareal/Plugins-audio/releases), and refreshes the
"Installer for all plug-ins" release. Pushes that do not change the version are built and tested, without a new release.

## Licence

The code in this repository is released under the MIT licence (see `LICENSE`).
JUCE is used under its own licence; see [juce.com/get-juce](https://juce.com/get-juce).
