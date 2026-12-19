#pragma once
#include <stdint.h>
#include <time.h>
void beginClock();
time_t syncedTime();

constexpr int32_t localDay(time_t now) { return (now + 8 * 3600) / 86400; }

// Wh avoids accumulating floating point error across reboots.
struct Energy {
    int64_t total, base, meter;
    int32_t day;
    constexpr int64_t today() const { return total - base; }
    constexpr Energy advance(int64_t reading, int32_t date) const {
        if (!day) return {reading, reading, reading, date};
        // A replacement meter contributes only increments observed after the change.
        const auto next = total + (reading >= meter ? reading - meter : 0);
        return {next, date == day ? base : next, reading, date};
    }
};
