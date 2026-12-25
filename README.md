# MEO 3 Embedded

Firmware for MEO 3 devices, on ESP-IDF with PlatformIO. The shared `meo` component handles BLE provisioning against the MEO edge, Wi-Fi and MQTT, so a product only declares what it can do and drives its hardware.

## Contents

- [Products](#products)
- [Build](#build)
- [The meo component](#the-meo-component)
- [Docs](#docs)

## Products

| App | Board | Hardware |
|-----|-------|----------|
| `apps/devices/thingcube` | ESP32-C3-DevKitC-02 | DHT11, MPU6050, SSD1306 |
| `apps/devices/thingbot` | ESP32-C3-DevKitM-1 | PCA9685 (motors, servos, buzzer, LEDs), button, DHT11 |

## Build

Each app is its own PlatformIO project:

```bash
pio run -d apps/devices/thingcube              # build
pio run -d apps/devices/thingcube -t upload    # flash
pio device monitor -d apps/devices/thingcube   # logs, over the native USB port
```

## The meo component

- Advertises BLE provisioning and walks the MEO provisioning GATT contract
- Joins Wi-Fi with the credentials the edge writes, and reconnects by itself
- Uses the `devId` the edge assigns during provisioning in its MQTT topics and as its client id
- Reports device model, firmware version, and declared properties and actions to the edge during provisioning

```c
#include <meo.h>

// Prop indexes
enum { TEMP, MOTOR, PROP_COUNT };

static bool set_motor(uint8_t idx, int16_t speed) { /* ... */ return true; }

// The edge reads these off the BLE device info characteristic during provisioning
static const meo_prop_t props[PROP_COUNT] = {
    [TEMP] = {.type = MEO_PROP_TEMPERATURE},
    [MOTOR] = {.type = MEO_PROP_SPEED, .on_write = set_motor},
};

void app_main(void) {
    const meo_config_t config = {
        .model = "Classroom Weather Station",
        .props = props,
        .prop_count = PROP_COUNT,
    };
    ESP_ERROR_CHECK(meo_start(&config));

    // Later, from any task:
    // meo_notify(TEMP, 2345); // 23.45 °C, values are x100
}
```

## Docs

- [docs/specs/specs__lib_api.md](docs/specs/specs__lib_api.md) — `meo` component API
- [.github/CONTRIBUTING.md](.github/CONTRIBUTING.md) — how to contribute
