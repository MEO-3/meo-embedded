# Contributing

This is the ESP32 firmware that runs on MEO 3 devices. It's one of four independent repos in the MEO 3 workspace (`meo-edge` edge service, `meo-cloud`, this firmware, `meo` packaging and specs); commit in each separately.

## Repo layout

- `components/meo/` — the device component, one subfolder per concern:
  - `Meo3_Device.{h,cpp}` — `MeoDevice`, the main entry point (device task, lifecycle, property and action declaration)
  - `Meo3_Event.{h,cpp}` — the queue that carries Wi-Fi, MQTT and BLE events to the device task
  - `wifi/` — Wi-Fi station (`MeoWifi`)
  - `ble/` — thin NimBLE wrapper (`MeoBle`)
  - `provision/` — BLE provisioning GATT service (`MeoBleProvision`)
  - `mqtt/` — MQTT client wrapper (`MeoMqtt`)
  - `msg/` — property and action tables, JSON messages and error codes (`MeoMsg`, `Meo3_MsgErr.h`)
  - `storage/` — persisted network config (`MeoStorage`)
- `components/drivers/` — hardware drivers that more than one app uses
- `apps/devices/<name>/` — one PlatformIO project per product; drivers only it uses are in `src/peripherals/`
- `docs/specs/specs__lib_api.md` — `meo` component API

## Build, flash, monitor

See the [README](../README.md#build). There's no test suite yet.

- The PlatformIO platform is pinned to an exact version, which also pins ESP-IDF. Change it in every app together.
- Dependencies go in a component's `idf_component.yml`, not in `lib_deps`. Commit `dependencies.lock`.
- Settings go in `sdkconfig.defaults`. `sdkconfig.<env>` is generated from it once, so delete it after changing the defaults.
- Keep the offsets in `partitions.csv` stable: devices in use cannot change them over the air.

## Threads

Wi-Fi, MQTT and BLE callbacks run on their own tasks and only post to `MeoEventQueue`. The device task handles the events and calls every property, action and online handler, so handlers never run at the same time as each other. They do run alongside the app's own loop.

## Wire contract

`msg/` implements `specs__device_mqtt.md`, `specs__dev_prop.md` and `specs__dev_act.md` in the `meo` repo. `provision/` mirrors `hub-integration/meo/src/provision/ble.rs` in `meo-edge`. There's no shared build-time check, so change both sides together (separate commits — independent repos).

## Conventions

- Format with the checked-in `.clang-format`.
- Commits: small and scoped; Conventional Commits style (`feat:`, `fix:`, `refactor:`, `docs:`) matches existing history.
- Don't commit Wi-Fi credentials, device keys, or other runtime config.
