# Trinidad Municipal College Smart Campus Energy Monitor

Each ESP32 Dev Module samples one PZEM-004T V3.0, DHT22, LDR and HC-SR501. It connects directly to Firebase Realtime Database over Wi-Fi. Use a unique device ID for each node. The firmware creates its own anonymous Firebase account.

## Hardware components

The diagrams use the exact GPIO in `include/config.h`.

| Component | Purpose |
| --- | --- |
| ESP32 Dev Module (`esp32dev`, WROOM, 3.3 V logic) | Wi-Fi, sensor readings, and Firebase uploads |
| Pcbfun PZEM-004T-100A-D-P (AC 80–260 V) with 100 A split-core CT | AC voltage, current, power, energy, frequency, and power factor |
| Mean Well HDR-15-5 (110/220 V AC → 5 V DC, 2.4 A DIN-rail) | Regulated isolated 5 V DC power supply |
| 4-channel bidirectional IIC logic level converter (3.3 V ↔ 5 V) | 5 V ↔ 3.3 V translation for PZEM UART (2 channels used) |
| HC-SR501 PIR Motion Sensor (SR501) | Occupancy / motion detection (`GPIO26`) |
| 3-pin Photosensitive Sensor Module (LM393) | Light detection (`GPIO34` — **see AO/DO note below**) |
| DHT22 *(checked by current firmware)* | Temperature & humidity (`GPIO27` — required to avoid Alert LED) |
| 3 LEDs (green, blue, red) + 3× 220–330 Ω resistors | Online (`GPIO18`), Heartbeat (`GPIO19`), Alert (`GPIO23`) |
| Monitoring branch fuse & holder (e.g., 1 A glass fuse) | Protects the AC branch feeding HDR-15-5 and PZEM AC terminals |
| Optional 1000 µF electrolytic capacitor | Smooths 5 V rail dips during Wi-Fi transmit bursts |
| Flame-retardant ABS junction box | Mains-rated enclosure with separate AC and DC compartments |

---

## Wiring and pinout reference

### 1. High-voltage AC side (220–230 V AC) — Keep isolated

> **Only a qualified electrician should work on mains wiring.** De-energize and verify before handling any AC conductor.

| From | To | Notes |
| --- | --- | --- |
| Mains Live (`L`) | Branch fuse (1 A) → **HDR-15-5 `L`** and **PZEM `L`** | Fuse protects the monitoring branch only |
| Mains Neutral (`N`) | **HDR-15-5 `N`** and **PZEM `N`** | Do not swap `L` and `N`; keep AC Neutral separate from DC `GND` |
| Monitored load Live wire (`L`) | Clip **100 A CT clamp** around insulated `L` wire **only** | Do not clamp Neutral or the whole multicore cable |
| CT clamp 2-wire leads | **PZEM CT input** terminals | Connect CT leads to PZEM before energizing AC |

---

### 2. Low-voltage DC power distribution

| Power Rail | Connected To | Voltage |
| --- | --- | --- |
| **HDR-15-5 `+V`** | • ESP32 **`5V` (regulated 5 V input)**<br>• Pcbfun PZEM-004T **`5V` (UART header)**<br>• HC-SR501 PIR **`VCC`**<br>• Logic Level Converter **`HV`** | **5 V DC** |
| **ESP32 `3V3` output** | • Logic Level Converter **`LV`**<br>• 3-pin LM393 LDR module **`VCC`**<br>• DHT22 **`VCC`** *(if installed)* | **3.3 V DC** |
| **HDR-15-5 `-V` (Common GND)** | • ESP32 **`GND`**<br>• Pcbfun PZEM-004T **`GND` (UART header)**<br>• Logic Level Converter **`GND`** (both HV & LV sides)<br>• HC-SR501 PIR **`GND`**<br>• 3-pin LM393 LDR module **`GND`**<br>• DHT22 **`GND`** *(if installed)*<br>• Cathodes (`−`) of all 3 status LEDs | **0 V (DC Ground)** |

*Optional:* Place a **1000 µF electrolytic capacitor** (`+` to 5 V, `−` to GND) close to the ESP32 5 V input to prevent Wi-Fi brownouts.

---

### 3. Signal & sensor connections (Exact `include/config.h` GPIOs)

| Module & Pin | Signal Path | ESP32 GPIO | Code Constant | Notes |
| --- | --- | --- | --- | --- |
| **PZEM-004T `TX`** | `TX` → Converter **`HV1` → `LV1`** | **`GPIO16`** (`RX2`) | `RX_PIN = 16` | Crossed TX → RX through level converter (5 V → 3.3 V) |
| **PZEM-004T `RX`** | `RX` ← Converter **`HV2` ← `LV2`** | **`GPIO17`** (`TX2`) | `TX_PIN = 17` | Crossed RX ← TX through level converter (3.3 V → 5 V) |
| **HC-SR501 PIR `OUT`** | Direct *(verify 3.3 V output)* | **`GPIO26`** | `PIR_PIN = 26` | HC-SR501 outputs 3.3 V logic even when powered at 5 V |
| **3-pin LM393 LDR `DO`** | Direct *(powered at 3.3 V)* | **`GPIO34`** (`ADC1`) | `LDR_PIN = 34` | **Important:** See AO vs DO note below |
| **DHT22 `DATA`** | Direct *(4.7–10 kΩ pull-up to 3.3 V if bare sensor)* | **`GPIO27`** | `DHT_PIN = 27` | Current firmware marks Alert if DHT22 reading is `NaN` |

#### Note on the 3-pin LM393 Photosensitive Sensor Module
- Your current firmware calls `analogRead(34)` with 10-bit resolution (`0–1023`):
  - `Low`: `0–249`
  - `Normal`: `250–549`
  - `Bright`: `550–1023`
- Because a **3-pin LM393 module** usually provides only **`DO` (Digital Out)**, powering it from `3.3 V` keeps `GPIO34` safe, but `analogRead(34)` will jump between near `0` (dark/bright depending on module polarity) and near `1023`. Adjust the onboard blue potentiometer to set the light trigger threshold, or swap to a **4-pin LDR module with an `AO` pin** if you want smooth `Low` / `Normal` / `Bright` readings without changing your code.

---

### 4. Status indicator LEDs

Each LED connects from its ESP32 GPIO → **220–330 Ω resistor** → **LED anode (`+`, longer leg)** → **LED cathode (`−`, shorter leg)** → **common `GND`**.

| LED Color | ESP32 GPIO | Code Constant | Firmware Behavior |
| --- | --- | --- | --- |
| **Green** (Online) | **`GPIO18`** | `ONLINE_PIN = 18` | ON after a successful Firebase upload; OFF if Wi-Fi/Firebase is down or upload fails |
| **Blue** (Heartbeat) | **`GPIO19`** | `HEART_PIN = 19` | Blinks ~120 ms every 1 second while `loop()` is running |
| **Red** (Alert) | **`GPIO23`** | `ALERT_PIN = 23` | ON for threshold violation, invalid PZEM/DHT22 reading, missing secrets, or failed boot restore |

---

### Safety checklist before powering on
1. Keep at least a 2-inch gap / physical barrier between 220 V AC wiring and low-voltage DC wires.
2. Never connect AC Neutral (`N`) to DC Ground (`GND`).
3. Never connect 5 V directly to any ESP32 GPIO or to the `3V3` pin.
4. Do not plug in USB and the HDR-15-5 5 V rail at the same time while flashing/debugging unless your board specifically supports dual power.
5. Double-check `TX → HV1 → LV1 → GPIO16` and `RX ← HV2 ← LV2 ← GPIO17` before energizing the PZEM-004T.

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
- src/firebase/rtdb_client authenticates, retrieves thresholds every 60 seconds and patches /devices/{NODE_ID} about every 10 seconds. All timestamps are Unix seconds. Initial sampling waits for NTP and device restoration or creation. After startup, monitoring continues across Wi-Fi loss. Only current readings are sent on recovery.

### Firebase RTDB paths used by firmware

`{NODE_ID}` is the meter number in `include/secrets.h`. See [rtdb_client.cpp](src/firebase/rtdb_client.cpp) for the database reads and writes.

| RTDB path | Access | Fields |
| --- | --- | --- |
| `/devices/{NODE_ID}` | Read on boot, create only if absent | Restore saved state. Seed inventory from [device_profile.h](include/device_profile.h). |
| `/devices/{NODE_ID}/device_info` | Runtime update | `deviceId`, `firmwareVersion`, `ipAddress`, `macAddress` |
| `/devices/{NODE_ID}/status` | Update | `connection`, `deviceStatus`, `lastSeen`, `rssi` |
| `/devices/{NODE_ID}/realtime_telemetry` | Update | `voltage_V`, `current_A`, `currentPower_kW`, `frequency_Hz`, `powerFactor`, `temperature_C`, `humidity_pct`, `timestamp` |
| `/devices/{NODE_ID}/energy_tracking` | Update | `rawMeterTotal_kWh`, `meterReading_kWh`, `midnightBaseline_kWh`, `todaysEnergy_kWh` |
| `/devices/{NODE_ID}/light_sensor` | Update | `ldrValue`, `lightingStatus` |
| `/devices/{NODE_ID}/occupancy_sensor` | Update | `motionDetected`, `lastMotionTime` |
| `/system_settings/thresholds` | Read only | `lowPowerFactor`, `maxDailyEnergy_kWh`, `maxPower_kW`, `overVoltage_V`, `underVoltage_V`, `unoccupiedWasteMinutes`. The proposed backend uses `offlineTimeout_sec`. |

## Alerts, logs and dashboard

**The ESP32 detects local alerts** and uploads `Alert` or `Normal` to `status/deviceStatus`. It does not write alert history. The diagram shows how a proposed backend and dashboard could extend the campus system. Neither service is included in this firmware project.

```mermaid
flowchart TD
    S["PZEM, DHT22, LDR, PIR"] --> E["ESP32 per meter"]
    E --> L["Local LEDs"]
    E -->|Current readings and status| D[("Firebase RTDB /devices")]
    T["/system_settings/thresholds"] --> E
    D -.->|Read each device| B["Proposed backend / Cloud Functions"]
    T -.-> B
    C["Scheduled checks"] -.-> B
    B -.-> H[("Alert history, hourly and daily logs, reports")]
    D -.-> U["Admin dashboard"]
    H -.-> U
    U -.->|Resolve alert or request report| B
```

Solid arrows show the current firmware’s data flow. Dotted arrows show proposed services. The backend should continue running even when the dashboard is closed.

| Task | Responsible component | Details |
| --- | --- | --- |
| Local detection | ESP32 | Check voltage, power, daily energy, low power factor under load, power use during periods without motion and invalid PZEM or DHT readings. |
| Offline detection | Backend scheduler | Check whether `nowUnix - lastSeen > offlineTimeout_sec`. The sample timeout is 900 seconds. A powered-off node cannot upload a status change, so its last reported status may still be Online. |
| Alert history | Backend | Store `alertMessage`, `alertType`, `deviceId`, `deviceName`, `severity`, `status` and `timestamp` under `/alerts/logs/{pushKey}`. |
| Hourly and daily summaries | Backend | For `/history_records/hourly_logs` and `/history_records/daily_logs`, calculate the change in cumulative kWh over each interval. Never sum successive cumulative readings. Group results by device, building and campus. |
| Reports and audit trail | Backend | Calculate average and peak power. Apply the tariff to energy consumption to estimate costs. Save reports under `/reports` and administrative actions under `/activity_logs`. |
| Review and resolution | Dashboard and backend | Administrators review and resolve alerts in the dashboard. The backend validates each action and records `resolvedBy` and `resolvedAt`. |

### Example alert lifecycle

If the load reaches 21 kW with a 20 kW limit, the Alert LED lights up. The next successful upload sets the device status to `Alert`. The proposed backend should open one **Energy Threshold Exceeded** event per device and alert type. Update the open event while the condition persists to avoid duplicate logs every 10 seconds. Create a new event if the condition clears and returns. Apply the same rule to **Energy Waste Warning** and **Device Offline**.

`deviceStatus` does not identify the cause of an alert. The backend can compare fresh readings with thresholds, but a sensor failure can leave the last valid reading in place. This can make the cause ambiguous. A proposed `/devices/{NODE_ID}/active_alerts` object could expose `overVoltage`, `underVoltage`, `powerExceeded`, `dailyEnergyExceeded`, `lowPowerFactor`, `energyWaste` and `sensorFault`. **The current firmware does not publish these flags.**

## Boot and recovery

Automatic initialization and recovery let the ESP32 resume energy tracking from the last saved reading after a power outage.

### 1. Device startup behavior

At startup, the ESP32 looks up its configured meter number. This example uses `MTR-001`.

```text
ESP32 Power ON
      │
      ▼
Connect Wi-Fi → NTP → Firebase Authentication
      │
      ▼
Read /devices/MTR-001
      │
      ├── Existing record → Restore energy and last motion time
      │                         └── Start monitoring and uploading
      │
      ├── No record → Initialize using firmware configuration
      │                   └── Start monitoring and uploading
      │
      └── Connection or permission error
            └── Retry the read without overwriting saved data
```

On a cold boot, the ESP32 waits for Firebase before uploading. If a read fails, the device ID conflicts with the saved record or `energy_tracking` is incomplete, the node retries every 15 seconds while connected and authenticated. Check the serial monitor if the error persists.

### 2. Configurable device information

Assign each ESP32 a unique meter number in `include/secrets.h`.

```cpp
#define NODE_ID "MTR-001"
```

Edit [device_profile.h](include/device_profile.h) before flashing each board.

```cpp
#define DEVICE_AREA "Building A"
#define DEVICE_LOCATION "Building A - Floor 1"
#define DEVICE_DESCRIPTION "Main energy meter for Building A - Floor 01"
#define DEVICE_SERIAL "SN-EM-001-2026"
#define DEVICE_MODEL "PZEM-004T-100A"
#define DEVICE_MANUFACTURER "Peacefair / Custom ESP32"
#define DEVICE_TYPE "Energy Meter"
#define DEVICE_INSTALLED_DATE ""
#define FIRMWARE_VERSION "v1.1.0"
```

If `DEVICE_INSTALLED_DATE` is blank, the firmware uses the date of the first successful initialization in GMT+8.

**Inventory settings apply only when the node creates its record.** A [conditional create](https://firebase.google.com/docs/reference/rest/database#section-conditional-requests) prevents the node from overwriting a record created concurrently by another client. Administrator edits to the location and description persist across reboots. Regular uploads update only the device ID, IP address, MAC address and firmware version in `device_info`.

For a new record or one containing only inventory data, the first valid PZEM reading sets both the cumulative total and the daily baseline. Daily energy starts at zero.

### 3. Energy recovery example

The sample baseline for `MTR-001` is 1628.80 kWh. This example assumes the meter recorded no additional consumption while the ESP32 was off.

| Scenario | Total kWh | Daily kWh |
| --- | ---: | ---: |
| Before power off | 1727.40 | 98.60 |
| After power on, same day | 1727.40 | 98.60 |
| Additional consumption of 0.50 kWh | 1727.90 | 99.10 |
| First valid reading after midnight | 1727.90 | 0.00 |
| Additional consumption of 1 kWh | 1728.90 | 1.00 |

The last electrical reading’s timestamp determines the saved day. The first valid reading after midnight GMT+8 resets daily consumption to zero while preserving the cumulative total. If an outage spans midnight, the cumulative total includes the full increase, but the firmware cannot accurately split that increase between the two days.

The following example shows `energy_tracking` immediately before the power outage.

```json
{
  "midnightBaseline_kWh": 1628.8,
  "rawMeterTotal_kWh": 1727.4,
  "meterReading_kWh": 1727.4,
  "todaysEnergy_kWh": 98.6
}
```

`meterReading_kWh` stores the physical PZEM counter. `rawMeterTotal_kWh` tracks cumulative energy across meter changes. For older records without `meterReading_kWh`, the firmware uses `rawMeterTotal_kWh` as the previous counter reading.

If the counter drops after a meter reset or replacement, the firmware preserves the saved total and adds subsequent increases from the new reading. Identical consecutive readings add nothing. The firmware never resets the PZEM counter.

### 4. Data protection

| Situation | Firmware behavior |
| --- | --- |
| ESP32 restarted | Restore energy and last motion time from Firebase |
| First installation | Initialize inventory, then energy on the first valid reading |
| Wi-Fi disconnected during operation | Continue sampling and upload current readings on reconnect |
| Firebase read permission denied | Retry without overwriting saved data |
| PZEM disconnected | Preserve electrical readings and timestamp, trigger Alert |
| DHT22 disconnected | Preserve temperature and humidity, trigger Alert |
| Physical meter reset | Preserve accumulated energy |
| Midnight GMT+8 | Reset daily consumption only on the next valid reading |

After an offline reboot, the node recovers from the last successful upload and the physical meter counter once it reconnects. It cannot replay unsent motion events or individual telemetry samples. The idle timer starts from `lastMotionTime` or, if no motion history exists, from the first clock synchronization.

### 5. Verification

The previous PlatformIO build of v1.1.0 used placeholder settings and produced the following results.

- ✅ PlatformIO build successful
- ✅ Verified energy values for all six devices in the sample database
- ✅ Passed compile-time checks for reboot, meter reset and midnight rollover
- ✅ README updated
- ✅ RAM usage — 16.8%
- ⚠️ Flash usage — 99.5% of the default application partition

**Required permissions.** Each node needs read access to its own `/devices/{NODE_ID}` record and write access to initialize it and update the fields listed above. The default firmware partition is nearly full.

Power interruptions and live Firebase recovery have not yet been tested on physical hardware. The firmware cannot recover consumption that the meter never recorded or that a physical reset erased before upload.

## Alert thresholds

Defaults from the sample are 200-245 V, 20 kW maximum, 125 kWh per day, minimum PF 0.85 under load and 31 minutes without motion while drawing power. A violation sets deviceStatus to Alert, otherwise Normal. These are monitoring indicators only. The campus service should infer Offline from lastSeen and offlineTimeout_sec (900 in the sample). The node leaves history_records, alerts, activity_logs, reports and users untouched.

## Commissioning checks

Verify uploaded=1 over serial, a changing lastSeen, preserved inventory fields and plausible units against the meter display. Test light and motion changes, then adjust a threshold on staging and confirm the LED and status after one refresh. Reboot to check baseline persistence. Disconnect Wi-Fi and confirm recovery and a fresh timestamp after reconnecting.


