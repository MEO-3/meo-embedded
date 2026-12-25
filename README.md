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
- Uses the board MAC as the stable device identity — no device IDs or MQTT credentials to configure
- Reports device model, firmware version, and declared properties and actions to the edge during provisioning

```cpp
#include <Meo3.h>

static MeoDevice meo;

// Prop indexes, in withProp() order
enum { TEMP, MOTOR };

static bool setMotor(int16_t speed) { /* ... */ return true; }

extern "C" void app_main() {
    // Declare properties before begin() — the edge reads them off the BLE
    // device info characteristic during provisioning.
    meo.withModel("Classroom Weather Station")
        .withProp(MeoProp::Temperature)
        .withProp(MeoProp::Generic, setMotor)
        .begin();

    // Later, from any task:
    // meo.sendNotify(TEMP, 2345); // 23.45 °C, values are x100
}
```

## Docs

- [docs/specs/specs__lib_api.md](docs/specs/specs__lib_api.md) — `meo` component API
- [.github/CONTRIBUTING.md](.github/CONTRIBUTING.md) — how to contribute
