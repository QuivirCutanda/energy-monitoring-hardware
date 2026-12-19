#pragma once
#include "../sensors/environment_sensor.h"
#include "../sensors/occupancy_sensor.h"
#include "../sensors/pzem_sensor.h"

struct Limits {
    float minPF=.85, daily=125, power=20, high=245, low=200, wasteMinutes=31;
};
bool databaseReady();
void syncLimits(Limits &limits);
bool upload(const Meter &meter, float baseline, const Room &room,
            const Occupancy &pir, time_t now, bool alert);
