# Tony C-800 G

A free vocal plugin that gives already-recorded voices the colour of a large-diaphragm tube condenser in the style
of the Sony C-800G: the on-axis frequency response, the proximity effect, a modelled 6AU6A tube stage and the
self-noise. It is not affiliated with Sony. Built with [JUCE](https://juce.com) in C++.
Formats: AU (Logic Pro, GarageBand), VST3 (Ableton Live, Cubase, Reaper, FL Studio, Bitwig...) and a standalone app.
Runs on macOS (Apple Silicon and Intel), Windows and Linux.

**Download: [Releases page](https://github.com/Bagareal/Plugins-audio/releases)** (the releases of this plug-in are called "Tony C-800 G x.y.z"; to install several plug-ins at once use the release "Installer for all plug-ins")

![Tony C-800 G](docs/screenshot.png)

Author: Erfonico

## What it models

| Part | How |
| --- | --- |
| Capsule voicing | On-axis response of the cardioid and omni patterns, digitised from the service manual curves and trimmed with a comparison of raw vocal recordings, as a minimum-phase or linear-phase FIR |
| Proximity | Low-frequency boost of a close source, cardioid only |
| Tube stage | Child's law triode with the 100k plate load line solved per sample, self-biased, soft grid conduction. Calibrated so that 0 dBFS (131 dB SPL) in cardioid gives 1 % THD, as rated |
| Omni | 3 dB less sensitive, 3 dB more headroom, 3 dB more noise, as in the data sheet |
| Self-noise | Optional, A-weighted 18 dB SPL (cardioid) or 21 dB SPL (omni) |

## Controls

| Control | What it does |
| --- | --- |
| **Input** | Level into the microphone model (dB SPL scale). Higher levels push the tube |
| **Voicing** | How much of the capsule response is applied (0 % = flat, 100 % = full) |
| **Proximity** | Close-source low-frequency boost (cardioid only) |
| **Tube** | Tube emission: 100 % is the nominal tube, lower is a worn one |
| **Output** | Output level |
| **Mix** | Dry and processed signal, latency compensated |
| **Pattern** | Cardioid or Omni |
| **Phase mode** | Low latency (minimum phase) or Linear phase (adds delay, keeps the phase intact) |
| **Oversampling** | 1x, 2x, 4x, 8x for the tube stage |
| **Self-noise**, **Polarity** | Adds the rated noise; inverts the polarity |

The displays show the capsule response and the polar pattern, a mic-level meter in dB SPL, the tube drive,
the output level and the latency. Seven factory presets, user presets, A/B, undo and redo
(Cmd/Ctrl+Z, Cmd/Ctrl+Y). User presets are in `~/Library/Audio/Presets/Bagareal/Tony C-800 G` (macOS) or
`Documents/Bagareal/Tony C-800 G/Presets` (Windows, Linux).

## CPU and latency

Measured on one core, one stereo instance, 48 kHz, 512-sample blocks:

| Mode | 1x | 2x (default) | 4x | 8x |
| --- | --- | --- | --- | --- |
| Low latency | 1.0 % | 1.1 % | 1.3 % | 1.8 % |
| Linear phase | 0.5 % | 1.0 % | 1.7 % | 2.8 % |

The latency is reported to the DAW and compensated. Linear phase and oversampling add delay (shown in the window).

## Honest limits

No real C-800G was measured. The model comes from the published specs, the schematic and the digitised curves.
The tube mu (30) is an assumption, the output transformer is not modelled, and the omni response above 3 kHz is the
least certain part. See [docs/MODEL.md](docs/MODEL.md) and [docs/MEASUREMENTS.md](docs/MEASUREMENTS.md).
If you have measurements, update `Source/DSP/Reference.cpp`.

## How to install

Download the file for your system from the **[Releases page](https://github.com/Bagareal/Plugins-audio/releases)**
(open the newest release called "Tony C-800 G x.y.z", then the "Assets" list):

| System | File |
| --- | --- |
| macOS 11 or newer, Apple Silicon and Intel | `TonyC800G-<version>-macos.pkg` |
| Windows 10/11, 64-bit | `TonyC800G-<version>-windows-setup.exe` |
| Linux x64 | `TonyC800G-<version>-linux-x64.tar.gz` |

The installers are not signed: see the security warnings section of the [main README](../../README.md).
Command to start the standalone app on Linux: `tony-c800g`.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=ON -DPLUGINS="tonyc800g"
cmake --build build
ctest --test-dir build --output-on-failure
```

## Licence

MIT, see [LICENSE](LICENSE).
