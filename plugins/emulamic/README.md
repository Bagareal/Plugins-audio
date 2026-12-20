# Emulamic

A free vocal plugin that gives already-recorded voices the colour of a large-diaphragm tube condenser in the style
of the Sony C-800G: the on-axis frequency response, the proximity effect, a modelled 6AU6A tube stage and the
self-noise. A menu in the window switches to six more microphones (four tube condensers and two dynamics) with
generic names, voiced from recordings. It is not affiliated with Sony. Built with [JUCE](https://juce.com) in C++.
Formats: AU (Logic Pro, GarageBand), VST3 (Ableton Live, Cubase, Reaper, FL Studio, Bitwig...) and a standalone app.
Runs on macOS (Apple Silicon and Intel), Windows and Linux.

**Download: [Releases page](https://github.com/Bagareal/Plugins-audio/releases)** (the releases of this plug-in are called "Emulamic x.y.z"; to install several plug-ins at once use the release "Installer for all plug-ins")

![Emulamic](docs/screenshot.png)

Author: Erfonico

## What it models

| Part | How |
| --- | --- |
| Microphone menu | The C-800G model plus six more microphones, each voiced as a measured difference from it (see "Microphones") |
| Capsule voicing | On-axis response of the cardioid and omni patterns, digitised from the service manual curves and trimmed with a comparison of raw vocal recordings, as a minimum-phase or linear-phase FIR |
| Proximity | Low-frequency boost of a close source, cardioid only |
| Tube stage | Child's law triode with the 100k plate load line solved per sample, self-biased, soft grid conduction. Calibrated so that 0 dBFS (131 dB SPL) in cardioid gives 1 % THD, as rated |
| Omni | 3 dB less sensitive, 3 dB more headroom, 3 dB more noise, as in the data sheet |
| Self-noise | Optional, A-weighted 18 dB SPL (cardioid) or 21 dB SPL (omni) |

## Controls

| Control | What it does |
| --- | --- |
| **Microphone** (menu under the picture) | The microphone to emulate. Omni, the tube and the self-noise are greyed out where the microphone does not have them |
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
(Cmd/Ctrl+Z, Cmd/Ctrl+Y). User presets are in `~/Library/Audio/Presets/Bagareal/Emulamic` (macOS) or
`Documents/Bagareal/Emulamic/Presets` (Windows, Linux).

## Microphones

The menu under the picture of the microphone has these entries. The names are generic on purpose.

| Entry | Type | Character compared with the C-800G |
| --- | --- | --- |
| **C-800 G Tube** | tube condenser | The reference model: service-manual curves, tube stage, rated data. Cardioid and omni |
| **Smooth Tube** | tube condenser | Same mids, softer top: -3 to -4.5 dB from 8 to 12.5 kHz |
| **Round Tube** | tube condenser | A little more body at 250 to 630 Hz (up to +0.7 dB), top about -3 dB from 10 kHz |
| **Air Tube** | tube condenser | Closest to the C-800G: about +1 dB at 5 to 6 kHz and the very top kept, a small dip at 10 kHz |
| **Dark Tube** | tube condenser | Less body (-1 to -2 dB at 160 to 250 Hz) and less presence (-1.6 to -2 dB at 4 to 6 kHz), top about -3.5 to -4.3 dB from 8 to 12.5 kHz |
| **Punch Dynamic** | dynamic | Low cut (-3 dB at 100 Hz), presence about +1.7 dB at 4 to 5 kHz, top rolled off from 8 kHz |
| **Broadcast Dynamic** | dynamic | Stronger low cut (-6 dB at 100 Hz, second order around 125 Hz), top about -4 to -5 dB above 10 kHz |

Only the C-800G has the omni pattern. The dynamic microphones have no tube stage and no self-noise: **Tube**,
**Self-noise** and **Oversampling** are greyed out and they report no oversampling latency. **Proximity** adapts to
the microphone (the dynamics boost more, and a little higher). Presets and sessions saved before the menu existed open
on the C-800G.

## CPU and latency

Measured on one core, one stereo instance, 48 kHz, 512-sample blocks:

| Mode | 1x | 2x (default) | 4x | 8x |
| --- | --- | --- | --- | --- |
| Low latency | 1.0 % | 1.1 % | 1.3 % | 1.8 % |
| Linear phase | 0.5 % | 1.0 % | 1.7 % | 2.8 % |

The latency is reported to the DAW and compensated. Linear phase and oversampling add delay (shown in the window).

## Honest limits

The extra microphones are third-octave differences measured on mp3 clips (320 kbps, so nothing is measured above
16 kHz) of one female and one male singer, from separate takes: expect about +-1.5 dB. The two dynamic microphones
each have one singer only, and the lows of the clips are not reliable (voice, room, distance), so the low cut of the
dynamics is a fitted second-order high-pass and the tube microphones are left as the C-800G below 100 Hz.
The tube stage, the rated levels and the dB SPL meter are those of the C-800G for every tube microphone; a dynamic
microphone has none of them. Proximity of the other microphones is a generic model, not a measurement.

No real C-800G was measured. The model comes from the published specs, the schematic and the digitised curves.
The tube mu (30) is an assumption, the output transformer is not modelled, and the omni response above 3 kHz is the
least certain part. See [docs/MODEL.md](docs/MODEL.md) and [docs/MEASUREMENTS.md](docs/MEASUREMENTS.md).
If you have measurements, update `Source/DSP/Reference.cpp`.

## How to install

Download the file for your system from the **[Releases page](https://github.com/Bagareal/Plugins-audio/releases)**
(open the newest release called "Emulamic x.y.z", then the "Assets" list):

| System | File |
| --- | --- |
| macOS 11 or newer, Apple Silicon and Intel | `Emulamic-<version>-macos.pkg` |
| Windows 10/11, 64-bit | `Emulamic-<version>-windows-setup.exe` |
| Linux x64 | `Emulamic-<version>-linux-x64.tar.gz` |

The installers are not signed: see the security warnings section of the [main README](../../README.md).
Command to start the standalone app on Linux: `emulamic`.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=ON -DPLUGINS="emulamic"
cmake --build build
ctest --test-dir build --output-on-failure
```

## Licence

MIT, see [LICENSE](LICENSE).
