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

## The other microphones (0.2.0)
Material: the unprocessed solo clips (mp3, 320 kbps, 44.1 kHz) of the same shoot-out for four more tube condensers and two
dynamic microphones, with the C-800G clip of the same singer as the anchor (clips 05 and 43). Same method as above: long-term
average spectrum of the active frames in third octaves, normalised on 400 Hz to 2.5 kHz, then (microphone minus C-800G).
Clips of the same microphone from other brands (hardware models) are not used.

- The four tube microphones have both singers, the average of the two is used. Each dynamic microphone has one singer only.
- Light smoothing over neighbouring third octaves (1-2-1). Measured from 100 Hz to 16 kHz. Above 16 kHz the last value is
  held, because the mp3 clips say nothing there.
- Below 100 Hz the two singers disagree (distance, room, proximity). Tube microphones: no change below 100 Hz, halfway
  at 80 Hz. Dynamics: a second-order high-pass fitted (robust fit) to 50 to 200 Hz and joined to the measured curve at 100 Hz.
- Result in dB (differences from the C-800G, after smoothing, as stored):

| Hz | Smooth | Round | Air | Dark | Punch | Broadcast |
| --- | --- | --- | --- | --- | --- | --- |
| 50 | 0.0 | 0.0 | 0.0 | 0.0 | -9.4 | -16.6 |
| 100 | -1.7 | -1.3 | 0.8 | -0.1 | -2.9 | -5.9 |
| 250 | -0.1 | 0.7 | 0.1 | -1.1 | -0.6 | 0.2 |
| 1000 | -0.1 | -0.4 | -0.1 | 0.0 | 0.0 | 0.4 |
| 4000 | 0.3 | -0.3 | -0.1 | -1.6 | 1.6 | -0.5 |
| 8000 | -3.3 | -0.8 | -0.8 | -3.0 | -1.5 | -0.6 |
| 10000 | -4.5 | -2.7 | -1.7 | -4.3 | -4.1 | -3.9 |
| 16000 | -2.4 | -2.9 | 1.2 | -1.5 | -8.8 | -4.5 |

Run `python3 tools/derive_mic_curves.py "<folder with the clips>"` to reproduce the table and regenerate
`Source/DSP/MicCurves.inc`. The take-to-take variation is about +-1 dB in the mids and larger at the extremes, so these are
estimates (+-1.5 dB) of one unit of each microphone, not definitive responses.
