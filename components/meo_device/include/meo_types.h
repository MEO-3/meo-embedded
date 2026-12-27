#pragma once

#include <stdint.h>

// Property type; numbers match specs__dev_prop.md in the meo repo
typedef enum {
    // General
    MEO_PROP_GENERIC = 0,
    MEO_PROP_SWITCH = 1,
    MEO_PROP_BUTTON = 2,

    // Light
    MEO_PROP_BRIGHTNESS = 10,
    MEO_PROP_HUE = 11,
    MEO_PROP_SATURATION = 12,
    MEO_PROP_COLOR_TEMP = 13,

    // Climate
    MEO_PROP_TEMPERATURE = 20,
    MEO_PROP_HUMIDITY = 21,
    MEO_PROP_PRESSURE = 22,
    MEO_PROP_SETPOINT = 23,

    // Environment
    MEO_PROP_ILLUMINANCE = 30,
    MEO_PROP_SOIL_MOISTURE = 31,
    MEO_PROP_CO2 = 32,
    MEO_PROP_PM25 = 33,

    // Presence
    MEO_PROP_MOTION = 40,
    MEO_PROP_CONTACT = 41,

    // Position
    MEO_PROP_ANGLE = 50,
    MEO_PROP_SPEED = 51,
    MEO_PROP_DISTANCE = 52,

    // Sound
    MEO_PROP_VOLUME = 60,
    MEO_PROP_SOUND_LEVEL = 61,

    // Power
    MEO_PROP_BATTERY = 70,
    MEO_PROP_VOLTAGE = 71,
    MEO_PROP_CURRENT = 72,
    MEO_PROP_POWER = 73,
} meo_prop_type_t;

// Action type; numbers match specs__dev_act.md in the meo repo
typedef enum {
    MEO_ACT_IDENTIFY = 0,
} meo_act_type_t;

// Property access bits; added together into a mask
#define MEO_ACCESS_READ 1
#define MEO_ACCESS_WRITE 2
#define MEO_ACCESS_NOTIFY 4

// The most access a property type allows
static inline uint8_t meo_prop_max_access(meo_prop_type_t type) {
    switch (type) {
    case MEO_PROP_BUTTON:
        return MEO_ACCESS_NOTIFY;
    case MEO_PROP_TEMPERATURE:
    case MEO_PROP_HUMIDITY:
    case MEO_PROP_PRESSURE:
    case MEO_PROP_ILLUMINANCE:
    case MEO_PROP_SOIL_MOISTURE:
    case MEO_PROP_CO2:
    case MEO_PROP_PM25:
    case MEO_PROP_MOTION:
    case MEO_PROP_CONTACT:
    case MEO_PROP_DISTANCE:
    case MEO_PROP_SOUND_LEVEL:
    case MEO_PROP_BATTERY:
    case MEO_PROP_VOLTAGE:
    case MEO_PROP_CURRENT:
    case MEO_PROP_POWER:
        return MEO_ACCESS_READ | MEO_ACCESS_NOTIFY;
    default:
        return MEO_ACCESS_READ | MEO_ACCESS_WRITE | MEO_ACCESS_NOTIFY;
    }
}
