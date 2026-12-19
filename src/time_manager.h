#pragma once
#include <time.h>
void beginClock();
time_t syncedTime();
float dailyBaseline(time_t now, float total);
