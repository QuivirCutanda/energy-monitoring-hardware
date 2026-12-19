#include <Arduino.h>
#include "config.h"
#include "occupancy_sensor.h"

void Occupancy::poll(time_t now) {
    if (!started) started = now;
    motion = digitalRead(PIR_PIN);
    if (motion) last = now;
}
