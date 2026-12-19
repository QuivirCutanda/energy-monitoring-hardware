#include <DHT.h>
#include "config.h"
#include "environment_sensor.h"

static DHT dht(DHT_PIN, DHT22);
void beginRoom() {
    dht.begin();
    analogReadResolution(10);
}

Room readRoom() {
    int light = analogRead(LDR_PIN);
    return {dht.readTemperature(), dht.readHumidity(), light,
            light < LOW_LIGHT ? "Low" : light >= BRIGHT_LIGHT ? "Bright" : "Normal"};
}
