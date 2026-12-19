#include <Arduino.h>
#include "config.h"
#include "time_manager.h"
#include "wifi_manager.h"
#include "indicators/status_leds.h"
#include "firebase/rtdb_client.h"

static Occupancy pir;
static Limits limits;
static Energy energy{};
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

    static bool restored = false;
    static uint32_t lastRead;
    static bool attempted = false;
    if (!restored) {
        if (!ready || (attempted && millis() - lastRead < 15000)) return;
        attempted = true;
        restored = restoreDevice(energy, pir, now);
        lastRead = millis();
        alert = !restored;
        if (!restored) return;
    }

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
    if (meter.valid()) {
        energy = energy.advance(llround(meter.kwh * 1000.0), localDay(now));
    }
    double today = energy.today() / 1000.0;
    time_t idle = now - (pir.last ? pir.last : pir.started);
    alert = !meter.valid() || !isfinite(room.temperature) ||
            !isfinite(room.humidity) || meter.volts < limits.low ||
            meter.volts > limits.high || meter.kw > limits.power ||
            today > limits.daily ||
            (meter.kw > 0 && (meter.pf < limits.minPF || idle >= limits.wasteMinutes * 60));
    online = ready && upload(meter, energy, room, pir, now, alert);
    Serial.printf("%.3f kW, %.3f kWh today, alert=%d uploaded=%d\n",
                  meter.kw, today, alert, online);
}
