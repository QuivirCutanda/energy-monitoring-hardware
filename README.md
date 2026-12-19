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

1. Install PlatformIO and Git. In Firebase Authentication enable Anonymous under Sign-in method. Create the matching device in RTDB with its location, area and other inventory fields from the campus schema.
2. After the first boot, copy the Firebase UID printed in the serial monitor. Limit that UID to reading /system_settings/thresholds and writing its own telemetry, status, sensors, energy and four runtime device_info fields. Merge appropriate rules into the existing campus rules. Check for broader inherited permissions. Test with a staging device first.
3. Run `Copy-Item include/secrets.example.h include/secrets.h` once. Fill WIFI_NAME, WIFI_PASSWORD, NODE_ID (e.g. MTR-001), DATABASE_URL (full HTTPS database root without .json) and API_KEY (Firebase Web API key). Keep credentials and compiled firmware private. With blank settings the node lights Alert and skips network activity.
4. From this directory run the following commands.

```powershell
pio run
pio run --target upload
pio device monitor -b 115200
```

On first boot the node signs in anonymously and prints its UID at 115200 baud. Permission errors are expected until the UID is authorized. Bind each device ID to the corresponding UID in [RTDB rules](https://firebase.google.com/docs/database/security/rules-conditions). Checking auth != null alone would allow other anonymous accounts too.

The node stores the refresh token in ESP32 Preferences (namespace firebase, key refresh). Protect the device and flash backups as credentials. A reboot reuses this token. If the account is deleted or revoked, clear that key and provision the new UID. Erasing NVS also removes the energy baseline. Do not clone provisioned flash onto another node.

The pinned [Mobizt Firebase-ESP-Client](https://github.com/mobizt/Firebase-ESP-Client/tree/8671231a7c12ad05e7f29e77a38e149d5f82c9f2) is end-of-life. MobiztRTDB is a short install folder alias for Windows. include/roots.h contains GTS R1-R4 from [Google Trust Services](https://pki.goog/repository/). Review trust anchors when certificates change.

## Firmware and data contract

- src/main.cpp schedules sampling and alert evaluation. src/wifi_manager handles reconnection and RSSI. src/time_manager starts NTP and stores the local day's baseline in ESP32 Preferences.
- src/sensors contains the meter, environment and occupancy drivers. src/indicators drives the heartbeat, successful upload and alert indicators. Blocking network calls can delay heartbeat flashes and PIR polling.
- src/firebase/rtdb_client authenticates, retrieves thresholds every 60 seconds and patches /devices/{NODE_ID} about every 10 seconds. All timestamps are Unix seconds. Initial sampling waits for NTP. After sync, monitoring continues across Wi-Fi loss. Only current readings are sent on recovery.

| Device child | Fields written |
| --- | --- |
| device_info | deviceId, firmwareVersion, ipAddress, macAddress |
| realtime_telemetry | voltage_V, current_A, currentPower_kW, frequency_Hz, powerFactor, temperature_C, humidity_pct, timestamp |
| energy_tracking | rawMeterTotal_kWh, midnightBaseline_kWh, todaysEnergy_kWh |
| light_sensor | ldrValue, lightingStatus |
| occupancy_sensor | motionDetected, lastMotionTime |
| status | connection, deviceStatus, lastSeen, rssi |

The baseline is the first valid cumulative kWh reading on each GMT+8 date. A same-day restart restores it. A reading below the baseline starts a new baseline. Initial installation or downtime across midnight leaves earlier consumption unmeasured for that day. The meter counter is never reset.

A failed meter read preserves the previous electrical values and timestamp. A failed DHT read clears temperature and humidity. Both trigger Alert. lastMotionTime changes only on detected motion. The idle timer starts at boot after clock sync.

Defaults from the sample are 200-245 V, 20 kW maximum, 125 kWh per day, minimum PF 0.85 under load and 31 minutes without motion while drawing power. A violation sets deviceStatus to Alert, otherwise Normal. These are monitoring indicators only. The campus service should infer Offline from lastSeen and offlineTimeout_sec (900 in the sample). The node leaves history_records, alerts, activity_logs, reports and users untouched.

## Commissioning checks

Verify uploaded=1 over serial, a changing lastSeen, preserved inventory fields and plausible units against the meter display. Test light and motion changes, then adjust a threshold on staging and confirm the LED and status after one refresh. Reboot to check baseline persistence. Disconnect Wi-Fi and confirm recovery and a fresh timestamp after reconnecting.

