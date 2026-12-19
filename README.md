# Trinidad Municipal College Smart Campus Energy Monitor

Each ESP32 Dev Module samples one PZEM-004T V3.0, DHT22, LDR and HC-SR501. It connects directly to Firebase Realtime Database over Wi-Fi. Use a unique device ID for each node. The firmware creates its own anonymous Firebase account.

## Hardware

These are proposed GPIO assignments for an ESP32-WROOM Dev Module. Confirm the board pinout and change include/config.h before wiring if needed. Disconnect power before wiring. Have a qualified electrician install the AC meter and current transformer in accordance with the exact meter manual and local requirements. Keep mains wiring off breadboards and isolated from accessible low-voltage circuitry.

| Connection | ESP32 GPIO | Low-voltage wiring |
| --- | --- | --- |
| PZEM UART TX | 16 (RX2) | Use a UART level translator between the 5 V interface and 3.3 V ESP32 |
| PZEM UART RX | 17 (TX2) | Translate in the opposite direction. Use the interface supply specified by the meter |
| DHT22 data | 27 | 3.3 V supply, 4.7-10 kOhm pull-up to 3.3 V if absent on module |
| LDR divider | 34 (ADC1) | 3.3 V to LDR to GPIO34 to 10 kOhm to ground |
| HC-SR501 OUT | 26 | Supply per module specification. Verify output is 3.3 V compatible |
| Online, heartbeat, alert | 18, 19, 23 | Each GPIO to its own 330 ohm resistor and LED anode, cathode to ground |

Use a common logic ground on the ESP32 side. Never apply 5 V to ESP32 GPIOs. For the LDR, brighter light should raise the 10-bit ADC value. Calibrate LOW_LIGHT and BRIGHT_LIGHT in the actual room. Defaults are Low below 250, Normal at 250-549 and Bright from 550.

## Provision one node

1. Install PlatformIO and Git. In Firebase Authentication enable Anonymous under Sign-in method. Set the unique meter number in NODE_ID in include/secrets.h. Edit include/device_profile.h before flashing each board. Its example values match MTR-001. Change the area, location, description, serial number, model, manufacturer and type for your installation. Leave DEVICE_INSTALLED_DATE blank for the first connected boot date in GMT+8.
2. After the first boot, copy the Firebase UID printed in the serial monitor. Allow that UID to read /system_settings/thresholds and its own /devices/{NODE_ID} record. Allow initial creation of device_info when the record is absent, then updates to its own telemetry, status, sensors, energy (including meterReading_kWh) and the four runtime device_info fields. Assign only one writer per meter number. Merge appropriate rules into the existing campus rules. Check for broader inherited permissions. Test with a staging device first.
3. Run `Copy-Item include/secrets.example.h include/secrets.h` once. Fill WIFI_NAME, WIFI_PASSWORD, NODE_ID (e.g. MTR-001), DATABASE_URL (full HTTPS database root without .json) and API_KEY (Firebase Web API key). Keep credentials and compiled firmware private. With blank settings the node lights Alert and skips network activity.
4. From this directory run the following commands.

```powershell
pio run
pio run --target upload
pio device monitor -b 115200
```

On first boot the node signs in anonymously and prints its UID at 115200 baud. Permission errors are expected until the UID is authorized. Bind each device ID to the corresponding UID in [RTDB rules](https://firebase.google.com/docs/database/security/rules-conditions). Checking auth != null alone would allow other anonymous accounts too.

The node stores the refresh token in ESP32 Preferences (namespace firebase, key refresh). Protect the device and flash backups as credentials. A reboot reuses this token. If the account is deleted or revoked, clear that key and provision the new UID. Erasing NVS requires authorizing a new UID to restore the same device record. Do not clone provisioned flash onto another node.

The pinned [Mobizt Firebase-ESP-Client](https://github.com/mobizt/Firebase-ESP-Client/tree/8671231a7c12ad05e7f29e77a38e149d5f82c9f2) is end-of-life. MobiztRTDB is a short install folder alias for Windows. include/roots.h contains GTS R1-R4 from [Google Trust Services](https://pki.goog/repository/). Review trust anchors when certificates change.

## Firmware and data contract

- src/main.cpp schedules sampling and alert evaluation. src/wifi_manager handles reconnection and RSSI. src/time_manager starts NTP and calculates daily and cumulative energy in integer Wh.
- src/sensors contains the meter, environment and occupancy drivers. src/indicators drives the heartbeat, successful upload and alert indicators. Blocking network calls can delay heartbeat flashes and PIR polling.
- src/firebase/rtdb_client authenticates, retrieves thresholds every 60 seconds and patches /devices/{NODE_ID} about every 10 seconds. All timestamps are Unix seconds. Initial sampling waits for NTP. After sync, monitoring continues across Wi-Fi loss. Only current readings are sent on recovery.

| Device child | Fields written |
| --- | --- |
| device_info | deviceId, firmwareVersion, ipAddress, macAddress |
| realtime_telemetry | voltage_V, current_A, currentPower_kW, frequency_Hz, powerFactor, temperature_C, humidity_pct, timestamp |
| energy_tracking | rawMeterTotal_kWh, meterReading_kWh, midnightBaseline_kWh, todaysEnergy_kWh |
| light_sensor | ldrValue, lightingStatus |
| occupancy_sensor | motionDetected, lastMotionTime |
| status | connection, deviceStatus, lastSeen, rssi |

## Boot and recovery

- Every boot waits for NTP and an authenticated read of /devices/{NODE_ID}. Read errors, conflicting IDs and incomplete energy records pause uploads and trigger retries every 15 seconds. Check the serial monitor and rules if the node stays in this state.
- Only an absent record triggers a [conditional create](https://firebase.google.com/docs/reference/rest/database#section-conditional-requests). The device writes inventory first. The first valid meter reading initializes both the cumulative total and the daily baseline. A device with inventory only follows the same first-sample path. Existing inventory is preserved except for the four runtime fields listed above.
- The last electrical timestamp determines the saved GMT+8 day. With a saved total of 1727.4 and baseline of 1628.8 kWh, a same-day reboot at 1727.9 kWh yields 99.1 kWh today. Repeated reads of the same counter add nothing.
- rawMeterTotal_kWh is the continuous total. The additional meterReading_kWh stores the actual PZEM counter. For older records the previous counter defaults to rawMeterTotal_kWh. If the counter drops, the firmware holds the saved cumulative total and counts subsequent increments from the lower reading. Energy between the last saved reading and a physical reset cannot be recovered.
- At the first valid sample on a new GMT+8 day, only the daily amount restarts at zero. An outage spanning midnight cannot be split accurately between dates. The full counter increment is included in the cumulative total. The firmware never resets the hardware counter.
- A cold boot without Firebase waits for restoration. After startup the node can keep sampling offline. An outage followed by a reboot recovers from the last successful upload and the physical counter. Unsaved motion events and individual telemetry samples are not replayed.

A failed meter read preserves the previous electrical values and timestamp. A failed DHT read preserves the last temperature and humidity. Both trigger Alert. lastMotionTime changes only on detected motion. The idle timer uses the last recorded motion or the boot time after clock sync if there is no motion history.

Defaults from the sample are 200-245 V, 20 kW maximum, 125 kWh per day, minimum PF 0.85 under load and 31 minutes without motion while drawing power. A violation sets deviceStatus to Alert, otherwise Normal. These are monitoring indicators only. The campus service should infer Offline from lastSeen and offlineTimeout_sec (900 in the sample). The node leaves history_records, alerts, activity_logs, reports and users untouched.

## Commissioning checks

Verify uploaded=1 over serial, a changing lastSeen, preserved inventory fields and plausible units against the meter display. Test light and motion changes, then adjust a threshold on staging and confirm the LED and status after one refresh. Reboot to check baseline persistence. Disconnect Wi-Fi and confirm recovery and a fresh timestamp after reconnecting.


