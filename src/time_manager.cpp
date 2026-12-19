#include <Arduino.h>
#include "time_manager.h"

void beginClock() { configTime(8 * 3600, 0, "pool.ntp.org", "time.google.com"); }

time_t syncedTime() {
    time_t now = time(nullptr);
    return now >= 1704067200 ? now : 0;
}

namespace {
constexpr time_t midnight = 1704067200 + 16 * 3600;
constexpr auto day = localDay(midnight - 1);
constexpr Energy seed{1727400, 1628800, 1727400, day};
static_assert(Energy{}.advance(500, day).today() == 0, "first sample");
static_assert(seed.advance(1727400, day).today() == 98600, "reboot");
static_assert(seed.advance(1727900, day).today() == 99100, "offline increment");
constexpr auto swapped = seed.advance(0, day);
static_assert(swapped.total == seed.total && swapped.today() == 98600, "reset");
static_assert(swapped.advance(500, day).today() == 99100, "new counter");
static_assert(localDay(midnight) == day + 1, "GMT+8 rollover");
constexpr auto next = seed.advance(1727800, localDay(midnight));
static_assert(next.today() == 0 && next.total == 1727800, "daily only");
}
