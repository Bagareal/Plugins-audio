# Air EQ

A 6-band parametric EQ plugin with dynamic EQ, Mid/Side processing, a spectrum analyzer and
high-frequency "air" saturation. Built with [JUCE](https://juce.com) in C++.
Formats: AU (Logic Pro), VST3 and a standalone app.

![Air EQ](docs/screenshot.png)

## Features

- 6 bands: Bell, Low Shelf, High Shelf, Low Cut, High Cut, Notch
- Cut slopes 12 / 24 / 36 / 48 dB/oct, Q controls the resonance
- Per-band placement: Stereo, Mid or Side
- Dynamic EQ on bell and shelf bands: threshold, range (cut or boost), attack, release.
  The green curve on the graph shows the gain the dynamic bands are applying right now
- Air saturation: isolates the highs above a chosen frequency (4th-order Linkwitz-Riley high pass),
  drives them through a waveshaper at 2x oversampling and adds only the generated harmonics back.
  Characters: Tape and Soft (odd harmonics), Tube (odd and even harmonics). Tone and Mix controls
- Spectrum analyzer, draggable nodes, output gain
- Latency: 49 samples at 48 kHz (oversampling filters), reported to the host so it is compensated

## Installation on macOS (Logic Pro)

There is no ready-made installer yet: the plugin is built from source. It takes about 15 minutes
the first time. All commands go in the Terminal (Applications > Utilities > Terminal).
Tested target: Apple Silicon Mac, macOS 11 or newer.

### 1. Install the tools (first time only)

**Apple Command Line Tools** (compiler and macOS SDK; the full Xcode app is not needed):

```bash
xcode-select --install
```

A window opens: click Install and wait. If it says the tools are already installed, go on.
Check with `xcode-select -p`: it must print a path such as `/Library/Developer/CommandLineTools`.

**Homebrew** (skip if `brew --version` already works):

```bash
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
echo 'eval "$(/opt/homebrew/bin/brew shellenv)"' >> ~/.zprofile
eval "$(/opt/homebrew/bin/brew shellenv)"
```

**CMake**:

```bash
brew install cmake
cmake --version
```

The version must be 3.22 or newer.

### 2. Download the code

```bash
mkdir -p ~/Developer
cd ~/Developer
git clone https://github.com/Bagareal/Air-EQ.git
cd ~/Developer/Air-EQ
```

### 3. Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DAIREQ_BUILD_TESTS=ON
cmake --build build --config Release -j 8
```

The first command downloads JUCE 8.0.10 from GitHub (internet needed). The second one compiles
for a few minutes. When it finishes, the plugin is copied automatically to:

- `~/Library/Audio/Plug-Ins/Components/Air EQ.component` (Audio Unit, used by Logic Pro)
- `~/Library/Audio/Plug-Ins/VST3/Air EQ.vst3`

For an Intel Mac or a universal binary, add `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` to the first command.

### 4. Run the tests (optional)

```bash
./build/AirEQTests_artefacts/Release/AirEQTests
```

The last line must be `ALL TESTS PASSED`. See [Tests](#tests) for what they check.

### 5. Sign and register the Audio Unit

Sign the plugin for this Mac only (no Apple developer account needed):

```bash
codesign --force --deep --sign - "$HOME/Library/Audio/Plug-Ins/Components/Air EQ.component"
```

Refresh the system list of Audio Units (`No matching processes` is fine):

```bash
killall -9 AudioComponentRegistrar
```

Validate it, the same check Logic Pro runs:

```bash
auval -v aufx AiEq Bgrl
```

The output must end with `AU VALIDATION SUCCEEDED.`

### 6. Load it in Logic Pro

1. Quit Logic Pro if it is open (Cmd+Q) and open it again.
2. Logic Pro > Settings > Plug-in Manager: find **Air EQ** under **Bagareal**. It must be marked as validated.
   If it says "failed", select it and click **Reset & Rescan Selection**.
3. On an audio track click an **Audio FX** slot > **Audio Units** > **Bagareal** > **Air EQ** > **Stereo**.

### Optional: standalone app

```bash
open "build/AirEQ_artefacts/Release/Standalone/Air EQ.app"
```

It uses the Mac's audio input and output (choose them in Options). Use headphones to avoid feedback.

### Updating

```bash
cd ~/Developer/Air-EQ
git pull
cmake --build build --config Release -j 8
codesign --force --deep --sign - "$HOME/Library/Audio/Plug-Ins/Components/Air EQ.component"
killall -9 AudioComponentRegistrar
```

Then restart Logic Pro: it keeps the version that was loaded when it started.

### Uninstalling

```bash
rm -rf "$HOME/Library/Audio/Plug-Ins/Components/Air EQ.component" "$HOME/Library/Audio/Plug-Ins/VST3/Air EQ.vst3"
killall -9 AudioComponentRegistrar
```

### Troubleshooting

| Problem | Fix |
| --- | --- |
| `cmake: command not found` | Run `eval "$(/opt/homebrew/bin/brew shellenv)"` and try again |
| Logic Pro does not list Air EQ | Repeat step 5, restart Logic Pro, then Reset & Rescan in the Plug-in Manager |
| `auval` reports FAILED | Open an issue with the last lines of the `auval` output |
| Build errors | Open an issue with the lines containing `error:` |

## Other platforms

- **Linux**: builds VST3 and Standalone (no AU). Install the JUCE dependencies
  (on Ubuntu: `sudo apt install build-essential cmake git libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libgl1-mesa-dev`),
  then run the two build commands from step 3. The VST3 is copied to `~/.vst3`.
- **Windows**: not tested yet. It should build as VST3 and Standalone with Visual Studio 2022 and CMake using the same two commands.

## Using the interface

| Action | Result |
| --- | --- |
| Drag a node | Frequency and gain |
| Mouse wheel on a node | Q |
| Double-click empty graph | Adds a bell band at that point |
| Double-click a node | Turns the band off |
| Click a row in the band list | Selects the band (the knobs below follow it) |
| Double-click a row | Turns the band on/off |
| Drag the orange dashed line | Air saturation frequency |
| Double-click a knob | Resets it to its default |
| Double-click a knob value | Type a value |

Dynamic EQ: select a bell or shelf band, turn on **Dynamic** and lower **Thresh** until the green
curve moves. A negative **Range** cuts when the signal goes above the threshold (de-essing, taming
resonances), a positive one boosts.

All parameters can be automated. Presets are saved with the host's preset menu.

## Tests

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DAIREQ_BUILD_TESTS=ON
cmake --build build --config Release --target AirEQTests
./build/AirEQTests_artefacts/Release/AirEQTests
```

They check filter gains, cut slopes, the dynamic band, Mid/Side placement, the saturator harmonics,
stability with extreme settings and state save/restore.

## Not implemented yet

Linear phase mode, A/B comparison, internal undo/redo, resizable window.

## Licence

The code in this repository is released under the MIT licence (see `LICENSE`).
JUCE is used under its own licence (free Starter tier); see [juce.com/get-juce](https://juce.com/get-juce).
