==============================================================================
AEROSENSE IoT
Automated Hostel Ventilation and Presence Control System
==============================================================================

1. OVERVIEW
-----------
AeroSense IoT is an ESP32-based system that switches a fan automatically when
a room is both occupied and warm. It also sends live temperature, humidity and
motion data to a Blynk IoT dashboard, where the fan can be switched on
manually from a phone or web browser.

The fan logic runs on the ESP32 itself, so the system keeps working even if
the WiFi or internet connection is lost.


2. FEATURES
-----------
- Automatic fan control: ON when motion is detected AND the temperature is
  at or above the limit (default 28 C).
- Live dashboard: temperature, humidity and motion shown in Blynk.
- Manual fan switch on the dashboard (forces the fan ON).
- Works offline: sensor reading and fan control continue without WiFi.
- Hold time: the fan stays on for 60 seconds after the last motion, so it
  does not switch on and off when a person sits still.
- Temperature gap (hysteresis): fan starts at 28 C and stops below 27 C, so
  the relay does not flicker around the limit.
- PIR warm-up: motion is ignored for the first 30 seconds after power-up.
- Fail-safe: if the DHT11 sensor fails, the fan only runs if the manual
  switch is ON.
- Message rate limit: data is sent to Blynk at most once per second, which
  prevents flood errors.
- Automatic WiFi and Blynk reconnection without freezing the fan logic.


3. HARDWARE REQUIRED
--------------------
- ESP32 DevKit board
- DHT11 temperature and humidity sensor
- HC-SR501 PIR motion sensor
- 5V relay module
- Fan (or other load) to be switched by the relay
- Jumper wires, USB cable and a suitable power supply


4. WIRING
---------
  DHT11
    VCC  -> 3.3V
    DATA -> GPIO 4
    GND  -> GND
    (a bare 3-pin sensor may need a 10k resistor between DATA and VCC)

  HC-SR501 PIR
    VCC  -> 5V (VIN)
    OUT  -> GPIO 13
    GND  -> GND

  Relay module
    VCC  -> 5V (VIN)
    IN   -> GPIO 26
    GND  -> GND

  Fan (load side of the relay)
    Connect the load through COM and NO (normally open).
    Do not use NC, or the fan will run when the relay is off.

  All grounds must be connected together.

  WARNING: if the load is mains-powered, take great care. Use proper
  insulation and enclosures, and have it checked by a qualified person.
  For testing, use a low-voltage DC fan or an LED.


5. SOFTWARE REQUIRED
--------------------
- Arduino IDE with the "esp32 by Espressif Systems" board package installed
- Libraries (install from the Library Manager):
    * Blynk
    * DHT sensor library (Adafruit)
    * Adafruit Unified Sensor


6. BLYNK DASHBOARD SETUP
------------------------
1. Create a free account at blynk.cloud.
2. Create a template named "AeroSense IoT" (hardware: ESP32, connection: WiFi).
3. Add these datastreams to the template:

     Virtual Pin | Name         | Type    | Range / Unit
     ------------+--------------+---------+-----------------
     V0          | Temperature  | Double  | 0 to 50, deg C
     V1          | Humidity     | Double  | 0 to 100, %
     V2          | Motion       | Integer | 0 to 1
     V3          | Fan Control  | Integer | 0 to 1

4. Build the dashboard:
     V0  -> Gauge or chart (temperature)
     V1  -> Gauge or chart (humidity)
     V2  -> LED widget (motion)
     V3  -> Switch (fan control)
5. Create a device from the template. Copy the Template ID, Template Name
   and Auth Token.


7. INSTALLATION AND USE
-----------------------
1. Put AeroSense_IoT.ino inside a folder named AeroSense_IoT (the folder name
   must match the file name) and open it in the Arduino IDE.
2. Replace the placeholders at the top of the file:
     BLYNK_TEMPLATE_ID    your template ID
     BLYNK_TEMPLATE_NAME  your template name
     BLYNK_AUTH_TOKEN     your device auth token
     ssid                 your WiFi name (2.4 GHz network only)
     pass                 your WiFi password
3. Select your board (for example "ESP32 Dev Module") and the correct port.
4. Upload the sketch. If the upload stalls at "Connecting...", hold the BOOT
   button on the board until it starts.
5. Open the Serial Monitor at 115200 baud to watch the status.


8. SETTINGS YOU CAN CHANGE
--------------------------
  TEMP_ON            28.0   fan allowed at or above this temperature (deg C)
  TEMP_OFF           27.0   fan stops below this temperature (deg C)
  HOLD_MS            60000  fan stays on this long after the last motion (ms)
  PIR_WARMUP         30000  motion ignored this long after power-up (ms)
  CLOUD_MIN_GAP      1000   minimum time between Blynk uploads (ms)
  RELAY_ACTIVE_HIGH  true   set to false if your relay turns ON with LOW

  Pin numbers: DHTPIN (4), PIR_PIN (13), RELAY_PIN (26)


9. HOW IT WORKS
---------------
Every 2 seconds the ESP32:
  1. Reads temperature and humidity from the DHT11.
  2. Reads the PIR sensor and updates the "last motion" time.
  3. Sends the readings to Blynk (if connected, at most once per second).
  4. Decides whether the fan should run:

       Fan ON  =  manual switch (V3) is ON
                  OR (someone is present AND temperature is high)

  5. Drives the relay and prints a status line to the Serial Monitor.

Example Serial Monitor line:
  Temp: 29.0 C | Hum: 60.0 % | Motion: 1 | Present: 1 | Manual: 0 | Fan: ON |
  WiFi: yes | Blynk: yes


10. TROUBLESHOOTING
-------------------
- Does not connect to WiFi: the ESP32 supports 2.4 GHz only. Check the name
  and password (they are case-sensitive). Networks with a login page do not
  work; use a phone hotspot instead.
- "Invalid auth token": the token does not match the device. Check that the
  template ID, name and token all come from the same Blynk device.
- Relay works backwards: set RELAY_ACTIVE_HIGH to false.
- Relay does not click: power it from 5V (VIN), not 3.3V, and connect GND.
- Fan stays on after motion stops: this can be the 60 second hold time, the
  PIR's own delay knob (turn the time knob fully counter-clockwise), the
  dashboard switch being ON, or the load being wired to NC instead of NO.
- Board keeps resetting: usually a power problem (brownout). Use a good USB
  cable or port.
- "Failed to read DHT11": check the sensor wiring and the pull-up resistor.


11. SECURITY NOTE
-----------------
Never share your Blynk auth token or WiFi password in public places, reports
or screenshots. Anyone with the token can control your device. If a token is
exposed, regenerate it in the Blynk console and update the sketch.


12. FILES
---------
  AeroSense_IoT.ino   the Arduino sketch
  README.txt          this file
