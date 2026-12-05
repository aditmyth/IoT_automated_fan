// ============================================================================
// AERO SENSE IoT - Automated Hostel Ventilation & Presence Control System
// Hardware: ESP32 DevKit, DHT11 (Temp/Humidity), HC-SR501 PIR (Motion), 5V Relay
// Cloud Platform: Blynk IoT (Virtual Pins V0 temp, V1 humidity, V2 motion, V3 fan switch)
//
// FIXES IN THIS VERSION
//  1. Non-blocking WiFi/Blynk connection: the fan logic runs even with no WiFi.
//  2. A failed DHT11 read no longer leaves the fan stuck ON.
//  3. The V3 dashboard switch is re-synced after every (re)connection.
//  4. Fan hold time after the last motion + temperature gap (no relay flicker).
//  5. PIR warm-up period ignored after power-up.
//  6. Relay pin is set to OFF before it becomes an output (no boot click).
//  7. Message rate limit (CLOUD_MIN_GAP) + short loop delay: prevents Blynk
//     "flood" errors and buffer overflow if the switch is toggled quickly.
//
// Libraries needed: Blynk, "DHT sensor library" (Adafruit), "Adafruit Unified Sensor"
// ============================================================================

// These three #define lines MUST stay at the very top, before any #include.
// Replace the placeholders with the values from YOUR Blynk device.
// (Regenerate your old token in the Blynk console, because it was shared.)
#define BLYNK_TEMPLATE_ID   "YOUR_TEMPLATE_ID"
#define BLYNK_TEMPLATE_NAME "AeroSense IoT"
#define BLYNK_AUTH_TOKEN    "YOUR_NEW_AUTH_TOKEN"

// Print Blynk debug messages to the Serial Monitor
#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <DHT.h>

// ----------------------------------------------------------------------------
// 1. WI-FI CREDENTIALS (2.4 GHz network only)
// ----------------------------------------------------------------------------
char ssid[] = "YOUR_WIFI_NAME";
char pass[] = "YOUR_WIFI_PASSWORD";

// ----------------------------------------------------------------------------
// 2. HARDWARE PINS
// ----------------------------------------------------------------------------
#define DHTPIN     4      // DHT11 data pin
#define DHTTYPE    DHT11
#define PIR_PIN    13     // HC-SR501 output
#define RELAY_PIN  26     // relay module input

// ----------------------------------------------------------------------------
// 3. AUTOMATION SETTINGS
// ----------------------------------------------------------------------------
const float TEMP_ON  = 28.0;               // fan allowed at or above this temperature
const float TEMP_OFF = 27.0;               // fan stops below this (gap prevents flicker)
const unsigned long HOLD_MS     = 60000;   // keep fan on 60 s after last motion
const unsigned long PIR_WARMUP  = 30000;   // ignore PIR for 30 s after power-up
const bool RELAY_ACTIVE_HIGH = true;       // set false if your relay turns ON with LOW
const unsigned long CLOUD_MIN_GAP = 1000;  // never send to Blynk more often than every 1 s

DHT dht(DHTPIN, DHTTYPE);
BlynkTimer timer;

int manualOverride = 0;          // V3: 1 = fan forced ON from the dashboard
unsigned long lastMotion = 0;    // time of the last detected motion (0 = none yet)
unsigned long lastBlynkTry = 0;  // last time we tried to reach the Blynk cloud
unsigned long lastCloudSend = 0; // last time data was sent to Blynk
bool tempHigh = false;           // remembers the temperature state (for the gap)

void setRelayState(bool turnOn) {
  if (RELAY_ACTIVE_HIGH) {
    digitalWrite(RELAY_PIN, turnOn ? HIGH : LOW);
  } else {
    digitalWrite(RELAY_PIN, turnOn ? LOW : HIGH);
  }
}

// ----------------------------------------------------------------------------
// 4. SENSOR READING, TELEMETRY AND FAN CONTROL (runs every 2 seconds)
// ----------------------------------------------------------------------------
void sendSensorAndControl() {
  float humidity    = dht.readHumidity();
  float temperature = dht.readTemperature();

  // PIR with warm-up, plus a hold time so short pulses do not switch the fan off
  int motion = (millis() > PIR_WARMUP && digitalRead(PIR_PIN) == HIGH) ? 1 : 0;
  if (motion == 1) lastMotion = millis();
  bool present = (lastMotion != 0) && (millis() - lastMotion < HOLD_MS);

  // If the DHT11 fails, do not leave the fan stuck: only the manual switch may run it
  if (isnan(humidity) || isnan(temperature)) {
    Serial.println("Warning: Failed to read DHT11. Check wiring!");
    setRelayState(manualOverride == 1);
    return;
  }

  // Send data to Blynk only when connected AND at most once per CLOUD_MIN_GAP.
  // This non-blocking limit stops message flooding without freezing the board.
  if (Blynk.connected() && millis() - lastCloudSend >= CLOUD_MIN_GAP) {
    lastCloudSend = millis();
    Blynk.virtualWrite(V0, temperature);
    Blynk.virtualWrite(V1, humidity);
    Blynk.virtualWrite(V2, motion);
  }

  // Temperature with a gap: on at 28 C or more, off below 27 C
  if (temperature >= TEMP_ON)       tempHigh = true;
  else if (temperature < TEMP_OFF)  tempHigh = false;

  bool autoConditionMet = present && tempHigh;
  bool fanShouldRun = (manualOverride == 1) || autoConditionMet;
  setRelayState(fanShouldRun);

  Serial.printf("Temp: %.1f C | Hum: %.1f %% | Motion: %d | Present: %d | Manual: %d | Fan: %s | WiFi: %s | Blynk: %s\n",
                temperature, humidity, motion, present ? 1 : 0, manualOverride,
                fanShouldRun ? "ON" : "OFF",
                WiFi.status() == WL_CONNECTED ? "yes" : "no",
                Blynk.connected() ? "yes" : "no");
}

// ----------------------------------------------------------------------------
// 5. BLYNK CALLBACKS
// ----------------------------------------------------------------------------
// Runs when the Fan Control switch (V3) changes on the dashboard
BLYNK_WRITE(V3) {
  manualOverride = param.asInt();
  sendSensorAndControl();   // apply immediately
}

// Runs every time the board (re)connects to Blynk: restore the switch state
BLYNK_CONNECTED() {
  Blynk.syncVirtual(V3);
}

// ----------------------------------------------------------------------------
// 6. SETUP
// ----------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  Serial.println("Starting AeroSense IoT...");

  pinMode(PIR_PIN, INPUT);

  // Set the OFF level first, then make the pin an output (no boot click)
  digitalWrite(RELAY_PIN, RELAY_ACTIVE_HIGH ? LOW : HIGH);
  pinMode(RELAY_PIN, OUTPUT);

  dht.begin();

  // Non-blocking connection: setup finishes even if WiFi is unavailable
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, pass);
  Blynk.config(BLYNK_AUTH_TOKEN);

  timer.setInterval(2000L, sendSensorAndControl);
}

// ----------------------------------------------------------------------------
// 7. MAIN LOOP
// ----------------------------------------------------------------------------
void loop() {
  if (Blynk.connected()) {
    Blynk.run();
  } else if (millis() - lastBlynkTry > 10000) {
    lastBlynkTry = millis();
    if (WiFi.status() == WL_CONNECTED) {
      Blynk.connect(2000);   // short attempt (max 2 s), then carry on
    }
  }
  timer.run();

  delay(10);   // tiny pause: lets the WiFi stack breathe; short enough not to disturb Blynk
}
