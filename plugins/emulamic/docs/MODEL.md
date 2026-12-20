# Model notes

## Sources
- Sony C-800G sell sheet (sensitivity, self-noise, max SPL, dynamic range).
- Sony C-800G service manual (schematic page 11, response and directivity curves page 4).

## Rated data used
Cardioid / omni: sensitivity -32 / -35 dB/Pa, self-noise below 18 / 21 dB SPL, max SPL 131 / 134 dB at 1% THD.
The omni figures differ from cardioid by exactly 3 dB, which is one electrical limit seen through two sensitivities.
The model uses that single limit.

## Read from the schematic (visual, by eye)
230 V rail, 100k plate load (about 1.4 mA, about 90 V at the plate), 1k cathode resistor bypassed by 330 uF,
500M grid leak, 1 uF coupling into the output transformer.

## Assumptions
- The 6AU6A is treated as a triode-connected stage (inferred, not confirmed).
- mu = 30 (not on the schematic).
- The output transformer is not modelled.
- The proximity effect is generic (+9 dB at most, corner 160 Hz), not measured.
- Curves were digitised from 0 degree plots; the omni curve above 3 kHz is the least reliable.

## Calibration
0 dBFS sine = 131 dB SPL RMS. The drive is solved by bisection so that a full-scale cardioid sine yields 1% THD
(harmonics 2 to 40). Omni drive is lowered by 3 dB.

## Other microphones (since 0.2.0)
- The extra microphones are not separate models. Each one is the C-800G cardioid response plus a measured difference
  (`Source/DSP/MicCurves.inc`, made by `tools/derive_mic_curves.py`, see MEASUREMENTS.md), normalised on 1 kHz. The omni
  pattern, the rated data and the dB SPL scale stay those of the C-800G, and omni is available only for it.
- Tube microphones share the C-800G tube stage (same load line, same calibration: 0 dBFS = 131 dB SPL = 1 % THD).
  Their real maximum levels and noise differ and are not modelled.
- Dynamic microphones skip the tube stage, the oversampling and the self-noise.
- Proximity: 9 dB at most with a corner at 160 Hz for the tube microphones (as before), 12 dB and 200 Hz for the dynamics.
  Both are assumptions.
