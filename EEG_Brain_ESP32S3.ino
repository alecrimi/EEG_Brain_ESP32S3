/*
  EEG Brain - 8-channel Wi-Fi CSV LED visualizer
  Target: ESP32-S3-DevKitC-1 N16R8 (16 MB flash, 8 MB PSRAM)
  Framework: Arduino-ESP32 core 3.x

  No SD-card reader required:
    - ESP32 creates Wi-Fi access point "EEG-Brain"
    - Upload CSV from browser
    - CSV is stored in onboard flash using LittleFS
    - Start playback from browser

  CSV format (8 columns, in this exact order):
    Fp1,Fp2,C3,C4,P3,P4,O1,O2
    12.3,-4.5,8.1, ...
    ...

  Header is optional. No timestamp column. One row = one simultaneous sample.
  Change SAMPLE_RATE_HZ to the sampling rate used when exporting the CSV.
*/

#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <math.h>

// ---------------- Wi-Fi ----------------
const char* AP_SSID = "EEG-Brain";
const char* AP_PASSWORD = "brainled8";  // minimum 8 characters

// ---------------- LEDs -----------------
// Channel order: Fp1, Fp2, C3, C4, P3, P4, O1, O2
// These pins are for ESP32-S3-DevKitC-1. Do not use GPIO 19/20 (native USB).
const uint8_t LED_PINS[8] = {
  D0, D1, D2, D3, D4, D5, D6, D7
};

// ---------------- Playback settings ----------------
const float SAMPLE_RATE_HZ = 100.0f;   // Set this to your CSV sampling rate
const float FULL_SCALE = 50.0f;        // Input amplitude giving full LED brightness
                                        // For EEG in microvolts, this means 50 uV.
const float ENVELOPE_TAU_MS = 120.0f;  // Smooth amplitude envelope
const bool USE_BLINK_MODE = false;    // false: brightness; true: amplitude -> blink rate
const float BLINK_MIN_HZ = 1.0f;
const float BLINK_MAX_HZ = 8.0f;

const uint32_t PWM_FREQUENCY = 4000;
const uint8_t PWM_BITS = 8;            // duty cycle 0..255

// ---------------- Filesystem / server ----------------
const char* CSV_PATH = "/eeg.csv";
WebServer server(80);
File uploadFile;
File playbackFile;

bool uploadSucceeded = false;
bool playing = false;
bool headerAlreadyConsidered = false;
uint32_t nextSampleUs = 0;
uint32_t samplePeriodUs = (uint32_t)(1000000.0f / SAMPLE_RATE_HZ);
float envelope[8] = {0.0f};
uint32_t blinkEpochMs[8] = {0};

// ---------------- Web page ----------------
const char PAGE[] PROGMEM = R"HTML(
<!doctype html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>EEG Brain</title>
<style>
body{font-family:Arial,sans-serif;max-width:680px;margin:35px auto;padding:0 16px;background:#f3f5f7;color:#222}
main{background:white;padding:24px;border-radius:14px}
button{padding:11px 17px;margin:8px 8px 8px 0;cursor:pointer}
small{color:#555} code{background:#eee;padding:2px 4px}
</style>
</head>
<body><main>
<h2>EEG Brain – 8-channel LED player</h2>
<p>Connect to the ESP32 Wi-Fi network, choose a CSV file and upload it.</p>
<form method="POST" action="/upload" enctype="multipart/form-data">
<input type="file" name="file" accept=".csv,text/csv" required>
<button type="submit">Upload CSV</button>
</form>
<p><a href="/start"><button>Start playback</button></a>
<a href="/stop"><button>Stop</button></a></p>
<p><a href="/status">Check status</a></p>
<hr>
<p><b>CSV columns:</b> <code>Fp1,Fp2,C3,C4,P3,P4,O1,O2</code></p>
<small>One row per sample, eight numeric values per row. Header optional.
No timestamp column. Configure sample rate and amplitude scale in firmware.</small>
</main></body></html>
)HTML";

// Return 8 floats from a comma-separated row. Requires exactly 8 fields.
bool parseRow(String line, float out[8]) {
  line.trim();
  if (line.length() == 0) return false;

  int fieldStart = 0;
  for (int col = 0; col < 8; ++col) {
    int comma = line.indexOf(',', fieldStart);
    String token;

    if (col < 7) {
      if (comma < 0) return false;
      token = line.substring(fieldStart, comma);
      fieldStart = comma + 1;
    } else {
      if (comma >= 0) return false;
      token = line.substring(fieldStart);
    }

    token.trim();
    if (!token.length()) return false;

    char* end = nullptr;
    out[col] = strtof(token.c_str(), &end);
    if (end == token.c_str() || *end != '\0' || !isfinite(out[col])) {
      return false;
    }
  }
  return true;
}

void ledsOff() {
  for (int i = 0; i < 8; ++i) ledcWrite(LED_PINS[i], 0);
}

void resetVisualState() {
  for (int i = 0; i < 8; ++i) {
    envelope[i] = 0.0f;
    blinkEpochMs[i] = millis();
  }
}

void showSample(const float x[8]) {
  const float dtMs = 1000.0f / SAMPLE_RATE_HZ;
  const float alpha = dtMs / (ENVELOPE_TAU_MS + dtMs);
  const uint32_t now = millis();

  for (int i = 0; i < 8; ++i) {
    // Rectification + low-pass envelope: brightness follows signal magnitude,
    // not the sign of the EEG waveform.
    float target = fabsf(x[i]) / FULL_SCALE;
    if (target > 1.0f) target = 1.0f;
    envelope[i] += alpha * (target - envelope[i]);

    uint8_t duty = 0;
    if (!USE_BLINK_MODE) {
      duty = (uint8_t)constrain((int)(envelope[i] * 255.0f), 0, 255);
    } else {
      if (envelope[i] < 0.015f) {
        duty = 0;
      } else {
        float hz = BLINK_MIN_HZ + envelope[i] * (BLINK_MAX_HZ - BLINK_MIN_HZ);
        uint32_t period = (uint32_t)(1000.0f / hz);
        bool on = ((now - blinkEpochMs[i]) % period) < (period / 2);
        duty = on ? (uint8_t)(envelope[i] * 255.0f) : 0;
      }
    }
    ledcWrite(LED_PINS[i], duty);
  }
}

void sendHome() {
  server.send_P(200, "text/html", PAGE);
}

void handleUploadStream() {
  HTTPUpload& up = server.upload();

  if (up.status == UPLOAD_FILE_START) {
    playing = false;
    if (playbackFile) playbackFile.close();
    if (uploadFile) uploadFile.close();
    LittleFS.remove(CSV_PATH);
    uploadFile = LittleFS.open(CSV_PATH, "w");
    uploadSucceeded = (bool)uploadFile;
    ledsOff();
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (uploadSucceeded && uploadFile) {
      size_t n = uploadFile.write(up.buf, up.currentSize);
      if (n != up.currentSize) uploadSucceeded = false;
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (uploadFile) uploadFile.close();
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (uploadFile) uploadFile.close();
    uploadSucceeded = false;
  }
}

void handleUploadResult() {
  if (uploadSucceeded) {
    server.send(200, "text/html",
      "<p>CSV uploaded to ESP32 flash. <a href='/'>Return to player</a>.</p>");
  } else {
    server.send(500, "text/plain",
      "Upload failed. Check LittleFS partition size and free flash space.");
  }
}

void handleStart() {
  if (playbackFile) playbackFile.close();
  playbackFile = LittleFS.open(CSV_PATH, "r");
  if (!playbackFile) {
    server.send(404, "text/plain", "No CSV uploaded. Go back and upload a CSV first.");
    return;
  }
  playing = true;
  headerAlreadyConsidered = false;
  resetVisualState();
  nextSampleUs = micros();
  server.send(200, "text/plain", "Playback started. Return to / for controls.");
}

void handleStop() {
  playing = false;
  if (playbackFile) playbackFile.close();
  ledsOff();
  server.send(200, "text/plain", "Playback stopped.");
}

void handleStatus() {
  String s = "playing=" + String(playing ? "true" : "false");
  s += "\nCSV exists=" + String(LittleFS.exists(CSV_PATH) ? "true" : "false");
  s += "\nCSV bytes=" + String(LittleFS.exists(CSV_PATH) ? LittleFS.open(CSV_PATH, "r").size() : 0);
  server.send(200, "text/plain", s);
}

void setup() {
  Serial.begin(115200);

  // PWM setup (Arduino-ESP32 core 3.x API).
  for (int i = 0; i < 8; ++i) {
    ledcAttach(LED_PINS[i], PWM_FREQUENCY, PWM_BITS);
    ledcWrite(LED_PINS[i], 0);
  }

  if (!LittleFS.begin(true)) {
    Serial.println("ERROR: LittleFS mount failed.");
    while (true) delay(1000);
  }

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  Serial.print("Wi-Fi SSID: "); Serial.println(AP_SSID);
  Serial.print("Password: "); Serial.println(AP_PASSWORD);
  Serial.print("Open browser at http://"); Serial.println(WiFi.softAPIP());

  server.on("/", HTTP_GET, sendHome);
  server.on("/upload", HTTP_POST, handleUploadResult, handleUploadStream);
  server.on("/start", HTTP_GET, handleStart);
  server.on("/stop", HTTP_GET, handleStop);
  server.on("/status", HTTP_GET, handleStatus);
  server.begin();
}

void loop() {
  server.handleClient();

  if (!playing || !playbackFile) return;

  const uint32_t nowUs = micros();
  if ((int32_t)(nowUs - nextSampleUs) < 0) return;
  nextSampleUs += samplePeriodUs;

  if (!playbackFile.available()) {
    playing = false;
    playbackFile.close();
    ledsOff();
    Serial.println("CSV playback finished.");
    return;
  }

  String line = playbackFile.readStringUntil('\n');
  float values[8];

  if (parseRow(line, values)) {
    headerAlreadyConsidered = true;
    showSample(values);
  } else if (!headerAlreadyConsidered) {
    // Permit a single non-numeric header line before numeric data.
    headerAlreadyConsidered = true;
    Serial.println("Skipping first non-numeric line (assumed CSV header).");
  } else if (line.length() > 0) {
    Serial.print("Skipping malformed CSV row: ");
    Serial.println(line);
  }
}
