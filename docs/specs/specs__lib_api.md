# MEO Open Specification: Device library API

`#include <meo_device.h>` from the `meo_device` component, plain C, one device per firmware.

## Lifecycle

1. `meo_device_init(&config, on_device_state)` → `meo_err_t` prepares storage and Wi-Fi.
2. `meo_device_add_prop` and `meo_device_add_action` add what the device has.
3. `meo_device_start()` → `meo_err_t` starts BLE provisioning and the device task, and returns without waiting for a connection. It returns `MEO_ERR_INVALID_ARG` if something added breaks the [rules](#rules).

Call `meo_device_init` and `meo_device_start` once. Both return `MEO_OK`, or an error if a part fails to start.

```c
#include <meo_device.h>
#include <stdlib.h>

static uint8_t temp, button;

void app_main(void) {
    const meo_device_config_t config = {.model = "Weather Station"};
    if (meo_device_init(&config, NULL) != MEO_OK) {
        abort(); // restarts the board; the log says what failed
    }

    temp = meo_device_add_prop(MEO_PROP_TEMPERATURE, NULL, 0);
    button = meo_device_add_prop(MEO_PROP_BUTTON, NULL, 0);
    meo_device_add_prop(MEO_PROP_BRIGHTNESS, set_led, 0); // LED 0
    meo_device_add_prop(MEO_PROP_BRIGHTNESS, set_led, 1); // LED 1
    meo_device_add_action(MEO_ACT_IDENTIFY, blink);

    if (meo_device_start() != MEO_OK) {
        abort(); // restarts the board; the log says what failed
    }
}

// meo_device_notify(temp, 2345);  // temperature changed
// meo_device_notify(button, 2);   // button double press
```

The config is copied, but the strings it points to must stay valid while the device runs.

The device joins the Wi-Fi network it was provisioned with. If it has none, has no `devId`, or cannot join within 15 s, it advertises over BLE; meanwhile it keeps retrying the network it has.

## Handlers

Every handler runs on the device task, one at a time. A slow handler delays the next request, so start long work elsewhere. `meo_device_notify` is safe from any task.

No `on_write` or `on_invoke` runs while the hub cannot reach the device. Anything that must not run unattended, such as a motor, has to stop then: do it in `on_device_state` for any [state](#state) but `MEO_DEVICE_STATE_CONNECTED`.

## Device info

| Config field | Meaning |
|--------------|---------|
| `model` | Reported model, default `"MEO Device"` |
| `fw_version` | Reported firmware version, default `"0.0.0"` |

## Properties

`meo_device_add_prop(type, on_write, channel)` → `uint8_t` adds a property and returns its id for `meo_device_notify`.

| Argument | Rule |
|----------|------|
| `type` | `MEO_PROP_*`; `MEO_PROP_GENERIC` if none fits. Types may repeat |
| `on_write` | `meo_err_t fn(uint8_t channel, int16_t value)`; returning anything but `MEO_OK` replies error 3 (`handle_failed`). `NULL` if the hub cannot write it; writes then reply error 4 (`op_not_supported`). Must be `NULL` if the type has no write access; only `MEO_PROP_BUTTON` is checked |
| `channel` | Passed to `on_write`, so one function can drive several motors or LEDs. `0` if unused |

The declared access is notify, plus read unless the type is `MEO_PROP_BUTTON`, plus write if there is an `on_write`, e.g. `7` for a switch with `on_write`, `5` without, `4` for a button.

A read from the hub returns the last value written or sent, `0` after boot.

`meo_device_notify(prop, value)` → `meo_err_t` pushes a value to the hub and, if the property has read access, makes it the value reads return. Returns `MEO_ERR_NOT_CONNECTED` while offline and `MEO_ERR_INVALID_ARG` for an unknown id.

## Actions

`meo_device_add_action(type, on_invoke)` adds an action.

| Argument | Rule |
|----------|------|
| `type` | `MEO_ACT_*`. Types may repeat |
| `on_invoke` | `meo_err_t fn(int16_t value)`, required; `value` is `0` when the hub sends none. Returning anything but `MEO_OK` replies error 3 (`handle_failed`) |

## Rules

- Add everything before `meo_device_start`.
- At most 16 properties and actions in total, and the report the hub reads must fit 512 bytes.
- The hub knows properties and actions by the order they are added (`0`, `1`, …, counted separately), so changing what is added, or its order, requires re-provisioning.
- Values are `int16`; scale decimals by 100 (23.45 → `2345`).

## State

`on_device_state` is `void fn(meo_device_state_t state)`, called on the device task with the first state after `meo_device_start` and on every change. `NULL` if unused.

| State | Meaning |
|-------|---------|
| `MEO_DEVICE_STATE_PAIRING` | The device advertises over BLE: it has no network, or could not join it within 15 s. It keeps retrying the network it has |
| `MEO_DEVICE_STATE_CONNECTING` | The device is joining Wi-Fi or reaching the hub |
| `MEO_DEVICE_STATE_CONNECTED` | The hub can reach the device |
