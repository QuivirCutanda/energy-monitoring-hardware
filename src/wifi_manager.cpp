#include <WiFi.h>
#include "config.h"
#include "wifi_manager.h"

void beginWifi() {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_NAME, WIFI_PASSWORD);
}

bool wifiOnline() {
    static uint32_t retry = millis();
    if (WiFi.status() == WL_CONNECTED) return true;
    if (millis() - retry >= 15000) {
        retry = millis();
        WiFi.reconnect();
    }
    return false;
}

int wifiRssi() { return WiFi.RSSI(); }
