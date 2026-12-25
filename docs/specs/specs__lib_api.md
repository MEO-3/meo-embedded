# MEO Open Specification: Device library API

`#include <Meo3.h>`, one `MeoDevice` per firmware.

## Lifecycle

| Call | Where | Does |
|------|-------|------|
| `MeoDevice()` | global | Creates the device |
| `withX(...)` | before `begin()` | Configures the device; each returns the device, so calls chain |
| `begin()` → `bool` | once | Starts storage, Wi-Fi, BLE provisioning and the device task, and returns without waiting for a connection. `false` if one of them fails to start |

```cpp
static MeoDevice meo;

extern "C" void app_main() {
    meo.withModel("Weather Station")
        .withProp(MeoProp::Temperature, nullptr, readTemp)
        .withProp(MeoProp::Button)
        .withAct(MeoAct::Identify, blink)
        .begin();
}

// meo.sendNotify(0, 2345);  // temperature changed
// meo.sendNotify(1, 2);     // button double press
```

The device joins the Wi-Fi network it was provisioned with. If it has none, or cannot join within 15 s, it advertises over BLE; meanwhile it keeps retrying the network it has.

## Handlers

Every handler runs on the device task, one at a time. A slow handler delays the next request, so start long work elsewhere. `sendNotify` and the [status](#status) calls are safe from any task.

`withOnline(onOnline)` sets `void fn(bool online)`, called with `true` once the edge can reach the device and with `false` when the link drops. No `onWrite` or `onInvoke` runs between a `false` and the next `true`, so it is the place to stop anything that must not run unattended.

## Device info

| Call | Does |
|------|------|
| `withModel(model)` | Sets the reported model, default `"MEO Device"` |
| `withFwVersion(version)` | Sets the reported firmware version, default `"0.0.0"` |

## Properties

`withProp(type, onWrite = nullptr, onRead = nullptr)` declares a property. A rejected property is logged and skipped.

| Param | Rule |
|-------|------|
| `type` | `MeoProp::*`; `MeoProp::Generic` if none fits. Types may repeat |
| `onWrite` | `bool fn(int16_t value)`; returning `false` replies `MEO_ERR_HANDLE_FAILED`. Without it, writes reply `MEO_ERR_OP_NOT_SUPPORTED`. Rejected if the type has no write access |
| `onRead` | `int16_t fn()`. Without it, reads return the last value written or sent (`0` after boot). Rejected if the type has no read access |

The declared access is the type's access, without write when `onWrite` is unset, e.g. `7` for a switch with `onWrite`, `5` without, `4` for a button.

`sendNotify(idx, value)` → `bool` pushes the value of the property at that index to the edge and, if it has read access, makes it the value reads return. Returns `false` while offline or for an undeclared index.

## Actions

`withAct(type, onInvoke)` declares an action. A rejected action is logged and skipped.

| Param | Rule |
|-------|------|
| `type` | `MeoAct::*`. Types may repeat |
| `onInvoke` | `bool fn(int16_t value)`, required; `value` is `0` when the edge sends none. Returning `false` replies `MEO_ERR_HANDLE_FAILED` |

## Declaration rules

- At most 16 properties and actions in total, and the declaration report must fit 512 bytes.
- Properties and actions are indexed separately, each in declaration order (`0`, `1`, …). With several of one kind, name the indexes with an `enum` in the same order.
- Values are `int16`; scale decimals by 100 (23.45 → `2345`).
- Changing any declaration requires re-provisioning.

## Status

| Call | True when |
|------|-----------|
| `isProvisioned()` | the device has joined Wi-Fi since boot |
| `isWifiConnected()` | Wi-Fi is connected |
| `isMqttConnected()` | the broker connection is up |

## Development only

| Call | Does |
|------|------|
| `withWifi(ssid, pass)` | Connects with these credentials in `begin()`, instead of the provisioned ones |
| `withBroker(host, port = 1883)` | Overrides the broker; pairs with `withWifi` |
