# EEG Brain LED – A 3D-Printed Brain Visualizing EEG Signals

![EEG Brain LED](braineeg.png)

**Turning brain electrical activity into a physical, interactive visualization.**

EEG Brain LED is an open-source hardware and software project that transforms EEG recordings into a physical visualization using a 3D-printed brain containing eight LEDs.

Each LED represents an EEG electrode. Its brightness changes according to the amplitude of the corresponding EEG signal, creating a tangible representation of electrophysiological activity.

The project combines **neuroscience, 3D printing, electronics, and Python programming** using a Seeed Studio XIAO ESP32 microcontroller.

---

## Overview

Traditional EEG analysis relies on visualizing electrical activity through time-series plots on a computer screen. This project explores an alternative approach: representing EEG amplitude through light in a physical brain model.

The prototype uses eight EEG channels following the international 10–20 electrode placement system:

| EEG channel | Brain region | LED |
|---|---|---|
| F3 | Left frontal | 1 |
| F4 | Right frontal | 2 |
| C3 | Left central | 3 |
| C4 | Right central | 4 |
| T3 | Left temporal | 5 |
| T4 | Right temporal | 6 |
| O1 | Left occipital | 7 |
| O2 | Right occipital | 8 |

Each LED is independently controlled according to its corresponding EEG channel.

## Features

- **3D-printed brain:** Custom STL model modified to accommodate eight LEDs.
- **Eight EEG channels:** F3, F4, C3, C4, T3, T4, O1 and O2.
- **EDF support:** Extract EEG signals directly from European Data Format recordings.
- **Python preprocessing:** Uses MNE to load, select and resample EEG signals.
- **Wireless communication:** Transfers EEG data to the ESP32 over Wi-Fi.
- **Standalone playback:** Stores the EEG recording in the ESP32 internal flash filesystem.
- **PWM brightness control:** Converts signal amplitude into LED brightness.
- **Loop playback:** Replays the uploaded EEG recording continuously.

## System architecture

The project consists of three main components:

1. **Python preprocessing:** Converts an EDF recording into a CSV file containing the eight selected EEG channels.
2. **ESP32 firmware:** Hosts a Wi-Fi access point and provides a browser-based interface for uploading EEG recordings.
3. **Physical brain model:** Eight LEDs illuminate according to the amplitude of their respective EEG channels.

```text
          EEG recording (.EDF)
                  |
                  v
          Python / MNE
                  |
                  v
          EEG signals (.CSV)
                  |
             Wi-Fi upload
                  |
                  v
          XIAO ESP32 board
                  |
             PWM outputs
                  |
                  v
       3D-printed brain model
                  |
          8 independent LEDs
```

## Hardware

### Components

| Component | Description |
|---|---|
| Microcontroller | Seeed Studio XIAO ESP32 |
| LEDs | 8 × 5 mm LEDs (3 mm alternatives possible) |
| Resistors | Individual current-limiting resistors |
| Brain model | Custom 3D-printed STL |
| Power | USB-C |
| Connecting wires | Jumper wires |

### 3D-printed brain

The brain model is based on a realistic 3D brain STL that was modified to accommodate the LEDs.

Eight holes were created using Blender's Boolean modifier. The holes are approximately 5.5 mm in diameter, allowing standard 5 mm LEDs to fit inside the printed structure.

Electrode positions were estimated using the international 10–20 EEG system.

The model is divided into two parts to facilitate printing and electronics assembly.

See the `model/` directory for the STL files.

### Electronics

The Seeed Studio XIAO ESP32 controls the eight LEDs using PWM (Pulse Width Modulation).

Each LED has an individual current-limiting resistor.

The board also provides Wi-Fi connectivity, allowing EEG recordings to be transferred wirelessly from a computer.

Check the Arduino firmware for the exact GPIO assignments.

## Software requirements

### Arduino

- Arduino IDE
- ESP32 Arduino core
- Seeed Studio XIAO ESP32 board support

## EDF to CSV conversion

The Python preprocessing script reads an EDF file, selects the eight EEG channels, resamples the recording and exports the signals in microvolts.

Configure the input and output files in `python/edf_to_csv.py`:

```python
EDF_FILE = "input.edf"
CSV_FILE = "eeg.csv"

SAMPLE_RATE = 100

CHANNELS = [
    "F3", "F4",
    "C3", "C4",
    "T3", "T4",
    "O1", "O2"
]

START_SECONDS = 0
END_SECONDS = 200
```

The script performs the following operations:

1. Loads the EDF recording using MNE.
2. Checks that all eight required channels are available.
3. Selects channels in the expected order.
4. Optionally crops the recording.
5. Resamples the signals to 100 Hz.
6. Converts signal amplitudes from volts to microvolts.
7. Exports the resulting signals to CSV.

The resulting CSV contains eight columns:

```csv
F3,F4,C3,C4,T3,T4,O1,O2
```

Each row represents one time point.

**Important:** The sampling frequency must match the `SAMPLE_RATE_HZ` configured in the ESP32 firmware.

## Uploading and playing EEG recordings

### 1. Upload the firmware

Open `EEG_Brain_LED.ino` in Arduino IDE.

Select the Seeed Studio XIAO ESP32 board and upload the firmware.

### 2. Connect to the device

Power the ESP32 using its USB-C connection.

The board creates its own Wi-Fi access point.

Connect your computer or smartphone to the configured network. The default network name in the example firmware is:

```text
EEG-Brain
```

Check the firmware for the configured password.

### 3. Open the web interface

Open your browser and navigate to:

```text
http://192.168.4.1/
```

The interface allows you to upload an EEG CSV file to the device.

### 4. Start playback

After uploading the CSV, start playback through the browser interface.

The ESP32 reads the recording from its internal flash filesystem and controls the eight LEDs.

Playback continues in a loop, even if the computer disconnects from the Wi-Fi network.

**Storage limitation:** The prototype uses an ESP32 filesystem with approximately 1.5 MB available for uploaded data. Keep CSV recordings within the available storage capacity.

## EEG amplitude-to-light mapping

Each EEG channel controls one LED independently.

The basic mapping principle is:

- Smaller EEG amplitudes produce dimmer LEDs.
- Larger EEG amplitudes produce brighter LEDs.

The firmware applies amplitude scaling and brightness smoothing to avoid abrupt changes in illumination.

PWM allows continuous brightness variation rather than simple ON/OFF switching.

**Scientific note:** This is a visualization of EEG signal amplitude, not a direct measurement of neuronal firing or brain activation. Scalp EEG amplitudes reflect voltage differences influenced by multiple neural and non-neural sources.

## Future developments

This prototype provides a starting point for more advanced physical neurovisualization systems.

Potential extensions include:

- **Higher-density EEG:** Increasing the number of electrodes and LEDs.
- **Frequency-specific visualization:** Separately representing delta, theta, alpha, beta and gamma activity.
- **Real-time EEG:** Connecting directly to an EEG amplifier instead of replaying EDF recordings.
- **Functional connectivity:** Visualizing interactions between brain regions.
- **Interactive playback:** Adding playback speed, channel selection and amplitude scaling controls.
- **Source-level visualization:** Integrating EEG source reconstruction with anatomical brain models.

An especially interesting direction is combining this physical model with functional connectivity analysis to represent not only individual EEG amplitudes but also interactions between brain regions.

 
## Author

**Alessandro Crimi**

---

*EEG Brain LED: making brain signals visible through light.*
