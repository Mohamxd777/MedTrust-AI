# MediTrust smart band prototype

Firmware: `MediTrustBand/MediTrustBand.ino`. Board target: `esp32:esp32:esp32`, ESP32-D0WD-V3. Serial log: 115200 baud. The USB port observed during development was COM13; it may change.

## Wiring

| Component | SDA | SCL | Notes |
| --- | --- | --- | --- |
| SSD1306 128x64 OLED | GPIO25 | GPIO26 | Hardware controller 0, address 0x3C |
| MPU6050 | GPIO21 | GPIO22 | Hardware controller 1, address 0x68 |
| MAX30102 | GPIO21 | GPIO22 | Hardware controller 1, address 0x57 |

Both buses use 100 kHz and share GND. OLED VDD connects to 3V3. Follow the sensor breakout's power specification. The OLED's SCK marking means SCL here. Keep OLED data lines separate from the sensor data lines.

SOS button: GPIO4 to GND, using the firmware's internal pull-up. The button is debounced without blocking sample collection.

Vibration uses the provided 2N2222 driver circuit:

- GPIO5 (D5) -> 1 kOhm resistor -> transistor base (B).
- Emitter (E) -> GND; collector (C) -> motor negative (blue/black wire).
- Motor positive (red wire) -> the motor's rated supply (the supplied wiring uses 3V3).
- Flyback diode: stripe/cathode -> motor positive; unstriped anode -> collector/motor negative.
- Common GND with the ESP32. Check B/C/E against the exact transistor's datasheet; lead positions vary.

A bare GPIO does not power the motor. The motor and supply must be suitable for the transistor and available current. A regular balanced DC motor needs an eccentric weight to create vibration; GPIO pulses alone do not turn it into an ERM vibration motor. The supplied old table shows the OLED on 21/22; that part is superseded by the confirmed OLED wiring on 25/26.

## Startup checks

After power-on, the startup message appears for five seconds, followed by the monitoring screen. Open a serial terminal at 115200 baud to check:

```text
OLED bus: SDA=25 SCL=26, 100 kHz
Sensor bus: SDA=21 SCL=22, 100 kHz
OLED detected at 0x3C
MPU6050 ready on sensor bus
MAX30102 ready on sensor bus
MediTrust Smart Band Ready!
```

Do not proceed with functional testing if a sensor is reported missing. Power off before reseating wiring. Missing sensors are disabled at startup. Automatic reconnection/reinitialization and comprehensive runtime fault recovery are not implemented.

## Manual acceptance tests

Record the actual result of every test; firmware upload and startup checks do not prove these physical functions work.

| Test | Procedure | Expected result |
| --- | --- | --- |
| Display stability | Leave all components connected for five minutes; watch the display and serial output | Readable screen, no corrupted bands or unexpected restarts |
| Off-wrist | Leave the optical sensor uncovered | `Band Off-Wrist`; BLE `worn=false`, `hr=null`, `spo2=null` |
| Optical response | Place a finger gently on the optical sensor and keep still for 30-60 seconds | Initially shows `HR: Measuring...` and `O2: Measuring...`; a full 100-pair window takes about four seconds. Results appear only if the reference algorithm accepts the signal, and update after each 25 new pairs. Poor signals remain Measuring; this is not an accuracy validation |
| Contact reset | Remove your finger after BPM appears, then replace it | Off-wrist clears the previous reading immediately; recontact shows `Measuring...` and requires a new four-second sample window |
| Stale pulse | While contact remains detected, observe what happens if accepted beats stop | If samples stop for five seconds, both results clear. A sample gap over 250 ms, FIFO loss, clipping, or an invalid computed result also clears affected readings; BLE reports null rather than stale numbers |
| Motor driver | At 115200 baud, send `VIBTEST` plus newline while idle | GPIO5 drives high for approximately one second then low, without sending SOS; confirm physical vibration |
| Manual pending SOS | Hold the button for at least three seconds, then release | SOS pending screen, approximately 20-second cancellation window, motor alternating on/off every half-second |
| Local cancel | During pending SOS, release the original hold and press the button again | Return to monitoring, vibration stops, serial reports cancellation |
| Escalation | Start another manual SOS, release the button, and let the 20 seconds expire | `SOS ACTIVE` screen, vibration stops; BLE active event if connected |
| Reset active SOS | Press the button once after escalation | Return to monitoring |
| Remote cancel | While pending, write the exact UTF-8 text `CANCEL` to the SOS characteristic | Pending SOS is cancelled and `SOS_CANCELLED` is notified |
| BLE reconnect | Disconnect the BLE client, then scan and reconnect | Band advertises again and the screen reflects the connection |

## Bluetooth testing

Use a BLE GATT client on a phone. Connect to `MediTrust-Band-01`; this uses BLE GATT, not Bluetooth Classic serial pairing. Request an ATT MTU of 185 where the client supports it, then subscribe to notifications on both characteristics. The server supports MTU 185, but the client must negotiate it; a default small MTU can truncate longer messages.

| Item | UUID |
| --- | --- |
| Service | `4fafc201-1fb5-459e-8fcc-c5c9c331914b` |
| Vitals: read/notify | `beb5483e-36e1-4688-b7f5-ea07361b26a8` |
| SOS: read/write/notify | `1c95d5e3-d8f7-413a-bf3d-7a2e5d7be87e` |

Vitals are notified approximately once per second, for example:

```json
{"hr":null,"spo2":null,"worn":false,"state":"0"}
```

Heart rate and SpO2 are independently `null` when unavailable, acquiring, invalid, or stale. Clients must accept JSON null rather than interpreting it as zero. Unknown measurements do not trigger their corresponding low-vital rule.

The MAX30102 is configured for RED+IR, sample rate 100 with FIFO averaging 4, giving 25 paired samples per second. The installed Maxim reference algorithm uses a 100-pair, four-second window, refreshed every 25 new pairs. LED power is 60 and ADC range is 8192 to leave more headroom than the nearly full-scale signal observed at range 4096. The previous hardcoded oxygen initialization and simple single-sample red/IR ratio formula have been removed. The prior wall-clock beat tracker has been superseded by fixed-rate FIFO window processing. The reference flags are additionally gated by signal checks: linear-baseline removal, pulse autocorrelation of at least 0.65 at the candidate period, and red/IR correlation of at least 0.75. These are engineering heuristics, not clinically validated thresholds. Values still require validation against an independent reference device.

Sampling is serviced before and after OLED updates. The installed driver only retains three pending software samples; overruns are rejected rather than silently distorting sample timing. Gaps or lost contact restart acquisition. Five seconds without samples clears the contact state. Motion-sensor polling is limited to 50 Hz and blocking button delays have been removed.

State strings are `"0"` for idle, `"1"` for pending, and `"2"` for active. Subscribing to notifications is necessary; a BLE connection alone does not subscribe.

Expected manual SOS event sequence:

```text
SOS_PENDING:MANUAL_BUTTON
SOS_ACTIVE:MANUAL_BUTTON
```

If cancelled during the pending window, expect `SOS_CANCELLED` instead of the active event. A press that resets an already active SOS returns to idle through the same cancellation routine and generates `SOS_CANCELLED` if a phone is connected. Release after any press; holding the cancellation press does not immediately retrigger SOS.

## Limits and unfinished end-to-end features

This is a prototype, not a validated medical or emergency device. Heart rate can be affected by poor contact, motion, initialization, and stale samples. The displayed oxygen value is calculated from paired sample windows with the library reference algorithm; it is not a clinically validated SpO2 measurement. Algorithm validity flags are not an accuracy certificate. A BLE link or notification is not confirmation that another person was alerted. There is no authentication/bonding policy for the writable cancellation characteristic, no acknowledgement/retry queue for SOS events, and no delivery when no phone is connected.

Fall detection uses a fixed sequence of acceleration thresholds and a later orientation check. Low-vital alerts use unvalidated measurement estimates and timers. These automatic features still require controlled simulated-input tests and validation. Do not test by deliberately falling or trying to change your own oxygen level or pulse. A manually triggered SOS verifies the alert workflow, not the fall or vital-sign detection algorithms.

GPS, contact messaging, notification delivery acknowledgements, and any AI model are not implemented here. Completing an end-to-end phone-alert system requires a companion application, platform/background behavior testing, and a defined delivery mechanism. The OLED now reports SOS state and BLE connection status without claiming GPS or contact delivery.

## Development files

`OLED_Diagnostic/OLED_Diagnostic.ino` is the display-only diagnostic on GPIO25/26. Uploading it replaces the band firmware and pauses monitoring and BLE. `OLED_SH1106_Test` was an unsuccessful alternate-controller experiment; the confirmed working display uses the SSD1306 configuration. `build` holds the full firmware output; `build-oled` holds the display diagnostic output.

## Optical diagnostics and verification

Serial logs every two seconds include `[OPT] sps=... IR=... RED=... contact=... samples=... HR=... valid=... O2=... valid=... q=... r=... dropped=...`. Here `q` is pulse periodicity and `r` is detrended red/IR correlation.

- After startup, `sps` should settle near 25 with `dropped=0`.
- `contact=0` means IR is below the existing contact threshold or samples have timed out. Finger placement/power/optical coupling may need investigation.
- `contact=1` with invalid results means contact is detected but the sample window has not completed or the waveform was rejected. Keep the finger gently and consistently positioned; a numerical result is not forced.
- Increasing `dropped` means scheduling or bus delays are breaking sampling continuity; such windows are discarded.
- `VIBTEST` plus newline commands one second of motor drive while idle. Confirm actual movement/vibration; serial acknowledgement alone cannot prove the transistor or motor works.

`tests/optical_vitals_test.cpp` tests window size/refresh, synchronized channels, independent validity, stale data, contact loss, sample gaps, clipping, timer rollover, and vibration pulse timing. `tests/reference_optical_algorithm_test.cpp` exercises the installed reference algorithm with generated 72-BPM and 60-BPM waveforms and a flat signal. The generated-waveform tests also reject linear drift and correlated random noise. These verify software behavior and data flow, not human measurement accuracy. `tests/heart_rate_reading_test.cpp` covers the superseded interval tracker and is retained as historical development material.

Reference implementation: https://github.com/sparkfun/SparkFun_MAX3010x_Sensor_Library/tree/master/examples/Example8_SPO2

## Hardware verification status

The first FIFO-based live run reached approximately 24-25 samples/second with no reported FIFO loss, and initialized all three I2C devices. Raw optical values were near the top of the ADC range, and reference-only estimates were unstable; this motivated the revised ADC range and added signal-quality gating. Do not treat that first run as accuracy validation. The user reported no physical vibration during the one-second GPIO5 test. Its serial command completed, but motor supply, transistor lead identification, diode orientation, and physical wiring still need verification.

The user subsequently confirmed a 3 V/3.3 V vibration motor and reported no vibration when connected directly to 3V3/GND with the transistor bypassed. GPIO software cannot resolve this motor-only failure. Measure voltage across the connected motor under load; investigate the motor/leads if the rated voltage is present, or the supply/connections if it collapses. Confirm the exact motor type/part before substituting a different drive scheme.

After the quality-gated revision was uploaded, a live log showed approximately 24-25 pairs/second, zero reported dropped samples, and correct clearing of both results when the sensor was uncovered (IR fell from about 117000 to about 2000). This verifies acquisition and contact clearing; a successful valid-pulse capture and measurement accuracy still require separate confirmation.

## Continuous motor voltage diagnostic

`Motor_Voltage_Test/Motor_Voltage_Test.ino` is a motor-only sketch: GPIO5 is continuously HIGH for 30 seconds, then LOW for 30 seconds, repeating. It uses no PWM. The OLED on GPIO25/26 shows ON/OFF and time remaining. Press the GPIO4 button to latch the output OFF until reset. Uploading this diagnostic pauses the main band firmware (no sensor measurements, BLE, or SOS); the full sketch is preserved separately. Measure voltage across the motor and collector-to-GND only during MOTOR ON to avoid multimeter averaging of SOS pulses.

## Sensor-only investigation

`Sensor_Diagnostic/Sensor_Diagnostic.ino` reads six-byte red/IR pairs directly from the hardware FIFO at 100 Hz. It also averages each four pairs for the 25-Hz reference SpO2 window and logs the independent beat detector. GPIO5 remains LOW; the OLED is initialized once and not refreshed during capture. Commands `LED30`, `LED60`, `ADC4096`, and `ADC8192` allow bounded configuration tests without reflashing. This diagnostic is currently loaded instead of the full band application.

`tools/capture_sensor.py` records bounded traces. Two live finger captures under `diagnostics/` measured approximately 99.75-99.77 samples/second with no I2C transfer errors. The initial diagnostic's overflow recovery loop was corrected before these captures. Neither capture supplied consistently reliable results: both reference algorithms varied substantially. No accuracy claim or hardware-failure diagnosis follows from this alone.

Offline replay exposed a short-lag correlation error in the initial quality check: curved baseline drift could be highly self-correlated without a true repeating pulse. `OpticalSignalQuality.h` now additionally requires a local correlation peak following a trough, with prominence at least 0.20. `tests/optical_signal_quality_test.cpp` tests this regression, real-period synthetic waveforms, and a synthetic high rate (not rejected merely because it is high). Replaying both captured traces with the revised check accepts no windows. This conservative result is not proof that no other algorithm could extract a pulse; the actual module, its power requirements, optical contact, and an independent reference measurement still need examination. The revised quality check is saved in source; the current device runs the sensor-only diagnostic, not this updated full-band build.
