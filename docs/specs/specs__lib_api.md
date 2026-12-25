# MEO Open Specification: Device library API

`#include <meo.h>`, plain C, one device per firmware.

## Lifecycle

`meo_start(&config)` → `esp_err_t` starts storage, Wi-Fi, BLE provisioning and the device task, and returns without waiting for a connection. Call it once. It returns `ESP_ERR_INVALID_ARG` if a [declaration](#declaration-rules) is not allowed, or another error if a part fails to start.

```c
enum { TEMP, BUTTON };

static const meo_prop_t props[] = {
    [TEMP] = {.type = MEO_PROP_TEMPERATURE, .on_read = read_temp},
    [BUTTON] = {.type = MEO_PROP_BUTTON},
};

static const meo_act_t acts[] = {
    {.type = MEO_ACT_IDENTIFY, .on_invoke = blink},
};

void app_main(void) {
    const meo_config_t config = {
        .model = "Weather Station",
        .props = props,
        .prop_count = 2,
        .acts = acts,
        .act_count = 1,
    };
    ESP_ERROR_CHECK(meo_start(&config));
}

// meo_notify(TEMP, 2345);  // temperature changed
// meo_notify(BUTTON, 2);   // button double press
```

The config is copied, but the tables and strings it points to must stay valid while the device runs.

The device joins the Wi-Fi network it was provisioned with. If it has none, has no `devId`, or cannot join within 15 s, it advertises over BLE; meanwhile it keeps retrying the network it has.

## Handlers

Every handler runs on the device task, one at a time. A slow handler delays the next request, so start long work elsewhere. `meo_notify` and the [status](#status) calls are safe from any task.

`on_online` in the config is `void fn(bool online)`, called with `true` once the edge can reach the device and with `false` when the link drops. No `on_write` or `on_invoke` runs between a `false` and the next `true`, so it is the place to stop anything that must not run unattended.

## Device info

| Config field | Meaning |
|--------------|---------|
| `model` | Reported model, default `"MEO Device"` |
| `fw_version` | Reported firmware version, default `"0.0.0"` |

## Properties

Each `meo_prop_t` in `props` declares a property.

| Field | Rule |
|-------|------|
| `type` | `MEO_PROP_*`; `MEO_PROP_GENERIC` if none fits. Types may repeat |
| `on_write` | `bool fn(uint8_t idx, int16_t value)`; returning `false` replies error 3 (`handle_failed`). Without it, writes reply error 4 (`op_not_supported`). Not allowed if the type has no write access |
| `on_read` | `int16_t fn(uint8_t idx)`. Without it, reads return the last value written or sent (`0` after boot). Not allowed if the type has no read access |

The declared access is the type's access, without write when `on_write` is unset, e.g. `7` for a switch with `on_write`, `5` without, `4` for a button.

Handlers get the index of the property, so one handler can serve several.

`meo_notify(idx, value)` → `bool` pushes the value of the property at that index to the edge and, if it has read access, makes it the value reads return. Returns `false` while offline or for an undeclared index.

## Actions

Each `meo_act_t` in `acts` declares an action.

| Field | Rule |
|-------|------|
| `type` | `MEO_ACT_*`. Types may repeat |
| `on_invoke` | `bool fn(uint8_t idx, int16_t value)`, required; `value` is `0` when the edge sends none. Returning `false` replies error 3 (`handle_failed`) |

## Declaration rules

- At most 16 properties and actions in total, and the declaration report must fit 512 bytes.
- Properties and actions are indexed separately, each by position in its table (`0`, `1`, …). Name the indexes with an `enum` and use it to place the entries.
- Values are `int16`; scale decimals by 100 (23.45 → `2345`).
- Changing any declaration requires re-provisioning.

## Status

| Call | True when |
|------|-----------|
| `meo_is_provisioned()` | the device has joined Wi-Fi since boot |
| `meo_is_wifi_connected()` | Wi-Fi is connected |
| `meo_is_mqtt_connected()` | the broker connection is up |

## Development only

| Config field | Does |
|--------------|------|
| `wifi_ssid`, `wifi_pass` | Connects with these credentials instead of the provisioned ones. Messaging still needs the `devId` from an earlier provisioning |
| `broker_host`, `broker_port` | Overrides the broker, default port 1883; pairs with `wifi_ssid` |
