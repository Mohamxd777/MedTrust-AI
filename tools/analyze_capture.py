"""Plot recorded optical evidence. This is not a medical measurement algorithm."""
import argparse
import json
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("capture", type=Path)
parser.add_argument("--sample-rate", type=float, default=100.0)
parser.add_argument("--output", type=Path)
args = parser.parse_args()
rows = []
for line in args.capture.read_text(encoding="utf-8", errors="replace").splitlines():
    fields = line.split(",")
    if len(fields) == 5 and fields[0] == "SAMPLE":
        try:
            rows.append(tuple(map(int, fields[1:])))
        except ValueError:
            pass
if len(rows) < 100:
    raise SystemExit("Insufficient SAMPLE records; this may be an invalid/error-only capture.")
data = np.asarray(rows, dtype=float)
time = (data[:, 1] - data[0, 1]) / 1000
position = np.arange(len(data))
channels = data[:, 2:4]
detrended = np.empty_like(channels)
for channel in range(2):
    detrended[:, channel] = channels[:, channel] - np.polyval(
        np.polyfit(position, channels[:, channel], 1), position
    )
frequency = np.fft.rfftfreq(len(data), 1 / args.sample_rate)
summary = {
    "file": args.capture.name,
    "samples": len(data),
    "observed_samples_per_second": (len(data) - 1) / time[-1],
    "index_discontinuities": int(np.count_nonzero(np.diff(data[:, 0]) != 1)),
    "red_range": [int(channels[:, 0].min()), int(channels[:, 0].max())],
    "ir_range": [int(channels[:, 1].min()), int(channels[:, 1].max())],
    "detrended_rms_red_ir": np.std(detrended, axis=0).tolist(),
    "detrended_channel_correlation": float(np.corrcoef(detrended.T)[0, 1]),
    "interpretation": "Signal inspection only; no heart-rate or SpO2 accuracy claim.",
}
print(json.dumps(summary, indent=2))
figure, axes = plt.subplots(3, 1, figsize=(12, 9), layout="constrained")
for channel, label in enumerate(("Red", "IR")):
    axes[0].plot(time, channels[:, channel], label=label)
    axes[1].plot(time, detrended[:, channel], label=label, linewidth=0.8)
    power = abs(np.fft.rfft(detrended[:, channel] * np.hanning(len(data)))) ** 2
    band = (frequency >= 0.5) & (frequency <= 5)
    normalizer = power[band].max()
    axes[2].plot(frequency[band], power[band] / normalizer if normalizer else power[band], label=label)
axes[0].set_title("Recorded sensor data — not a validated medical measurement")
axes[0].set_ylabel("Raw ADC counts")
axes[1].set_ylabel("Linear trend removed")
axes[1].set_xlabel("Seconds")
axes[2].set_xlabel("Frequency (Hz)")
axes[2].set_ylabel("Power normalized within shown band")
for axis in axes:
    axis.legend()
output = args.output or args.capture.with_name(args.capture.stem + "_analysis.png")
output.parent.mkdir(parents=True, exist_ok=True)
figure.savefig(output, dpi=150)
print("Plot:", output.resolve())
