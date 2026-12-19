#pragma once
#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif
constexpr int RX_PIN=16, TX_PIN=17, DHT_PIN=27, LDR_PIN=34, PIR_PIN=26;
constexpr int ONLINE_PIN=18, HEART_PIN=19, ALERT_PIN=23;
constexpr int LOW_LIGHT=250, BRIGHT_LIGHT=550;
