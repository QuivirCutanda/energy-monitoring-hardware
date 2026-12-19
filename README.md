# Trinidad Municipal College Smart Campus Energy Monitor

Each ESP32 Dev Module samples one PZEM-004T V3.0, DHT22, LDR and HC-SR501. It connects directly to Firebase Realtime Database over Wi-Fi. Use a unique device ID for each node. The firmware creates its own anonymous Firebase account.

## Hardware components

Ito ang proposed parts list para sa isang node. Ang [include/config.h](include/config.h) ang batayan ng GPIO numbers sa diagram. I-check ang pin labels ng aktuwal na ESP32 board at ng bawat module bago ikabit.

| Component | Gamit |
| --- | --- |
| ESP32 Dev Module (`esp32dev`, WROOM, 3.3 V logic) | Wi-Fi, sensor readings at Firebase uploads |
| PZEM-004T V3.0 (Pcbfun PZEM-004T-100A-D-P) at 100 A split-core CT | AC voltage, current, power, energy, frequency at power factor |
| [Mean Well HDR-15-5](https://www.meanwell.com/Upload/PDF/HDR-15/HDR-15-SPEC.PDF) | DIN-rail supply, 5 V DC, 2.4 A |
| 4-channel bidirectional level converter | Dalawang channel na compatible sa 5 V ↔ 3.3 V UART |
| DHT22, LDR module na may analog output, HC-SR501 PIR | Temperature, humidity, light level at motion |
| 3 LEDs (green, blue, red) at 3 resistors | Isang 220–330 Ω series resistor bawat LED |
| Fuse at holder para sa monitoring branch | Ipa-verify ang proposed 1 A glass fuse, voltage rating, breaking capacity at response sa startup current |
| Optional 1000 µF electrolytic capacitor | Para sa voltage dips sa 5 V rail, kung angkop sa supply at board |
| Flame-retardant ABS junction box | Gumamit ng enclosure na angkop sa mains at may hiwalay na AC at low-voltage compartments |

## Wiring and pinout reference

### 1. AC power and CT placement

**Para sa kwalipikadong electrician ang mains section.** Conceptual diagram ito para sa single-phase 220–230 V AC. I-isolate ang supply at i-verify na walang boltahe bago humawak ng wiring. Sundin ang terminal diagram ng eksaktong PZEM variant at ang local electrical code.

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

Ang CT ay nakapalibot sa **isang insulated live conductor papunta sa load**. Huwag isama ang neutral o ang buong multi-core cable. Ang CT leads lang ang papunta sa CT input. Ikabit muna ang CT sa meter bago i-energize. Ang fuse sa monitoring branch ay hindi dinadaanan ng buong load. Tingnan ang [CT installation guide](https://docs.openenergymonitor.org/electricity-monitoring/ct-sensors/installation.html).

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

\* Gamitin lang ang pin na aprubado ng board para sa regulated 5 V input. I-check ang board schematic bago gamitin ang pin na may label na VIN. Ang common GND dito ay para lang sa low-voltage side. Huwag ikabit sa AC neutral.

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

Para sa bare LDR, gamitin ang divider na `3V3 → LDR → GPIO34 → 10 kΩ → GND` sa halip ng module. Dapat tumaas ang reading kapag mas maliwanag. I-check ang polarity ng module at i-calibrate ang `LOW_LIGHT` at `BRIGHT_LIGHT`. Ang defaults ay Low sa 0–249, Normal sa 250–549 at Bright sa 550–1023.

### 4. Status indicator LEDs

| LED | Kulay | GPIO | Aktuwal na behavior sa [status_leds.cpp](src/indicators/status_leds.cpp) at [main.cpp](src/main.cpp) |
| --- | --- | --- | --- |
| Online | Green (berde) | 18 | ON pagkatapos ng successful upload. OFF kapag hindi ready ang connection o pumalya ang upload. |
| Heartbeat | Blue (asul) | 19 | Target na 120 ms ON kada segundo habang tumatakbo ang loop. Puwedeng maantala ng network calls. Hindi ito upload confirmation. |
| Alert | Red (pula) | 23 | ON sa threshold violation, invalid PZEM/DHT reading, kulang na configuration o failed startup restore. Hindi sapat ang pagkawala ng Wi-Fi para mag-trigger nito. |

### Safety notes

- Gumamit ng physical barriers at magkahiwalay na ruta para sa AC at low-voltage wiring. Ipa-verify ang clearance, insulation, enclosure at proteksyon sa electrician. Huwag gumamit ng breadboard para sa mains.
- Huwag magpasok ng 5 V sa ESP32 GPIO o 3V3. Huwag pagsabayin ang USB power at external supply sa [ESP32-DevKitC](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html#power-supply-options).
- Kung gagamit ng capacitor, i-check ang polarity, voltage rating at allowable capacitive load. Sukatin ang 5 V rail habang nagta-transmit ang Wi-Fi kung may brownout.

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

Ang `{NODE_ID}` ay ang meter number sa `include/secrets.h`. Nasa [rtdb_client.cpp](src/firebase/rtdb_client.cpp) ang aktuwal na reads at writes.

| RTDB path | Access | Fields |
| --- | --- | --- |
| `/devices/{NODE_ID}` | Read on boot, create only if absent | Restore saved state. Seed inventory from [device_profile.h](include/device_profile.h). |
| `/devices/{NODE_ID}/device_info` | Runtime update | `deviceId`, `firmwareVersion`, `ipAddress`, `macAddress` |
| `/devices/{NODE_ID}/status` | Update | `connection`, `deviceStatus`, `lastSeen`, `rssi` |
| `/devices/{NODE_ID}/realtime_telemetry` | Update | `voltage_V`, `current_A`, `currentPower_kW`, `frequency_Hz`, `powerFactor`, `temperature_C`, `humidity_pct`, `timestamp` |
| `/devices/{NODE_ID}/energy_tracking` | Update | `rawMeterTotal_kWh`, `meterReading_kWh`, `midnightBaseline_kWh`, `todaysEnergy_kWh` |
| `/devices/{NODE_ID}/light_sensor` | Update | `ldrValue`, `lightingStatus` |
| `/devices/{NODE_ID}/occupancy_sensor` | Update | `motionDetected`, `lastMotionTime` |
| `/system_settings/thresholds` | Read only | `lowPowerFactor`, `maxDailyEnergy_kWh`, `maxPower_kW`, `overVoltage_V`, `underVoltage_V`, `unoccupiedWasteMinutes`. Backend ang gagamit ng `offlineTimeout_sec`. |

## Alerts, logs and dashboard

**Ang ESP32 ang nagde-detect ng local alerts.** Ipinapadala nito ang kasalukuyang `status/deviceStatus` bilang `Alert` o `Normal`. Walang sinusulat na alert history ang firmware. Ang backend at dashboard sa diagram ay rekomendasyon para sa campus system at hindi kasama sa firmware project.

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

Solid arrows ang kasalukuyang firmware flow. Dotted arrows ang proposed services. Dapat gumana ang backend kahit sarado ang dashboard.

| Gawain | Responsable | Detalye |
| --- | --- | --- |
| Local detection | ESP32 | Voltage, kW, daily kWh, low power factor under load, konsumo habang walang motion at invalid PZEM/DHT readings |
| Offline detection | Backend scheduler | I-check kung `nowUnix - lastSeen > offlineTimeout_sec`. Sa seed, 900 seconds ito. Hindi makakapag-upload ang patay na node, kaya puwedeng manatiling Online ang huling status. |
| Alert history | Backend | Sa `/alerts/logs/{pushKey}`, i-save ang `alertMessage`, `alertType`, `deviceId`, `deviceName`, `severity`, `status` at `timestamp`. |
| Hourly at daily summaries | Backend | Sa `/history_records/hourly_logs` at `/history_records/daily_logs`, gamitin ang pagbabago ng cumulative kWh bawat interval. Huwag pagsamahin ang sunod-sunod na cumulative readings. I-group per device, building at campus. |
| Reports at audit trail | Backend | I-compute ang average at peak power at gastos gamit ang tariff. I-save ang reports sa `/reports` at admin actions sa `/activity_logs`. |
| Review at resolution | Dashboard at backend | Sa dashboard, tingnan at i-resolve ang alert. I-validate ng backend ang action at itala ang `resolvedBy` at `resolvedAt`. |

### Halimbawa ng alert lifecycle

Kung 20 kW ang limit at umabot sa 21 kW ang load, iilaw ang Alert LED at magiging `Alert` ang device status sa susunod na successful upload. Sa proposed backend, gumawa ng isang **Energy Threshold Exceeded** event bawat device at alert type. Habang tuloy-tuloy ang parehong kondisyon, i-update ang bukas na event para walang bagong log kada 10 segundo. Magtala ng bagong event kapag nawala at bumalik ang kondisyon. Gamitin din ito sa **Energy Waste Warning** at **Device Offline**.

Hindi nakasaad sa `deviceStatus` kung aling threshold ang lumampas. Puwedeng suriin ng backend ang fresh readings at thresholds. Dahil pinapanatili ang huling valid readings kapag pumalya ang sensor, hindi laging matutukoy ang eksaktong sanhi. Isang posibleng extension ang `/devices/{NODE_ID}/active_alerts` na may `overVoltage`, `underVoltage`, `powerExceeded`, `dailyEnergyExceeded`, `lowPowerFactor`, `energyWaste` at `sensorFault`. **Wala pang ganitong field sa kasalukuyang firmware.**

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


