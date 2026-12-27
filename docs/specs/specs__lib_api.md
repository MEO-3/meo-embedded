# MEO Open Specification: Device library API

`#include <meo.h>` from the `meo_device` component, plain C, one device per firmware.

## Lifecycle

`meo_start(&config)` → `esp_err_t` starts storage, Wi-Fi, BLE provisioning and the device task, and returns without waiting for a connection. Call it once. It returns `ESP_ERR_INVALID_ARG` if something added breaks the [rules](#rules), or another error if a part fails to start.

```c
static uint8_t temp, button;

void app_main(void) {
    temp = meo_add_prop(MEO_PROP_TEMPERATURE, NULL, 0);
    button = meo_add_prop(MEO_PROP_BUTTON, NULL, 0);
    meo_add_prop(MEO_PROP_BRIGHTNESS, set_led, 0); // LED 0
    meo_add_prop(MEO_PROP_BRIGHTNESS, set_led, 1); // LED 1
    meo_add_action(MEO_ACT_IDENTIFY, blink);

    const meo_config_t config = {.model = "Weather Station"};
    ESP_ERROR_CHECK(meo_start(&config));
}

// meo_notify(temp, 2345);  // temperature changed
// meo_notify(button, 2);   // button double press
```

The config is copied, but the strings it points to must stay valid while the device runs.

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

`meo_add_prop(type, on_write, channel)` → `uint8_t` adds a property and returns its id for `meo_notify`.

| Argument | Rule |
|----------|------|
| `type` | `MEO_PROP_*`; `MEO_PROP_GENERIC` if none fits. Types may repeat |
| `on_write` | `bool fn(uint8_t channel, int16_t value)`; returning `false` replies error 3 (`handle_failed`). `NULL` if the edge cannot write it; writes then reply error 4 (`op_not_supported`). Must be `NULL` if the type has no write access |
| `channel` | Passed to `on_write`, so one function can drive several motors or LEDs. `0` if unused |

The declared access is the type's access, without write when `on_write` is `NULL`, e.g. `7` for a switch with `on_write`, `5` without, `4` for a button.

A read from the edge returns the last value written or sent, `0` after boot.

`meo_notify(prop, value)` → `bool` pushes a value to the edge and, if the property has read access, makes it the value reads return. Returns `false` while offline or for an unknown id.

## Actions

`meo_add_action(type, on_invoke)` adds an action.

| Argument | Rule |
|----------|------|
| `type` | `MEO_ACT_*`. Types may repeat |
| `on_invoke` | `bool fn(int16_t value)`, required; `value` is `0` when the edge sends none. Returning `false` replies error 3 (`handle_failed`) |

## Rules

- Add everything before `meo_start`.
- At most 16 properties and actions in total, and the report the edge reads must fit 512 bytes.
- The edge knows properties and actions by the order they are added (`0`, `1`, …, counted separately), so changing what is added, or its order, requires re-provisioning.
- Values are `int16`; scale decimals by 100 (23.45 → `2345`).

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
