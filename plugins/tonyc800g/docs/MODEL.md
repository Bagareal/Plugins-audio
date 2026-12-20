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
