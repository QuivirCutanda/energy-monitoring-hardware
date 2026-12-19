# Trinidad Municipal College Smart Campus Energy Monitor

Each ESP32 Dev Module samples one PZEM-004T V3.0, DHT22, LDR and HC-SR501. It connects directly to Firebase Realtime Database over Wi-Fi. Use a unique device ID for each node. The firmware creates its own anonymous Firebase account.

## Hardware components

The diagrams use the GPIO assignments in [include/config.h](include/config.h). Check the pin labels on your board and modules before wiring. Each node uses the following parts.

| Component | Purpose |
| --- | --- |
| ESP32 Dev Module (`esp32dev`, WROOM, 3.3 V logic) | Wi-Fi, sensor readings and Firebase uploads |
| PZEM-004T V3.0 (Pcbfun PZEM-004T-100A-D-P) with 100 A split-core current transformer (CT) | AC voltage, current, power, energy, frequency and power factor |
| [Mean Well HDR-15-5](https://www.meanwell.com/Upload/PDF/HDR-15/HDR-15-SPEC.PDF) | DIN-rail supply, 5 V DC, 2.4 A |
| 4-channel bidirectional level converter | Two channels for 5 V ↔ 3.3 V UART signals |
| DHT22, LDR module with analog output and HC-SR501 PIR | Temperature, humidity, light and motion |
| 3 LEDs (green, blue and red) and 3 resistors | One 220–330 Ω series resistor per LED |
| Monitoring branch fuse and holder | Have an electrician verify the proposed 1 A glass fuse, voltage rating, breaking capacity and response to startup current. |
| Optional 1000 µF electrolytic capacitor | Helps reduce voltage dips on the 5 V rail if compatible with the supply and board. |
| Flame-retardant ABS junction box | Use a mains-rated enclosure with separate AC and low-voltage compartments. |

## Wiring and pinout reference

### Core energy monitor connection diagram

This overview shows one ESP32-WROOM development board, one PZEM-004T V3.0 with an external CT, one HDR-15-5 and a UART level converter. **Have a qualified electrician verify the exact meter variant, protection and terminal markings before installation.** The diagram identifies connections by label, not physical pin position.

```text
AC SIDE                                      MONITORED LOAD
Protected live ─────┬────── (CT around L only) ────── Load L
                    │               └── CT lead pair → PZEM CT input
                    └── Branch protection ──┬──────── HDR-15-5 L
                                            └──────── PZEM AC L
Neutral ────────────┬──────────────────────────────── Load N
                    ├──────────────────────────────── HDR-15-5 N
                    └──────────────────────────────── PZEM AC N

══════════════ Keep mains and low-voltage wiring separate ══════════════

DC POWER            ESP32 board       PZEM UART       Level converter
HDR-15-5 +V (5 V) ─┬─ 5V input
                   ├────────────────── 5V
                   └────────────────────────────────── HV
                      3V3 output ───────────────────── LV
HDR-15-5 −V (0 V) ─┬─ GND
                   ├────────────────── GND
                   └────────────────────────────────── GND (both sides)

SERIAL DATA         ESP32 board       Level converter      PZEM UART
Receive at ESP32    GPIO16 RX2 ◄──── LV1 ◄── HV1 ◄──────── TX
Send from ESP32     GPIO17 TX2 ────► LV2 ──► HV2 ────────► RX

NETWORK             ESP32 ── Wi-Fi ──► Firebase RTDB /devices/{NODE_ID}
```

**The PZEM needs both power connections.** Its AC terminals power the measuring circuit and sense the monitored voltage. The [5 V and GND pins](https://github.com/mandulaj/PZEM-004T-v30#troubleshooting) power the UART interface. Keep DC ground separate from AC neutral. The CT clips around the insulated load conductor without cutting it.

For two nodes, repeat the ESP32, converter and PZEM connections for each meter. Give each board a unique `NODE_ID` and keep the UART pairs separate. Share the [HDR-15-5](https://www.meanwell.com/Upload/PDF/HDR-15/HDR-15-SPEC.PDF) only after verifying the combined peak demand, voltage drop and installation conditions against its 5 V, 2.4 A rating.

The diagram omits the room sensors and LEDs for clarity. The current firmware still checks the DHT22, so a missing DHT22 triggers an alert even when the meter works.

### 1. AC power and CT placement

**Only a qualified electrician should work on the mains circuit.** This conceptual diagram shows a single-phase 220–230 V AC supply. Isolate the supply and verify that the circuit is de-energized before handling wiring. Follow the terminal diagram for the exact PZEM model and the local electrical code.

```text
AC SIDE — protected distribution circuit

Live (L) ────┬──── [CT around this insulated conductor] ── Load L
             │
             └──── [monitoring branch protection] ─┬──── HDR-15-5 L
                                                   └──── PZEM AC L
Neutral (N) ─┬─────────────────────────────────────────── Load N
             ├────────────────────────────────────────── HDR-15-5 N
             └────────────────────────────────────────── PZEM AC N

CT leads ─────────────────────────────────────────────── PZEM CT input
```

Clamp the CT around **one insulated live conductor feeding the load**. Keep the neutral outside the clamp. Never clamp the entire multicore cable. Connect only the CT leads to the meter’s CT input before energizing the circuit. The monitoring branch fuse carries only the monitoring equipment’s current. See the [CT installation guide](https://docs.openenergymonitor.org/electricity-monitoring/ct-sensors/installation.html).

### 2. Low-voltage power diagram

```text
HDR-15-5 +V (5 V) ─┬── ESP32 5V input*
                   ├── PZEM UART 5V
                   ├── HC-SR501 VCC
                   └── Level converter HV

ESP32 3V3 ─────────┬── Level converter LV
                   ├── DHT22 VCC
                   └── LDR module VCC (3.3 V compatible)

HDR-15-5 -V (0 V) ─┬── ESP32 GND
                   ├── PZEM UART GND
                   ├── Converter GND and sensor grounds
                   └── LED cathodes

Optional near ESP32:  5 V ── (+ 1000 µF −) ── GND
```

\* Use the designated regulated 5 V input. Check the board schematic before using a pin labeled VIN. The common ground shown here serves only the low-voltage circuit. Never connect it to AC neutral.

### 3. Sensor and LED connection diagram

```text
PZEM UART (5 V)       Level converter        ESP32 (3.3 V)
 TX ────────────────► HV1 ─────► LV1 ──────► GPIO16 RX2
 RX ◄──────────────── HV2 ◄───── LV2 ◄────── GPIO17 TX2

DHT22 DATA ◄───────────────────────────────► GPIO27
HC-SR501 OUT (verify 3.3 V) ───────────────► GPIO26
LDR module AO (0–3.3 V) ──────────────────► GPIO34 ADC1

ESP32 GPIO18 ── 330 Ω ──►| Online (green)   ── GND
ESP32 GPIO19 ── 330 Ω ──►| Heartbeat (blue) ── GND
ESP32 GPIO23 ── 330 Ω ──►| Alert (red)      ── GND
```

| Module | GPIO | Connection check |
| --- | --- | --- |
| PZEM TX / RX | 16 / 17 | Cross TX to RX through the converter. The [PZEM UART interface](https://github.com/mandulaj/PZEM-004T-v30) uses a separate supply from the AC measuring circuit. |
| DHT22 DATA | 27 | Add a 4.7–10 kΩ pull-up to 3.3 V if absent on the module. |
| PIR OUT | 26 | Direct only for a verified 3.3 V logic output. Use a compatible translator for a higher output. |
| LDR AO | 34 | Use **AO**, not DO. The firmware reads a 10-bit analog value. A digital-only module needs a different driver. |

For a bare LDR, wire the divider as `3V3 → LDR → GPIO34 → 10 kΩ → GND`. The reading should rise as the room gets brighter. Check the module’s output polarity and calibrate `LOW_LIGHT` and `BRIGHT_LIGHT`. Default ranges are Low (0–249), Normal (250–549) and Bright (550–1023).

### 4. Status indicator LEDs

| LED | Color | GPIO | Behavior in [status_leds.cpp](src/indicators/status_leds.cpp) and [main.cpp](src/main.cpp) |
| --- | --- | --- | --- |
| Online | Green | 18 | Turns on after a successful upload and off when the connection is unavailable or an upload fails. |
| Heartbeat | Blue | 19 | Flashes for about 120 ms each second while the main loop runs. Network calls can delay flashes. A flash does not confirm an upload. |
| Alert | Red | 23 | Lights up for a threshold violation, invalid PZEM or DHT reading, incomplete configuration or failed startup recovery. Wi-Fi loss alone does not trigger it. |

### Safety notes

- Use physical barriers and separate routes for AC and low-voltage wiring. Have an electrician verify clearances, insulation, enclosure suitability and circuit protection. Never use a breadboard for mains wiring.
- Never apply 5 V to ESP32 GPIOs or the 3V3 pin. Do not power the [ESP32-DevKitC](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html#power-supply-options) from USB and an external supply at the same time.
- If you install a capacitor, check its polarity, voltage rating and the allowable capacitive load. If brownouts occur, measure the 5 V rail during Wi-Fi transmission.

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


