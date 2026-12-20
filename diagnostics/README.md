# Diagnostic evidence index

These are local bench-test recordings, not clinical measurements or ground truth. Capture names reflect the experiment, not a verified diagnosis. No hardware capture is required to inspect or replay the existing files.

## Usable raw captures

| File | Configuration and observations |
| --- | --- |
| `sensor_transport_check.txt` | Corrected direct-FIFO diagnostic; about four seconds, 399 samples, observed 99.75 samples/s. No transfer errors. Mostly uncovered/transitioning contact. |
| `sensor_finger_100hz.txt` | First finger, 30 seconds, LED=60, ADC=8192; 2,993 samples, about 99.77 samples/s, no reported transfer errors and no sample-index discontinuities. Red 95,242–96,404; IR 111,313–112,771. Independent beat intervals and reference estimates were inconsistent. |
| `sensor_second_finger_gain_test.txt` | Different finger and lighter/full-window contact; 20 seconds; commands LED30 then ADC4096. 1,993 samples, about 99.75 samples/s, no reported transfer errors and no sample-index discontinuities. Red 56,493–190,804; IR 83,503–222,055, including configuration/contact transients. Estimates remained inconsistent. |

The 100-Hz samples are averaged in groups of four before replay through the 25-Hz, 100-pair algorithm. The latest quality check accepts 0/26 complete replay windows in the first finger capture and 0/16 in the second. This is a conservative result from the current heuristic; it is **not** proof that a better algorithm could extract no pulse, that the device is defective, or that zero accepted windows is the intended final outcome.

The device's RESULT count can exceed replay-window count: recording can start after the device has already filled its rolling window, whereas offline replay starts with an empty window.

## Invalid/historical diagnostic records

- `sensor_raw_25hz.txt`: initial diagnostic error loop; no usable SAMPLE records. It contains thousands of repeated `FIFO overflow` messages. Do not use it as a physiological trace or dump the whole file into chat.
- `sensor_boot.txt`: initial diagnostic boot/configuration and the same error-loop evidence. Registers included family ID 0x15, revision 0x03, FIFO config 0x5F, mode 0x03, SpO2 config 0x47, LED registers 0x3C. This predates the corrected 100-Hz diagnostic and does not certify chip authenticity or calibration.
- The reset-loop bug was in the diagnostic's recovery logic; it repeatedly cleared rather than drained the FIFO. The corrected diagnostic produced the usable captures above with no reported overflow.

## Analysis and verification

- `sensor_finger_waveform.png` and `sensor_signal_detail.png`: plots from the investigation. The latter uses a 0.7–3.5-Hz inspection filter and explicitly is not a measurement algorithm. The old full-spectrum plot is normalized over the entire spectrum, so the pulse-band panel can look compressed by baseline energy.
- `*_analysis.png`: reproducible plots from `tools/analyze_capture.py`, normalized within the shown spectral band.
- `capture_manifest.json`: capture statistics and SHA-256 digests for identifying exact evidence files, not a security analysis.
- `software_test_results.txt`: latest host-test/replay results; synthetic pulses test software behavior, not human accuracy.

Example commands from the repository root:

```powershell
python .\tools\capture_sensor.py --seconds 30 --output .\diagnostics\new_capture.txt
python .\tools\analyze_capture.py .\diagnostics\sensor_finger_100hz.txt --sample-rate 100
pwsh -File .\tools\test.ps1
```

Ask the user to confirm finger placement before acquiring physiological data. Keep motor OFF during the capture. After a run, tell the user they can remove their finger. Record runtime LED/ADC changes with the capture; a board reset restores the diagnostic's default LED60/ADC8192 configuration.
