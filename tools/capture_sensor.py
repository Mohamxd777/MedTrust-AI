"""Capture bounded MAX30102 diagnostic output without resetting the running board."""
import argparse
from collections import Counter
from pathlib import Path
import statistics
import time

import serial
from serial.tools import list_ports

parser = argparse.ArgumentParser()
parser.add_argument("--seconds", type=float, default=30)
parser.add_argument("--output", default="diagnostics/sensor_raw_100hz.txt")
parser.add_argument("--command", action="append", default=[], help="Send a diagnostic command before capture")
args = parser.parse_args()
ports = [p for p in list_ports.comports() if p.vid == 0x10C4 and p.pid == 0xEA60]
if len(ports) != 1:
    raise SystemExit("Expected one CP210x ESP32 USB port; found %d" % len(ports))
port = serial.Serial()
port.port = ports[0].device
port.baudrate = 115200
port.timeout = 0.2
port.dtr = False
port.rts = False
port.open()
data = bytearray()
try:
    port.reset_input_buffer()
    for command in args.command:
        port.write((command + "\n").encode("ascii"))
    end = time.monotonic() + args.seconds
    while time.monotonic() < end:
        data.extend(port.read(port.in_waiting or 1))
finally:
    port.close()
path = Path(args.output)
path.parent.mkdir(parents=True, exist_ok=True)
path.write_bytes(data)
lines = data.decode("utf-8", errors="replace").splitlines()
samples = []
beats = []
for line in lines:
    try:
        fields = line.split(",")
        if fields[0] == "SAMPLE" and len(fields) == 5:
            samples.append(tuple(map(int, fields[1:])))
        if fields[0] == "BEAT":
            beats.append(float(fields[2]))
    except ValueError:
        pass
results = [line for line in lines if line.startswith("RESULT,")]
statuses = [line for line in lines if line.startswith("STATUS,")]
errors = Counter(line for line in lines if line.startswith("ERROR,"))
print("Saved:", path.resolve())
print("Samples:", len(samples), "results:", len(results), "beat intervals:", len(beats))
if len(samples) > 1:
    dt = samples[-1][1] - samples[0][1]
    print("Observed samples/s:", round((len(samples) - 1) * 1000 / dt, 2) if dt else "unknown")
    print("Red range:", min(s[2] for s in samples), max(s[2] for s in samples))
    print("IR range:", min(s[3] for s in samples), max(s[3] for s in samples))
if beats:
    print("Beat interval BPM: min/median/max", min(beats), statistics.median(beats), max(beats))
print("Error summary:", errors.most_common(4))
print("Recent status:", statuses[-3:])
print("Recent results:\n" + "\n".join(results[-12:]))
