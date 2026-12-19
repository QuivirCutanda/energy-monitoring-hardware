#pragma once
struct Room {
    float temperature, humidity;
    int light;
    const char *lighting;
};
void beginRoom();
Room readRoom();
