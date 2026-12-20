# Comparison with real recordings

Material: the unprocessed solo clips of the Sweetwater Virtual Mic Shootout (vintage Sony C800G, Neumann U67 and AKG C12),
one female and one male voice, 24 bit, 44.1 kHz, same studio, preamp (Millennia HV-3R) and converters. Levels are normalised
on the peak by the authors, so only spectral shape can be compared, not sensitivity.

## What the data allow
- The three vintage microphones are three separate performances, not one take (local correlation below 0.55, drifting lags).
  A sample-accurate transfer function is therefore not possible. The comparison uses the long-term average spectrum of the
  active frames (50 to 75 s per file), in third octaves, normalised on 400 Hz to 2.5 kHz.
- Singer, song, room and chain are the same, so differences between mics dominate. Take-to-take variation is about +-1 dB
  in the mids and larger at the extremes.

## Result: C800G minus the average of U67 and C12 (dB)
| Hz | female | male | mean |
| --- | --- | --- | --- |
| 250 to 5000 | within +-1.4 | within +-1.4 | within +-1.2 |
| 6300 | 1.3 | -0.2 | 0.5 |
| 8000 | 2.4 | 1.2 | 1.8 |
| 10000 | 4.4 | 4.7 | 4.5 |
| 12500 | 4.4 | 3.5 | 3.9 |
| 16000 | 2.3 | 1.7 | 2.0 |
| 20000 | 2.9 | 3.1 | 3.0 |

Below 100 Hz the two voices disagree (different distance, room and proximity), so no change was made there.

## What was changed
The service-manual curve was read by eye. The recordings agree with its shape (flat mids, lift from 8 kHz) but suggest the
top end is higher than digitised. The cardioid table above 8 kHz was raised by 0.7 to 1.5 dB. The U67 is only a slight boost
at 10 kHz and falls about 10 dB at 20 kHz according to a published test, so the absolute anchor is loose: treat this as an
estimate (+-1.5 dB) of one vintage unit, not as the definitive C-800G response.

Scripts: `tools/analysis` (`ltas.py` reproduces the table; edit the paths in `load.py`).
