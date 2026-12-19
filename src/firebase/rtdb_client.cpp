#include <Firebase_ESP_Client.h>
#include <Preferences.h>
#include "config.h"
#include "device_profile.h"
#include "roots.h"
#include "rtdb_client.h"
#include "../wifi_manager.h"

static FirebaseData db;
static FirebaseAuth auth;
static FirebaseConfig config;

bool databaseReady() {
    static bool started = false;
    static Preferences storage;
    static String savedToken;
    static bool attempted = false;
    static uint32_t lastAttempt;
    if (!started) {
        if (attempted && millis() - lastAttempt < 30000) return false;
        if (!attempted) {
            if (!storage.begin("firebase", false)) {
                Serial.println("Cannot open Firebase credential storage");
                delay(1000);
                return false;
            }
            if (storage.isKey("refresh")) {
                savedToken = storage.getString("refresh");
                if (!savedToken.length()) {
                    Serial.println("Cannot read Firebase credential");
                    storage.end();
                    delay(1000);
                    return false;
                }
            }
        }
        attempted = true;
        lastAttempt = millis();
        config.api_key = API_KEY;
        config.database_url = DATABASE_URL;
        config.cert.data = roots;
        if (savedToken.length()) {
            Firebase.setIdToken(&config, "", 3600, savedToken.c_str());
        } else if (!Firebase.signUp(&config, &auth, "", "")) {
            Serial.printf("Anonymous sign-up failed: %s\n",
                          config.signer.signupError.message.c_str());
            return false;
        }
        Firebase.begin(&config, &auth);
        started = true;
    }
    if (!Firebase.ready()) return false;

    static bool reported = false;
    if (!reported && auth.token.uid.length()) {
        Serial.printf("Firebase UID: %s\n", auth.token.uid.c_str());
        reported = true;
    }
    // Preserve the anonymous identity across reboots and token rotation.
    const char *token = Firebase.getRefreshToken();
    if (token && *token && savedToken != token) {
        if (!storage.putString("refresh", token)) {
            Serial.println("Cannot save Firebase credential");
            delay(1000);
            return false;
        }
        savedToken = token;
    }
    return savedToken.length() > 0;
}

void syncLimits(Limits &limits) {
    if (!Firebase.RTDB.getJSON(&db, "/system_settings/thresholds")) {
        Serial.println(db.errorReason());
        return;
    }
    FirebaseJson &json = db.jsonObject();
    auto number = [&](const char *key, float fallback) {
        FirebaseJsonData data;
        json.get(data, key);
        if (!data.success || (data.type != "int" && data.type != "float" &&
                              data.type != "double")) return fallback;
        float value = data.to<float>();
        return isfinite(value) && value > 0 ? value : fallback;
    };
    Limits next = limits;
    next.minPF = number("lowPowerFactor", limits.minPF);
    next.daily = number("maxDailyEnergy_kWh", limits.daily);
    next.power = number("maxPower_kW", limits.power);
    next.high = number("overVoltage_V", limits.high);
    next.low = number("underVoltage_V", limits.low);
    next.wasteMinutes = number("unoccupiedWasteMinutes", limits.wasteMinutes);
    if (next.low < next.high && next.minPF <= 1) limits = next;
}

static bool createDevice(time_t now) {
    struct tm local{};
    localtime_r(&now, &local);
    char date[11];
    strftime(date, sizeof(date), "%Y-%m-%d", &local);
    FirebaseJson seed;
    seed.set("device_info/deviceId", NODE_ID);
    seed.set("device_info/area", DEVICE_AREA);
    seed.set("device_info/location", DEVICE_LOCATION);
    seed.set("device_info/description", DEVICE_DESCRIPTION);
    seed.set("device_info/serialNumber", DEVICE_SERIAL);
    seed.set("device_info/model", DEVICE_MODEL);
    seed.set("device_info/manufacturer", DEVICE_MANUFACTURER);
    seed.set("device_info/type", DEVICE_TYPE);
    seed.set("device_info/installedDate", strlen(DEVICE_INSTALLED_DATE) ? DEVICE_INSTALLED_DATE : date);
    // A concurrent creator wins. Re-read on the next attempt after any failure.
    if (!Firebase.RTDB.setJSON(&db, "/devices/" NODE_ID, &seed, "null_etag")) {
        Serial.println(db.errorReason());
        return false;
    }
    Serial.println("Created " NODE_ID);
    return true;
}

static double readNumber(FirebaseJson &json, const char *key) {
    FirebaseJsonData value;
    json.get(value, key);
    if (!value.success || (value.type != "int" && value.type != "float" &&
                           value.type != "double")) return NAN;
    return value.to<double>();
}

bool restoreDevice(Energy &energy, Occupancy &pir, time_t now) {
    bool ok = Firebase.RTDB.get(&db, "/devices/" NODE_ID);
    if (db.httpCode() == FIREBASE_ERROR_PATH_NOT_EXIST ||
        (ok && db.httpCode() == 200 && db.dataType() == "null")) {
        return createDevice(now);
    }
    if (!ok || db.dataType() != "json") {
        Serial.println(db.errorReason());
        return false;
    }
    FirebaseJson &json = db.jsonObject();
    FirebaseJsonData id;
    json.get(id, "device_info/deviceId");
    if (id.success && id.stringValue != NODE_ID) return false;
    double last = readNumber(json, "occupancy_sensor/lastMotionTime");
    if (last > pir.last && last <= now) pir.last = (time_t)last;
    if (json.isMember("energy_tracking")) {
        double total = readNumber(json, "energy_tracking/rawMeterTotal_kWh");
        double base = readNumber(json, "energy_tracking/midnightBaseline_kWh");
        double today = readNumber(json, "energy_tracking/todaysEnergy_kWh");
        const char *counter = "energy_tracking/meterReading_kWh";
        double meter = json.isMember(counter) ? readNumber(json, counter) : total;
        double stamp = readNumber(json, "realtime_telemetry/timestamp");
        if (!(total >= 0 && total < 1e12 && base >= 0 && base <= total &&
              meter >= 0 && meter < 1e12 && today >= 0 &&
              fabs(total - base - today) < 0.002 && stamp >= 1 && stamp <= now)) {
            Serial.println("Invalid or incomplete energy record, upload paused");
            return false;
        }
        energy = {llround(total * 1000), llround(base * 1000),
                  llround(meter * 1000), localDay((time_t)stamp)};
    }
    Serial.println("Restored " NODE_ID);
    return true;
}

bool upload(const Meter &m, const Energy &energy, const Room &room,
            const Occupancy &pir, time_t now, bool alert) {
    // Literal slash keys make this a multi-location PATCH under one device.
    FirebaseJson patch;
    patch.add("device_info/deviceId", NODE_ID);
    patch.add("device_info/ipAddress", WiFi.localIP().toString());
    patch.add("device_info/macAddress", WiFi.macAddress());
    patch.add("device_info/firmwareVersion", FIRMWARE_VERSION);
    patch.add("status/connection", "Online");
    patch.add("status/deviceStatus", alert ? "Alert" : "Normal");
    patch.add("status/lastSeen", (uint32_t)now);
    patch.add("status/rssi", wifiRssi());
    patch.add("light_sensor/ldrValue", room.light);
    patch.add("light_sensor/lightingStatus", room.lighting);
    patch.add("occupancy_sensor/motionDetected", pir.motion);
    if (pir.last) patch.add("occupancy_sensor/lastMotionTime", (uint32_t)pir.last);
    if (m.valid()) {
        patch.add("realtime_telemetry/voltage_V", m.volts);
        patch.add("realtime_telemetry/current_A", m.amps);
        patch.add("realtime_telemetry/currentPower_kW", m.kw);
        patch.add("realtime_telemetry/frequency_Hz", m.hz);
        patch.add("realtime_telemetry/powerFactor", m.pf);
        patch.add("realtime_telemetry/timestamp", (uint32_t)now);
        patch.add("energy_tracking/rawMeterTotal_kWh", energy.total / 1000.0);
        patch.add("energy_tracking/meterReading_kWh", energy.meter / 1000.0);
        patch.add("energy_tracking/midnightBaseline_kWh", energy.base / 1000.0);
        patch.add("energy_tracking/todaysEnergy_kWh", energy.today() / 1000.0);
    }
    if (isfinite(room.temperature) && isfinite(room.humidity)) {
        patch.add("realtime_telemetry/temperature_C", room.temperature);
        patch.add("realtime_telemetry/humidity_pct", room.humidity);
    }
    bool ok = Firebase.RTDB.updateNode(&db, "/devices/" NODE_ID, &patch);
    if (!ok) Serial.println(db.errorReason());
    return ok;
}
