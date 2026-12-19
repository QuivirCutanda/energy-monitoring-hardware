#include <Arduino.h>
#include "config.h"
#include "time_manager.h"
#include "wifi_manager.h"
#include "indicators/status_leds.h"
#include "firebase/rtdb_client.h"

static Occupancy pir;
static Limits limits;
static bool configured, alert, online;

void setup() {
    Serial.begin(115200);
    beginLeds();
    beginRoom();
    pinMode(PIR_PIN, INPUT);
    configured = strlen(WIFI_NAME) && strlen(NODE_ID) &&
                 !strpbrk(NODE_ID, ".#$[]/") && strlen(DATABASE_URL) &&
                 strlen(API_KEY);
    if (!configured) {
        Serial.println("Configure include/secrets.h before deployment");
        return;
    }
    beginWifi();
    beginClock();
}

void loop() {
    delay(20);
    if (!configured) {
        showStatus(false, true);
        return;
    }
    bool connected = wifiOnline();
    time_t now = syncedTime();
    if (now) pir.poll(now);
    bool ready = connected && now && databaseReady();
    if (!ready) online = false;
    showStatus(online, alert);
    if (!now) return;

    static uint32_t lastSync, lastSample;
    static bool synced, sampled;
    if (ready && (!synced || millis() - lastSync >= 60000)) {
        syncLimits(limits);
        lastSync = millis();
        synced = true;
    }
    if (sampled && millis() - lastSample < 10000) return;
    sampled = true;
    lastSample = millis();
    now = syncedTime();
    pir.poll(now);
    Meter meter = readMeter();
    Room room = readRoom();
    float base = meter.valid() ? dailyBaseline(now, meter.kwh) : NAN;
    time_t idle = now - (pir.last ? pir.last : pir.started);
    alert = !meter.valid() || !isfinite(base) || !isfinite(room.temperature) ||
            !isfinite(room.humidity) || meter.volts < limits.low ||
            meter.volts > limits.high || meter.kw > limits.power ||
            meter.kwh - base > limits.daily ||
            (meter.kw > 0 && (meter.pf < limits.minPF || idle >= limits.wasteMinutes * 60));
    online = ready && upload(meter, base, room, pir, now, alert);
    Serial.printf("%.3f kW, %.3f kWh today, alert=%d uploaded=%d\n",
                  meter.kw, meter.kwh - base, alert, online);
}
