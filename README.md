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

Sa **automatic device initialization at data recovery**, nagpapatuloy ang accumulated energy mula sa huling na-save na reading kahit mawalan ng power ang ESP32.

### 1. Device startup behavior

Sa bawat power-on, ginagamit ng ESP32 ang naka-configure na device number. Halimbawa ang `MTR-001` sa flow na ito.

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

Kapag walang Firebase connection sa cold boot, maghihintay ang ESP32 bago mag-upload. Kapag pumalya ang read, hindi tugma ang device ID, o kulang ang laman ng `energy_tracking`, susubok ulit ito kada 15 segundo habang konektado at authenticated. Tingnan ang Serial Monitor kung patuloy ang error.

### 2. Configurable device information

Itakda sa `include/secrets.h` ang natatanging device number ng bawat ESP32.

```cpp
#define NODE_ID "MTR-001"
```

I-edit ang [device_profile.h](include/device_profile.h) bago i-flash ang bawat board.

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

Kapag blank ang `DEVICE_INSTALLED_DATE`, gagamitin ang petsa sa GMT+8 ng unang matagumpay na initialization.

**Sa unang paggawa lang ng record ginagamit ang inventory settings.** Gumagamit ang firmware ng [conditional create](https://firebase.google.com/docs/reference/rest/database#section-conditional-requests) para hindi mapatungan ang record na kasabay nitong ginawa ng ibang client. Mananatili ang location at description na binago ng administrator. Sa regular na upload, ang ina-update lang sa `device_info` ay device ID, IP address, MAC address at firmware version.

Kapag bago ang record o inventory pa lang ang laman, ang unang valid na PZEM reading ang magiging cumulative total at daily baseline. Magsisimula sa zero ang daily kWh.

### 3. Energy recovery example

Sa sample na `MTR-001`, 1628.80 kWh ang baseline. Sa halimbawang ito, walang nadagdag sa meter habang patay ang ESP32.

| Scenario | Total kWh | Daily kWh |
| --- | ---: | ---: |
| Before power off | 1727.40 | 98.60 |
| After power on, same day | 1727.40 | 98.60 |
| Additional consumption of 0.50 kWh | 1727.90 | 99.10 |
| First valid reading after midnight | 1727.90 | 0.00 |
| Additional consumption of 1 kWh | 1728.90 | 1.00 |

Ang timestamp ng huling electrical reading ang batayan ng saved day. Sa unang valid reading pagkatapos ng midnight GMT+8, daily consumption lang ang magsisimula ulit sa zero. Kapag tumawid ng midnight ang outage, kasama sa cumulative total ang buong nadagdag sa counter, pero hindi na matitiyak kung magkano ang konsumo sa bawat araw.

Halimbawa ng `energy_tracking` bago mawalan ng power ang ESP32.

```json
{
  "midnightBaseline_kWh": 1628.8,
  "rawMeterTotal_kWh": 1727.4,
  "meterReading_kWh": 1727.4,
  "todaysEnergy_kWh": 98.6
}
```

Ang `meterReading_kWh` ang aktuwal na PZEM counter. Ang `rawMeterTotal_kWh` ang nagpapatuloy na cumulative total. Kung wala pang `meterReading_kWh` sa lumang seed, gagamitin muna ang `rawMeterTotal_kWh` bilang dating counter.

Kapag bumaba ang counter dahil sa reset o pagpapalit ng meter, pananatilihin ng firmware ang saved total at idaragdag ang mga susunod na pagtaas mula sa bagong reading. Walang madadagdag kapag pareho ang sunod na readings. Hindi nire-reset ng firmware ang PZEM counter.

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

Kapag nag-reboot habang offline, gagamitin ang huling matagumpay na upload at ang physical counter sa recovery. Hindi mare-replay ang mga hindi na-upload na motion event at indibidwal na telemetry sample. Ang idle timer ay mula sa `lastMotionTime`, o mula sa unang clock sync kung walang motion history.

### 5. Verification

Mga resulta ng naunang PlatformIO build ng v1.1.0 gamit ang dummy settings.

- ✅ PlatformIO build successful
- ✅ Na-check ang energy values ng anim na device sa sample seed
- ✅ Pumasa ang compile-time checks para sa reboot, meter reset at midnight rollover
- ✅ README updated
- ✅ RAM usage — 16.8%
- ⚠️ Flash usage — 99.5% ng default application partition

**Mahalaga:** Kailangan ng device ng read access sa sarili nitong `/devices/{NODE_ID}` at write access para sa initialization at mga field na ina-update nito. Halos puno na ang default firmware partition.

Hindi pa nasusubukan sa aktuwal na hardware ang power interruption at live Firebase recovery. Hindi mababawi ang konsumo na hindi naitala ng meter o nawala sa physical reset bago ma-save.

## Alert thresholds

Defaults from the sample are 200-245 V, 20 kW maximum, 125 kWh per day, minimum PF 0.85 under load and 31 minutes without motion while drawing power. A violation sets deviceStatus to Alert, otherwise Normal. These are monitoring indicators only. The campus service should infer Offline from lastSeen and offlineTimeout_sec (900 in the sample). The node leaves history_records, alerts, activity_logs, reports and users untouched.

## Commissioning checks

Verify uploaded=1 over serial, a changing lastSeen, preserved inventory fields and plausible units against the meter display. Test light and motion changes, then adjust a threshold on staging and confirm the LED and status after one refresh. Reboot to check baseline persistence. Disconnect Wi-Fi and confirm recovery and a fresh timestamp after reconnecting.


