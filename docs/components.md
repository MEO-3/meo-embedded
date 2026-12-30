# Components

| Component | Does |
|-----------|------|
| `meo_device` | Everything a MEO device needs besides its hardware |
| `meo_radioproxy` | Zigbee radio proxy; needs a chip with a Zigbee radio |
| `meo_common` | Wi-Fi, MQTT and JSON code the other two share |
| `drivers/*` | Hardware drivers that more than one app uses |

## meo_device

- Advertises BLE provisioning and walks the MEO provisioning GATT contract
- Joins Wi-Fi with the credentials the hub writes, and reconnects by itself
- Uses the `devId` the hub assigns during provisioning in its MQTT topics and as its client id
- Reports device model, firmware version, and declared properties and actions to the hub during provisioning

```c
#include <meo_device.h>
#include <stdlib.h>

static meo_err_t set_motor(uint8_t channel, int16_t speed) { /* ... */ return MEO_OK; }

void app_main(void) {
    const meo_device_config_t config = {.model = "Classroom Weather Station"};
    if (meo_device_init(&config, NULL) != MEO_OK) {
        abort();
    }

    // The hub reads these over BLE during provisioning
    uint8_t temp = meo_device_add_prop(MEO_PROP_TEMPERATURE, NULL, 0); // read-only
    meo_device_add_prop(MEO_PROP_SPEED, set_motor, 0);

    if (meo_device_start() != MEO_OK) {
        abort();
    }

    // Later, from any task:
    meo_device_notify(temp, 2345); // 23.45 °C, values are x100
}
```

See the [device library API](specs/specs__lib_api.md) for every call.

## meo_radioproxy

- Starts the Zigbee coordinator once Wi-Fi is connected, and keeps it running if the connection is lost later
- Forwards raw Zigbee frames to and from the hub over MQTT, as `docs/json/mqtt/radio-proxy-messages.json` in the `meo` repo describes

An app calls `meo_radioproxy_init`, then `meo_radioproxy_start`; see `apps/radio_proxies/c6_m5stack/src/main.c`. It can pass a callback that gets the state:

| State | Meaning |
|-------|---------|
| `PAIRING` | No config yet. Waits for `tools/config.py`, which restarts the board |
| `CONNECTING` | Trying to reach the hub, for as long as it takes |
| `CONNECTED` | Connected to the broker and the Zigbee network is up, so it accepts requests |

The Zigbee network belongs to one hub. A config for the same hub keeps it; one for another hub erases it. `meo_radioproxy_reset` erases both the config and the network, and restarts the board.
