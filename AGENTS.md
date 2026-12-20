# Project instructions for continuation

Read `README.md`, `HANDOFF.md`, and `CONTINUATION_PROMPT.md` before changing firmware. The user's active priority is obtaining trustworthy MAX30102 heart-rate/SpO2 estimates, not adding unrelated features.

## Start work

1. Check Git status and read the current source. Preserve unrelated user edits.
2. Run `tools/test.ps1` and replay the existing captures before changing acceptance logic.
3. Inspect `diagnostics/README.md` and the raw captures. A successful synthetic test is not evidence of accurate human measurements.
4. Enumerate USB ports before hardware work. The last observed ESP32 port was COM13, but it can disappear or change.
5. The checkpoint has **Sensor_Diagnostic** flashed, not the full application. Runtime LED/ADC commands reset on reboot. Read the live configuration instead of assuming it.
6. The missing information is photos of the MAX30102 module front/back and finger placement, plus an independent reference measurement if available. Ask for needed physical information while continuing useful code/evidence analysis.

## Constraints

- Preserve the working SSD1306 OLED bus on SDA25/SCL26 and sensor bus on SDA21/SCL22; both are 100 kHz in the full application. Share GND.
- GPIO4 is the active-low button; GPIO5 controls the motor transistor. Keep the motor OFF during optical captures.
- Do not restore startup HR=75, SpO2=98, the single-sample oxygen ratio formula, or stale numerical results. Unavailable metrics are `null` over BLE and shown as Measuring/off-wrist on the full application.
- Do not weaken signal checks solely to make a number appear. A stable display does not prove accuracy. Explain and test algorithm changes against raw evidence and a reference when available.
- Do not call the module defective merely because the captures were poor; placement, power/optics, configuration, algorithms, and hardware remain possible causes. Verify the exact breakout before changing its supply voltage.
- The full application uses 25 paired FIFO samples/s. The currently flashed diagnostic uses 100 raw pairs/s, averages four for the 25-Hz reference algorithm, and runs a separate 100-Hz beat detector. Keep these timing assumptions explicit.
- The original driver has only a four-entry software ring (three pending samples). The diagnostic bypasses it using direct hardware FIFO reads. Do not silently lose samples or mix discontinuous windows.
- The newest local-correlation-peak/prominence fix passed host tests and a full-source firmware compile, but has **not been flashed as part of the full band application** at this checkpoint. Rebuild from source; ignored local build artifacts may be stale.
- State exactly which sketch you compile or flash. `tools/build.ps1` builds by default and flashes only with `-Upload`. For authorized sensor debugging, proceed with appropriate reversible edits/builds/uploads; request actual USB/finger readiness when needed, not repeated generic permission.
- The motor is still an unresolved hardware issue. It did not move on direct power, and the user later reported about 3.3 V across it during a continuous test with no movement. This is not evidence of a working motor. The user subsequently deprioritized it.
- No GPS/contact delivery or AI model exists in this code. Do not restore text claiming contacts were alerted or GPS was sent.

## Verification and reporting

Keep raw traces and annotate configuration. Bound serial output; the first invalid capture has thousands of repeated error lines and must not be dumped into chat. Distinguish source/unit-test results, firmware compilation, flash verification, device initialization, a usable optical waveform, physical motor operation, and measurement accuracy. Preserve historical experiments and label them clearly rather than presenting them as working alternatives.
