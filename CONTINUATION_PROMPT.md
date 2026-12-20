Continue working on my MediTrust AI ESP32 smart-band project. This is an instruction to resume the work, not just give a plan.

Repository/workspace:
`C:\Users\modya\Documents\ChatGPT\MedTrust AI`

If you are using the supplied source ZIP on another machine, locate its root by `README.md` rather than assuming the original Windows path.

Read `AGENTS.md`, `README.md`, `HANDOFF.md`, `diagnostics/README.md`, and the current code first. Check Git status and preserve existing work. Incorporate any new photos or measurements I provide; do not ask again for information already supplied in the new session. The checkpoint branch is `codex/medtrust-handoff`; the private GitHub remote is `https://github.com/Mohamxd777/MedTrust-AI` and the continuation branch is `codex/medtrust-handoff`.

What is already done:
- ESP32-D0WD-V3 firmware compiles/uploads using ESP32 Arduino core 3.3.3 and Arduino CLI 1.2.0. USB was CP210x on COM13, but enumerate it again because it often disappears when unplugged.
- OLED is confirmed working as SSD1306 128x64 at 0x3C on **SDA25/SCL26**. Keep this wiring. Sensors have a separate 100-kHz I2C bus on **SDA21/SCL22**: MAX30102 at 0x57 and MPU6050 at 0x68. Both buses initialized successfully in the full application.
- GPIO4 is the active-low SOS button. GPIO5 drives the motor through a 1-kOhm resistor/2N2222 circuit. Full firmware has a 3-second SOS hold, 20-second cancellation window, fall/vital heuristics, OLED, vibration timing, and BLE (`MediTrust-Band-01`).
- Removed fake startup HR=75 and SpO2=98 and the instantaneous red/IR oxygen formula. Unknown results stay Measuring/off-wrist and are BLE JSON null. Added contact/stale handling and prevented unknown metrics from triggering their low-vital alerts.
- Fixed blocking button debounce and an SOS timestamp-underflow bug that could skip the countdown/vibration. Replaced false GPS/contact-delivery claims with accurate SOS/BLE status. No AI, GPS, phone app, or real contact delivery is implemented.
- Built isolated OLED, motor, and sensor diagnostics, host tests, capture/replay tools, and saved raw optical recordings and plots.

Current device and unresolved sensor issue:
- **Sensor_Diagnostic is currently flashed, not the full band application.** It keeps the motor OFF and does not run BLE/SOS. Full source remains in `MediTrustBand/`.
- The full application uses 25 paired samples/s, 100-pair/four-second HR/SpO2 windows, refreshed after 25 new pairs. Its installed driver only retains three pending software samples.
- The diagnostic instead reads directly from the hardware FIFO at 100 raw pairs/s, runs the independent beat detector at 100 Hz, and averages four pairs for the 25-Hz SpO2 reference algorithm. Its initial reset-loop bug was corrected; don't treat the old error-only log as proof of sensor failure.
- Two actual finger captures at ~99.75–99.77 samples/s had no transfer errors, but reference results were inconsistent. See `sensor_finger_100hz.txt` and `sensor_second_finger_gain_test.txt`. Defaults are LED60/ADC8192; last runtime test sent LED30 then ADC4096. Reboot restores defaults.
- Offline replay exposed a quality-check bug: slow drift can have high short-lag correlation without a real pulse. Latest source requires a local correlation peak after a trough, in addition to the existing checks. This newest change is saved, host-tested, and full-source compile-verified; it has **not been flashed as part of the full application**. See build verification for source-only compilation status.
- Latest replay accepts 0/26 and 0/16 windows. This is not a diagnosis of a defective module or a target to keep forever. Never loosen checks or insert template numbers just to show readings. No accuracy claim is justified yet.
- Next missing physical information: photos of the **actual MAX30102 module front/back and finger placement**. Previous photos were of the OLED and a wiring table. Identify the breakout's power/optical arrangement before changing supply voltage. An independent validated comparison device would help assess actual accuracy.

Motor history: user says 3–3.3 V vibration/offset-weight motor. It failed both GPIO5 and direct-power tests. A continuous 30-second test gave a reported 3.3 V across it with no motion. Motor/leads/type/supply-under-load remains a hardware question; it is not fixed. I have deprioritized it—focus on the sensor and keep the motor off while capturing.

Start now: run `tools/test.ps1`, inspect/replay the saved captures and current source, then request the missing photos while continuing useful analysis. You may make appropriate reversible edits, build, and upload diagnostics/full firmware as needed; tell me which program is being flashed and confirm real USB/finger readiness when required. Do not repeatedly ask generic permission. Do not flash stale build outputs. Distinguish a software test pass, a successful upload, a readable sensor signal, and validated measurement accuracy. Persist toward a defensible sensor fix; if physical information blocks progress, explain exactly what evidence is missing rather than claiming success.
