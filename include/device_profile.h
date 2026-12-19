#pragma once
// Used only when /devices/{NODE_ID} does not yet exist.
// NODE_ID in secrets.h is the unique meter number, e.g. MTR-001.
#define DEVICE_AREA "Building A"
#define DEVICE_LOCATION "Building A - Floor 1"
#define DEVICE_DESCRIPTION "Main energy meter for Building A - Floor 01"
#define DEVICE_SERIAL "SN-EM-001-2026"
#define DEVICE_MODEL "PZEM-004T-100A"
#define DEVICE_MANUFACTURER "Peacefair / Custom ESP32"
#define DEVICE_TYPE "Energy Meter"
#define DEVICE_INSTALLED_DATE ""  // Empty uses first boot date in GMT+8
#define FIRMWARE_VERSION "v1.1.0"
