# Components

| Component | Does |
|-----------|------|
| `meo_device` | Everything a MEO device needs besides its hardware |
| `meo_radioproxy` | Zigbee radio proxy; needs a chip with a Zigbee radio |
| `meo_common` | Wi-Fi, MQTT and JSON code the other two share |
| `drivers/*` | Hardware drivers that more than one app uses |

## meo_device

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

See the [device library API](specs/specs__lib_api.md) for every call.

## meo_radioproxy

- Runs the Zigbee coordinator, also while the hub is unreachable
- Forwards raw Zigbee frames to and from the hub over MQTT, as `specs__radio_proxy.md` in the `meo` repo describes

An app calls `meo_radioproxy_start` with its settings; see `apps/radio_proxies/c6_m5stack/src/main.c`.
