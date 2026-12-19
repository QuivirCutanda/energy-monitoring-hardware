#include <PZEM004Tv30.h>
#include "config.h"
#include "pzem_sensor.h"

bool Meter::valid() const {
    return isfinite(volts) && isfinite(amps) && isfinite(kw) &&
           isfinite(kwh) && isfinite(hz) && isfinite(pf);
}

Meter readMeter() {
    static PZEM004Tv30 meter(Serial2, RX_PIN, TX_PIN);
    return {meter.voltage(), meter.current(), meter.power()/1000.f,
            meter.energy(), meter.frequency(), meter.pf()};
}
