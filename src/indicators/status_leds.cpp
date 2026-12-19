#include <Arduino.h>
#include "config.h"
#include "status_leds.h"

void beginLeds() {
    for (int pin : {ONLINE_PIN, HEART_PIN, ALERT_PIN}) pinMode(pin, OUTPUT);
}
void showStatus(bool online, bool alert) {
    digitalWrite(ONLINE_PIN, online);
    digitalWrite(HEART_PIN, millis()%1000 < 120);
    digitalWrite(ALERT_PIN, alert);
}
