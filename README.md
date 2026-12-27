# MEO 3 Embedded

Firmware for MEO 3 devices and radio proxies, on ESP-IDF with PlatformIO. The shared `meo_device` component handles BLE provisioning against the MEO edge, Wi-Fi and MQTT, so a product only declares what it can do and drives its hardware.

## Contents

- [Products](#products)
- [Build](#build)
- [Components](#components)
- [The meo_device component](#the-meo_device-component)
- [Docs](#docs)

## Products

| App | Board | Hardware |
|-----|-------|----------|
| `apps/devices/thingcube` | ESP32-C3-DevKitC-02 | DHT11, MPU6050, SSD1306 |
| `apps/devices/thingbot` | ESP32-C3-DevKitM-1 | PCA9685 (motors, servos, buzzer, LEDs), button, DHT11 |
| `apps/radio_proxies/c6_m5stack` | M5Stack NanoC6 | Zigbee radio, lent to a hub over MQTT |

## Build

Each app is its own PlatformIO project:

```bash
pio run -d apps/devices/thingcube              # build
pio run -d apps/devices/thingcube -t upload    # flash
pio device monitor -d apps/devices/thingcube   # logs, over the native USB port
```

Or use the flasher, a window that sets the radio proxy's settings, builds, flashes and shows logs. It needs [uv](https://docs.astral.sh/uv/) and PlatformIO, and runs on Linux:

```bash
uv run --project tools/flasher tools/flasher/flasher.py
```

It saves the settings, passwords included, in the app's `sdkconfig.<env>`, which git ignores. They end up readable in the firmware too, so don't share a build that has them.

Without the flasher, the radio proxy's Wi-Fi, proxy ID and broker are set under "Radio proxy" in `pio run -d apps/radio_proxies/c6_m5stack -t menuconfig`.

## Components

| Component | Does |
|-----------|------|
| `meo_device` | Everything a MEO device needs besides its hardware |
| `meo_radioproxy` | Zigbee radio proxy; needs a chip with a Zigbee radio |
| `meo_common` | Wi-Fi, MQTT and JSON code the other two share |
| `drivers/*` | Hardware drivers that more than one app uses |

## The meo_device component

- Advertises BLE provisioning and walks the MEO provisioning GATT contract
- Joins Wi-Fi with the credentials the edge writes, and reconnects by itself
- Uses the `devId` the edge assigns during provisioning in its MQTT topics and as its client id
- Reports device model, firmware version, and declared properties and actions to the edge during provisioning

```c
#include <meo.h>

static bool set_motor(uint8_t channel, int16_t speed) { /* ... */ return true; }

void app_main(void) {
    // The edge reads these over BLE during provisioning
    uint8_t temp = meo_add_prop(MEO_PROP_TEMPERATURE, NULL, 0); // read-only
    meo_add_prop(MEO_PROP_SPEED, set_motor, 0);

    const meo_config_t config = {.model = "Classroom Weather Station"};
    ESP_ERROR_CHECK(meo_start(&config));

    // Later, from any task:
    meo_notify(temp, 2345); // 23.45 °C, values are x100
}
```

## Docs

- [docs/specs/specs__lib_api.md](docs/specs/specs__lib_api.md) — `meo_device` component API
- [.github/CONTRIBUTING.md](.github/CONTRIBUTING.md) — how to contribute
