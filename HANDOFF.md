# MediTrust AI continuation handoff

## Read this first

**The sensor is not fixed or accuracy-validated.** The current priority is the MAX30102, as requested by the user. The next useful physical information is a clear photo of the MAX30102 module front/back and a photo of finger placement. The supplied pictures show the OLED and an old wiring table, not the actual MAX30102 module.

At this checkpoint, **Sensor_Diagnostic** is flashed. It leaves GPIO5 LOW and does not run BLE, SOS, fall detection, or the full UI. The full application and other diagnostics are preserved separately. Never infer the flashed program from the name of a build directory.

The workspace is `C:\Users\modya\Documents\ChatGPT\MedTrust AI`. The repository was initially empty/uncommitted; this handoff creates a local checkpoint on `codex/medtrust-handoff`. The checkpoint is now hosted in the private GitHub repository https://github.com/Mohamxd777/MedTrust-AI on branch `codex/medtrust-handoff`; remote `origin` was added after the original local handoff. Existing Word reports are retained on disk and ignored by this code repository.

## Hardware and working configuration

| Item | Details |
| --- | --- |
| ESP32 | ESP32-D0WD-V3, rev 3.1; board FQBN `esp32:esp32:esp32` |
| USB | CP210x VID 10C4 / PID EA60; last port COM13. It repeatedly disappeared when disconnected; enumerate afresh. COM6/COM7 were Bluetooth serial ports, not the ESP32 USB port. |
| OLED | 128x64 SSD1306-compatible, marking MN096-12864-4G, I2C address 0x3C |
| OLED bus | Hardware controller 0, SDA25/SCL26, 100 kHz; VDD 3V3, GND common |
| Sensor bus | Hardware controller 1, SDA21/SCL22, 100 kHz |
| MAX30102 | Address 0x57; breakout power was wired to 3V3, but its exact board design/power requirements have not been identified from photos |
| MPU6050 | Address 0x68; initialized successfully on sensor bus |
| Button | GPIO4 to GND, INPUT_PULLUP, active LOW |
| Motor | GPIO5 -> 1 kOhm -> 2N2222 base; emitter GND, collector motor negative, motor positive 3V3. Diode stripe/cathode to motor positive, anode to collector. Exact transistor lead arrangement is not verified. |

The OLED initially showed corrupted blue lines on 21/22 and intermittently was absent from I2C scans. The alternate SH1106 trial went blank. The user explicitly confirmed readable text after rewiring the SSD1306 OLED to 25/26. Full-firmware startup then confirmed OLED 0x3C plus both sensors on 21/22. Do not conclude that GPIO21/22 are damaged: the sensors work on them, and the physical root cause of the earlier OLED failure was never established.

## What was accomplished

1. Read the original user sketch and identified a prototype band with optical vitals, MPU6050 fall heuristic, OLED, button, vibration, and BLE. No AI model, GPS, or phone contact messaging exists.
2. Located Arduino CLI 1.2.0 bundled with Arduino IDE, ESP32 core 3.3.3, and the connected CP210x ESP32. Installed the missing SparkFun MAX3010x library 1.1.2; installed SH110X only for the unsuccessful display-controller trial.
3. Resolved the original compilation error by declaring `cancelSOS()` before its callback. Uploaded and verified multiple sketches; ROM/serial startup reached `MediTrust Smart Band Ready!`.
4. Added the startup greeting `MediTrust AI / Your safety matters` for five seconds in the full application.
5. Established the working OLED bus on 25/26 and independent sensor bus on 21/22, both 100 kHz. Avoided the original OLED/default sensor switch to 400 kHz.
6. Removed the hardcoded HR=75 startup display and later removed SpO2=98 plus the simplified instantaneous red/IR formula. Unknown values remain unavailable/Measuring, and BLE sends JSON null rather than fictitious or stale numbers.
7. Added acquisition, contact-loss and stale-result handling, first as a four-beat-interval tracker and later as synchronized optical windows. The old `HeartRateReading.h` and its test are historical, not the current pipeline.
8. Added full-application paired FIFO windows: RED+IR only, sample rate 100 with four-sample averaging = 25 FIFO pairs/s; 100-pair/four-second reference window, recomputed every 25 new pairs. The full application still uses the installed library's small software FIFO and rejects batches of four or more instead of accepting broken timing.
9. Added signal checks, then corrected a real flaw in them: high short-lag self-correlation can be slow drift, so the latest source also requires a local correlation peak after a trough (prominence >=0.20). Other heuristic thresholds are periodicity >=0.65 and red/IR correlation >=0.75. These are not clinically validated criteria.
10. Prevented unavailable HR/SpO2 from directly triggering low-vital checks. Removed the false OLED claims `GPS SENT`/`Contacts Alerted`; the screen only reports SOS and BLE connection state.
11. Removed blocking 500-ms button debounce pauses and limited MPU polling to about 50 Hz. Fixed an unsigned timer-underflow bug: using a loop timestamp older than a newly set SOS start time could immediately skip the cancellation/vibration window.
12. Added `VIBTEST` (one second, idle only) and a standalone 30-second ON/30-second OFF motor test, with GPIO4 latched stop. Verified digital GPIO5 HIGH readback, but the user felt no motor vibration.
13. Built a sensor-only diagnostic that drains paired six-byte samples directly from the hardware FIFO. Its first overflow-recovery version mistakenly reset in a loop; this diagnostic bug was corrected. Do not mistake the invalid first capture for evidence the sensor is defective.
14. Captured two raw finger datasets with the corrected diagnostic at approximately 100 Hz, no transfer errors, and no sample-index discontinuities. Analyzed waveforms and replayed them through the reference algorithm/quality checks. Reliable physiological accuracy has not been demonstrated.
15. Organized the repository, pinned observed dependencies, added reproducible build/test/capture/plot commands, and preserved the original sketch and historical notes.

## Source, device, and timing: do not mix them up

### Full application: `MediTrustBand/`

- Uses MAX30102 sample rate 100 / average 4 = **25 FIFO pairs/s**.
- LED power 60; ADC range 8192; RED+IR mode; pulse width 411.
- Reference HR/SpO2 windows have 100 pairs = four seconds, shift 25 pairs each calculation.
- A contact check uses IR >50000. Missing/clipped channels, broken continuity, and unavailable results clear numerical readings. A sample gap over 250 ms restarts the window; five seconds without samples resets contact/results.
- Latest quality-source fix requires a real local periodicity peak, not only high correlation. Before this fix, offline replay of the first capture incorrectly accepted a few fast-rate windows. The fix rejects those windows and is unit-tested.
- The latest prominence patch was made after the last full-application upload. The handoff verification rebuilds source only; it does **not** flash it. Check `diagnostics/build_verification.txt` for compilation status. Ignored older build outputs are not authoritative.
- `VIBTEST` briefly drives GPIO5 only while idle. Normal SOS pending pulses are 0.5 seconds ON/0.5 seconds OFF; this can make a multimeter average the voltage.

### Currently flashed: `Sensor_Diagnostic/`

- MAX30102 physical sample rate 400 / average 4 = **100 raw red/IR pairs/s**.
- Directly reads hardware FIFO register 0x07 in six-byte pairs; no four-entry library software ring.
- Runs `checkForBeat()` on every raw 100-Hz IR sample; interval timing is derived from sample count.
- Averages each four raw pairs to 25 Hz before calling the 100-pair reference HR/SpO2 routine. Do not feed 100-Hz data directly to its hardcoded 25-Hz algorithm.
- Default on reboot: LED60, ADC8192. Last runtime commands during the second capture were `LED30` then `ADC4096`. Current settings cannot be assumed if the board has rebooted.
- Commands: `LED30`, `LED60`, `ADC4096`, `ADC8192`, newline terminated. Changes clear/restart acquisition.
- Logs `SAMPLE,index,millis,red,ir`, `RESULT,index,hr,hr_valid,spo2,spo2_valid`, `BEAT,index,bpm`, and `STATUS` pointer/counter lines.
- The OLED is initialized once with diagnostic instructions; motor stays OFF. No full-band monitoring or SOS/BLE is running.

## Evidence and what it does NOT establish

Read `diagnostics/README.md` before opening logs.

- `sensor_finger_100hz.txt`: 30 seconds, 2,993 samples, ~99.77 samples/s, first finger, LED60/ADC8192. Beat intervals and reference values varied substantially. The recorded waveform was dominated by slow baseline movement and weak/irregular pulse-band content.
- `sensor_second_finger_gain_test.txt`: 20 seconds, 1,993 samples, ~99.75 samples/s, a different finger with full-window/light contact, LED30/ADC4096. More energy near a plausible repeating frequency, but detectors still disagreed. This is not a verified pulse or accurate oxygen reading.
- With latest source, offline replay accepts **0/26** windows in the first capture and **0/16** in the second. Do not make zero accepted windows a permanent target; improve acquisition/processing using evidence and a known reference. Do not simply lower thresholds to make a number appear.
- Reference algorithm validity flags alone previously accepted nonsensical/inconsistent outputs. Passing them, seeing high IR, getting a smooth display, or successfully running synthetic tests does not prove physiological accuracy.
- No controlled comparison against an independently validated heart-rate/oximetry device was performed. Skin contact, pressure/placement, ambient light/optics, supply quality, module design/quality, and processing remain open possibilities.

## Motor status (deprioritized, not solved)

The user said it is a 3 V/3.3 V vibration/offset-weight motor. A one-second GPIO5 test logged HIGH/LOW but produced no felt vibration. They also reported no vibration on direct 3V3/GND with the transistor bypassed. A later 1.2-V reading was across the motor during an uncertain pulse phase. The dedicated continuous test then produced a reported 3.3 V across it with no motion.

For an actual offset-weight DC motor, correct voltage across its connected leads with no movement points toward the motor/leads/type or supply-under-load issue, not another PWM setting. This is not a confirmed component-failure diagnosis. Exact motor photo/part and transistor wiring are not available. Do not claim it was fixed. Do not reactivate it during sensor captures. The user subsequently said only the sensor remains, so keep sensor work primary.

## Immediate next actions

1. Read current source and test report; check Git status. Run `tools/test.ps1`; replay/inspect both captures without flashing anything first.
2. Obtain a front/back photo of the MAX30102 breakout and a photo of actual finger placement. The prior generic wiring table does not identify voltage regulators, jumpers, optical shielding, or the real module's required supply. Keep the current supply until its board requirements are verified.
3. Re-enumerate USB before access; close other serial monitors. Ask for actual finger readiness before a bounded capture and release the user after it.
4. Capture raw data with motor off and explicit configuration. Use sample timing, amplitude/clipping, red/IR agreement, pulse shape, and a reference if available to separate acquisition from algorithm failure. Preserve raw evidence.
5. Consider improving the full application's FIFO handling using the successfully tested direct-reader approach, but do not confuse the diagnostic's 100 Hz with the application's 25 Hz. Changes need host tests, firmware compilation, and live verification. Do not invent a physiological number or tune to an expected personal rate.
6. Only after obtaining defensible optical behavior, integrate the validated approach in the full application, rebuild from source, upload, verify both buses, then test OLED/SOS/BLE regressions. Accuracy claims require independent validation beyond this handoff.

## Remaining project limitations

No AI model, GPS capture, companion phone application, contact messages, delivery acknowledgement/retry queue, BLE authentication policy, or clinical validation exists. The fall heuristic captures its orientation baseline at the freefall stage and only samples the final quiet/orientation condition; continuous post-fall stillness and real-world performance are not established. BLE callbacks and the main loop also share state without a queued-command architecture; this was not hardened during sensor debugging. Fall detection and automatic vital alerts are heuristics and have not had controlled simulated-input/clinical validation. Do not test by deliberate falls or by trying to alter a person's oxygen/pulse. A normal button SOS test does not validate automatic fall/vital detection or real-world emergency delivery.

## Reproduction

See `README.md` for exact installed dependency versions, build/upload commands, test/capture scripts, and BLE protocol. The first full build can be slow on this laptop; normal verification does not require installing newer library/core versions. Last high-speed (921600) flashing attempt lost the chip mid-transfer; subsequent uploads at 115200 passed. Always check final flash verification and boot logs before declaring an upload successful.
