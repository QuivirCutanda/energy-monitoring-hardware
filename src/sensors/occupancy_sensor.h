#pragma once
#include <time.h>
struct Occupancy {
    bool motion = false;
    time_t last = 0;
    time_t started = 0;
    void poll(time_t now);
};
