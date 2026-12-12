
import mne
import numpy as np
import pandas as pd

# ---------------- Configuration ----------------

EDF_FILE = "ID01_epoch1.edf"
CSV_FILE = "eeg.csv"

SAMPLE_RATE = 100  # Must match Arduino SAMPLE_RATE_HZ

# Exact channel names expected in the CSV, in order
CHANNELS = [
    "F3", "F4",
    "C3", "C4",
    "T3", "T4",
    "O1", "O2"
]

# Optional: select a time interval in seconds.
# Set to None to use the entire recording.
START_SECONDS = 0
END_SECONDS = 200  #

# ---------------- Load EDF ----------------

raw = mne.io.read_raw_edf(
    EDF_FILE,
    preload=True,
    infer_types=True
)

print("Available channels:")
print(raw.ch_names)

# ---------------- Select EEG channels ----------------

missing = [ch for ch in CHANNELS if ch not in raw.ch_names]

if missing:
    raise ValueError(
        f"Missing channels: {missing}\n"
        "Check the channel names printed above and update CHANNELS."
    )

# Select channels in the exact desired order
raw.pick(CHANNELS)

# ---------------- Crop recording (optional) ----------------

if START_SECONDS is not None or END_SECONDS is not None:
    raw.crop(
        tmin=START_SECONDS or 0,
        tmax=END_SECONDS
    )

# ---------------- Resample ----------------

raw.resample(SAMPLE_RATE)

# ---------------- Extract EEG data ----------------

# MNE stores EEG internally in volts.
# Convert to microvolts.
data = raw.get_data() * 1e6

# ---------------- Export CSV ----------------

df = pd.DataFrame(
    data.T,
    columns=CHANNELS
)

df.to_csv(
    CSV_FILE,
    index=False,
    float_format="%.3f"
)

print("\nConversion completed!")
print(f"Output: {CSV_FILE}")
print(f"Channels: {CHANNELS}")
print(f"Sampling rate: {SAMPLE_RATE} Hz")
print(f"Number of samples: {len(df)}")
print(f"Duration: {len(df) / SAMPLE_RATE:.2f} seconds")
print(f"CSV size: {df.memory_usage(deep=True).sum() / 1e6:.2f} MB")
print("\nFirst samples:")
print(df.head())

