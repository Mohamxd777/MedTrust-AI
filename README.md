# MediTrust AI — ESP32 smart-band prototype

**Start here:** [Continuation prompt](CONTINUATION_PROMPT.md) · [Detailed handoff](HANDOFF.md) · [Agent instructions](AGENTS.md) · [Diagnostic evidence](diagnostics/README.md)

This repository preserves the firmware, diagnostics, tests, and evidence needed to continue the project. **MAX30102 measurements are still unresolved and not accuracy-validated.** The user’s current priority is the sensor.

## Current status

| Area | Verified status / remaining issue |
| --- | --- |
| ESP32 | ESP32-D0WD-V3 identified; multiple builds/uploads passed flash verification and startup |
| OLED | User confirmed readable text on **SDA25/SCL26**, SSD1306 128x64, address 0x3C |
| Separate buses | OLED controller 0 on 25/26; sensor controller 1 on 21/22; both 100 kHz in full firmware |
| Sensors | MPU6050 0x68 and MAX30102 0x57 initialized successfully |
| HR/SpO2 | Removed placeholders and stale values; both real finger captures still produced inconsistent estimates |
| Device now | **Sensor_Diagnostic is flashed**, not the full band application; motor OFF, no BLE/SOS |
| Latest source | Local-correlation-peak quality fix is saved, host-tested, and compile-verified; it has not been flashed as part of the full application. See [build verification](diagnostics/build_verification.txt) for source-only compilation status |
| Motor | User reported no movement even with about 3.3 V across it during a continuous test; unresolved physical issue, deprioritized |
| Phone alerts | BLE events exist; GPS, contact messaging, delivery confirmation, companion app, and AI model do not |

Do not equate a successful upload, high IR count, algorithm validity flag, synthetic test pass, or stable display with accurate human measurements. Read [HANDOFF.md](HANDOFF.md) before troubleshooting; it distinguishes source, flashed firmware, facts, and open questions.

## Repository layout

| Path | Purpose |
| --- | --- |
| `MediTrustBand/` | Full application and optical/heart-rate/vibration helper headers |
| `Sensor_Diagnostic/` | Currently flashed direct-hardware-FIFO raw signal diagnostic |
| `OLED_Diagnostic/` | Confirmed working SSD1306 text/border test on 25/26 |
| `Motor_Voltage_Test/` | Continuous 30-second ON / 30-second OFF GPIO5 test; GPIO4 stops until reset |
| `OLED_SH1106_Test/` | Historical unsuccessful alternate-driver trial; not the working display configuration |
| `archive/Original_MediTrustBand/` | Exact original user sketch, including its known compile/placeholder issues; historical, not the upload target |
| `tests/` | Host logic tests, installed-algorithm synthetic tests, capture replay, Arduino host stub |
| `tools/` | Build/upload, software tests, bounded serial capture, and plotting helpers |
| `diagnostics/` | Real captures, plots, manifests, and verification reports |
| `docs/DEVELOPMENT_HISTORY.md` | Previous append-only notes, retained as history; current README/handoff take precedence |
| `CONTINUATION_PROMPT.md`, `HANDOFF.md`, `AGENTS.md` | Instructions and factual context for the next session |

Generated builds, executables, virtual environments, and existing Word reports are ignored. Existing reports remain on disk. The checkpoint is hosted in the private GitHub repository [Mohamxd777/MedTrust-AI](https://github.com/Mohamxd777/MedTrust-AI). The continuation branch is `codex/medtrust-handoff`.

## Wiring

| Component | SDA | SCL | Power / notes |
| --- | --- | --- | --- |
| SSD1306 OLED | **GPIO25** | **GPIO26** | VDD 3V3, GND; its `SCK` label means SCL |
| MAX30102 module | GPIO21 | GPIO22 | Present wiring uses 3V3; identify the exact breakout before changing supply |
| MPU6050 | GPIO21 | GPIO22 | Present wiring uses 3V3/GND; address 0x68 |

All grounds are common. OLED and sensor data lines stay separate. Old wiring tables showing OLED on 21/22 are superseded. Earlier OLED trouble did not prove GPIO21/22 defective; both sensors operate there.

- Button: GPIO4 to GND, internal pull-up, active LOW.
- Motor: GPIO5 -> **1 kOhm** -> transistor base B; emitter E -> GND; collector C -> motor negative; motor positive -> rated supply (user reports 3–3.3 V).
- Flyback diode: striped cathode -> motor positive; anode -> collector/motor negative.
- Identify B/C/E from the exact transistor marking, not an assumed package orientation. A bare GPIO must not power the motor.

A future session needs photos of the actual MAX30102 breakout front/back and finger placement. These were requested but not yet supplied. A generic wiring table cannot identify regulators, optical layout, or the exact motor/transistor variant.

## Reproducible environment

These are the **installed versions used during this work**, not a recommendation to upgrade:

| Dependency | Version |
| --- | --- |
| Arduino CLI | 1.2.0 |
| ESP32 Arduino core | 3.3.3 |
| Board FQBN | `esp32:esp32:esp32` |
| SparkFun MAX3010x Pulse and Proximity Sensor Library | 1.1.2 |
| Adafruit SSD1306 | 2.5.15 |
| Adafruit GFX Library | 1.12.4 |
| Adafruit MPU6050 | 2.2.6 |
| Adafruit Unified Sensor | 1.1.15 |
| Adafruit BusIO | 1.17.4 |
| Adafruit SH110X | 2.1.15; legacy SH1106 experiment only |
| Python / pyserial | 3.13.0 / 3.5 |
| Optional plotting | numpy 2.3.1, matplotlib 3.10.3 |

Wire, SPI, and ESP32 BLE are supplied by the ESP32 core. External Arduino libraries are not vendored. The installed reference algorithm retains its upstream license in that library.

On this laptop:

```text
Arduino CLI: C:\Users\modya\AppData\Local\Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe
CLI config:  C:\Users\modya\.arduinoIDE\arduino-cli.yaml
Libraries:   C:\Users\modya\Documents\Arduino\libraries
Host C++:    C:\msys64\ucrt64\bin\g++.exe
```

`tools/build.ps1` locates CLI on PATH or in the Arduino IDE location and uses the existing IDE config if available. `tools/test.ps1` locates g++ on PATH or at the listed fallback. Pass explicit paths on another machine.

Python dependencies:

```powershell
python -m pip install -r .\requirements.txt
# Optional analysis/plots:
python -m pip install -r .\requirements-analysis.txt
```

Install Arduino dependencies on a new machine with Library Manager using the versions above, or CLI, for example:

```powershell
arduino-cli core install esp32:esp32@3.3.3 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli lib install 'SparkFun MAX3010x Pulse and Proximity Sensor Library@1.1.2'
arduino-cli lib install 'Adafruit SSD1306@2.5.15' 'Adafruit GFX Library@1.12.4' 'Adafruit MPU6050@2.2.6' 'Adafruit Unified Sensor@1.1.15' 'Adafruit BusIO@1.17.4'
```

## Build and upload

From the repository root in PowerShell:

```powershell
# Offline compile only; no hardware change:
pwsh -File .\tools\build.ps1 -Sketch MediTrustBand

# Identify ports; the CP210x port was COM13. COM6/7 were Bluetooth ports.
python -m serial.tools.list_ports -v

# Rebuild selected source, then upload at the reliable 115200 baud:
pwsh -File .\tools\build.ps1 -Sketch Sensor_Diagnostic -Upload -Port COM13

# Restore the full application only when appropriate:
pwsh -File .\tools\build.ps1 -Sketch MediTrustBand -Upload -Port COM13
```

Other `-Sketch` values: `OLED_Diagnostic`, `Motor_Voltage_Test`. Omitting `-Port` with `-Upload` auto-selects exactly one CP210x; otherwise the helper stops with a useful error. Close serial monitors before uploading. Uploading any diagnostic replaces the application on the board and pauses its functions.

The helper compiles into a separate `build/<Sketch>` directory and does not use an old binary from another sketch. Do not flash stale ignored build outputs: the newest quality fix was made after the prior full-application upload. Uploads at 921600 previously lost the chip mid-transfer; 115200 succeeded. If an upload fails partway, the board may have an incomplete image—retry a full verified upload before assuming it can boot.

## Software tests and evidence replay

```powershell
pwsh -File .\tools\test.ps1
```

The helper builds host executables into ignored `build/tests`, runs four assertion-based tests, and replays two captures. It saves [software_test_results.txt](diagnostics/software_test_results.txt). Upstream `spo2_algorithm.h` can emit harmless unused-static-array compiler warnings in the host test translation unit.

- Acquisition/contact/stale/rollover tests include the historical interval tracker.
- Current optical tests cover paired windows, update cadence, invalid flags, gaps, clipping, and independent unavailable metrics.
- Signal-quality tests distinguish a true local periodicity peak from curved baseline drift and do not simply ban high rates.
- Installed reference-algorithm tests use synthetic 72-BPM and 60-BPM waveforms and reject flat/drifting/noisy fixtures.
- Replay currently accepts no windows in either live capture. That is a reported result, not a test requirement to keep real measurements unavailable forever.

These tests verify software behavior. They do not establish human heart-rate or oxygen accuracy. Firmware compilation status is recorded separately in [build_verification.txt](diagnostics/build_verification.txt).

## Capture and inspect the actual sensor

The current diagnostic reads at **100 raw pairs/s**. Full application settings are **25 pairs/s**; see the next section.

```powershell
# Ask the user to place a fingertip first; keep motor OFF.
python .\tools\capture_sensor.py --seconds 30 --output .\diagnostics\new_capture.txt

# Bounded runtime test; commands are sent before capture:
python .\tools\capture_sensor.py --seconds 20 --command LED30 --command ADC4096 --output .\diagnostics\gain_test.txt

# Inspect existing evidence without hardware:
python .\tools\analyze_capture.py .\diagnostics\sensor_finger_100hz.txt --sample-rate 100
```

The capture helper holds DTR/RTS inactive to avoid intentionally resetting the board, auto-selects CP210x, saves the full bounded recording, and prints only a short summary. Re-enumerate after a disconnect. No reliable optical result is expected with no finger; after capture tell the user they can remove their finger.

Diagnostic logs:

```text
SAMPLE,index,millis,red,ir
RESULT,index,hr,hr_valid,spo2,spo2_valid
BEAT,index,bpm
STATUS,millis,wr=...,rd=...,ov=...,pending=...
```

`RESULT` and `BEAT` are raw diagnostic estimates, not approved clinical values. Diagnostic defaults are LED60/ADC8192 at reboot; last runtime test selected LED30/ADC4096. Commands reset accumulation. Inspect [diagnostics/README.md](diagnostics/README.md) before using a recording; the first error-only capture is invalid.

## Full-application behavior

`MediTrustBand/` configures RED+IR, rate 100, FIFO averaging 4 = 25 pairs/s, pulse width 411, LED60, ADC8192. It uses synchronized 100-pair/four-second reference windows, shifted 25 samples per calculation. Sampling is serviced around OLED updates; the installed four-entry software ring can retain only three pending samples, so the application rejects a batch of four or more rather than silently treating discontinuous data as a valid rate. This differs from the currently flashed direct-reader diagnostic.

Contact currently requires IR >50000. Missing/clipped channels and sample gaps over 250 ms restart acquisition. Five seconds without samples clears readings/contact. Invalid reference results or failed engineering signal checks do not become displayed numbers. The latest source also requires local-correlation-peak prominence >=0.20, in addition to correlation/periodicity thresholds. These heuristics remain unvalidated.

Expected application startup:

```text
OLED bus: SDA=25 SCL=26, 100 kHz
Sensor bus: SDA=21 SCL=22, 100 kHz
OLED detected at 0x3C
MPU6050 ready on sensor bus
MAX30102 ready: RED+IR, 25 paired FIFO samples/second, 4-second windows
MediTrust Smart Band Ready!
```

The OLED greeting lasts five seconds. Off-skin shows `Band Off-Wrist`; on-skin begins with `HR: Measuring...` and `O2: Measuring...`. Metrics display only when accepted. `VIBTEST` plus newline commands one second of motor drive while idle. It does not prove the physical motor runs.

## BLE protocol

Device: `MediTrust-Band-01`. Use a BLE GATT client, subscribe to notifications on both characteristics, and negotiate ATT MTU 185 for the longer JSON/events. BLE connection alone is not a notification subscription or delivery acknowledgement.

| Item | UUID |
| --- | --- |
| Service | `4fafc201-1fb5-459e-8fcc-c5c9c331914b` |
| Vitals: read/notify | `beb5483e-36e1-4688-b7f5-ea07361b26a8` |
| SOS: read/write/notify | `1c95d5e3-d8f7-413a-bf3d-7a2e5d7be87e` |

One-second vitals notification example:

```json
{"hr":null,"spo2":null,"worn":false,"state":"0"}
```

`state` is a string: `"0"` idle, `"1"` pending, `"2"` active. Clients must accept `null` for missing metrics. During pending SOS, write exact UTF-8 text `CANCEL` to the SOS characteristic. Events include `SOS_PENDING:MANUAL_BUTTON`, `SOS_ACTIVE:MANUAL_BUTTON`, and `SOS_CANCELLED`.

## Hands-on application acceptance tests

Run these after restoring the full application. They are not active in Sensor_Diagnostic. Record actual observations separately from expected behavior.

| Test | Procedure | Expected behavior |
| --- | --- | --- |
| Stable display | Leave connected five minutes | Readable display, no corruption/restarts |
| Contact/acquisition | Cover sensor gently, then remove/reapply | Unknown until accepted window; clear immediately on contact loss; fresh window on recontact |
| SOS pending | Hold GPIO4 button >=3 seconds, then release | Approximately 20-second cancellation window; 0.5-second motor ON/OFF commands |
| Cancel | Press again during pending | Return to idle, output LOW, cancellation event if subscribed |
| Escalate/reset | Let countdown expire, then press once | SOS active, then idle; no claim contacts/GPS were delivered |
| Remote cancel | Write `CANCEL` while pending | Idle and cancellation notification |
| BLE reconnect | Disconnect client, rescan, reconnect | Advertising resumes; connection indicator updates |
| Motor isolation | Run dedicated motor sketch | 30 seconds steady HIGH then LOW; GPIO4 latches OFF. Physical motor remains unverified/nonworking in reported tests |

No end-to-end phone testing, reliable automatic fall/vital validation, or confirmed physical vibration has been established just from builds/startup.

## Limits and next work

**Do not use this prototype for medical or emergency decisions.** The current sensor estimates are unresolved. Algorithm validity flags and software quality checks are not clinical validation. Fall/vital alerts use heuristics; do not test by deliberate falls or trying to alter a person's oxygen/pulse.

Next: identify the exact sensor breakout and real optical contact from photos, continue evidence-based raw-signal testing with a reference if available, fix demonstrated acquisition/processing defects, then integrate/rebuild/upload the full application and test regressions. Do not restore template numbers or tune acceptance simply to make a reading appear.

Motor hardware remains a separate issue. The user reported a 3–3.3 V offset-weight motor, no movement on direct power, and about 3.3 V across it during continuous GPIO5 drive. Confirm connected-lead voltage under load, exact motor type/leads, and transistor wiring before further motor software changes.

GPS, contact messaging, delivery acknowledgement/retries, a companion phone app, BLE authentication policy, and an AI model are not implemented. See [HANDOFF.md](HANDOFF.md) for the complete chronology and unresolved questions.

## References

- [Analog Devices MAX30102 product/datasheet](https://www.analog.com/en/products/max30102.html)
- [SparkFun reference SpO2 example](https://github.com/sparkfun/SparkFun_MAX3010x_Sensor_Library/tree/master/examples/Example8_SPO2)
- [FDA pulse-oximeter limitations](https://www.fda.gov/consumers/consumer-updates/pulse-oximeter-basics)
