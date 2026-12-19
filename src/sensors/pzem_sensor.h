#pragma once
struct Meter {
    float volts, amps, kw, kwh, hz, pf;
    bool valid() const;
};
Meter readMeter();
