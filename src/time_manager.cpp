#include <Arduino.h>
#include <Preferences.h>
#include "config.h"
#include "time_manager.h"

constexpr long offset = 8 * 3600;
void beginClock() { configTime(offset, 0, "pool.ntp.org", "time.google.com"); }

time_t syncedTime() {
    time_t now = time(nullptr);
    return now >= 1704067200 ? now : 0;
}

namespace {
struct Record { int32_t day; float base; };

constexpr int32_t localDay(time_t now) {
    return (now + offset) / 86400;
}

constexpr bool needsBaseline(Record saved, int32_t day, float total) {
    return saved.day != day || total < saved.base;
}

// 16:00 UTC is local midnight. A saved record also represents a reboot.
constexpr time_t midnight = 1704067200 + 16 * 3600;
constexpr Record yesterday{localDay(midnight - 1), 120.f};
static_assert(localDay(midnight) == yesterday.day + 1, "GMT+8 rollover");
static_assert(needsBaseline({}, yesterday.day, 120.f), "first sample");
static_assert(!needsBaseline(yesterday, yesterday.day, 125.f), "restore baseline");
static_assert(needsBaseline(yesterday, localDay(midnight), 125.f), "new day");
static_assert(needsBaseline(yesterday, yesterday.day, 0.f), "meter reset");
}

float dailyBaseline(time_t now, float total) {

    static Record record{};
    static Preferences prefs;
    static bool opened = false;
    if (!opened) {
        opened = prefs.begin("energy", false);
        if (!opened) return NAN;
        if (prefs.getString("node") != NODE_ID) {
            prefs.clear();
            if (!prefs.putString("node", NODE_ID)) return NAN;
        } else if (prefs.getBytesLength("record") == sizeof(record)) {
            prefs.getBytes("record", &record, sizeof(record));
        }
    }
    int32_t day = localDay(now);
    if (needsBaseline(record, day, total)) {
        Record next{day, total};
        if (prefs.putBytes("record", &next, sizeof(next)) != sizeof(next)) return NAN;
        record = next;
    }
    return record.base;
}

