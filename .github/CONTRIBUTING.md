# Contributing

This is the ESP32 firmware that runs on MEO 3 devices. It's one of four independent repos in the MEO 3 workspace (`meo-edge` edge service, `meo-cloud`, this firmware, `meo` packaging and specs); commit in each separately.

## Repo layout

- `components/meo/` — the device component, one subfolder per concern:
  - `include/` — the public API: `meo.h`, and the property and action types in `meo_types.h`
  - `meo_device.c` — `meo_start`, the device task and lifecycle
  - `meo_event.{h,c}` — the queue that carries Wi-Fi, MQTT and BLE events to the device task
  - `wifi/` — Wi-Fi station
  - `ble/` — NimBLE setup and advertising
  - `provision/` — BLE provisioning GATT service
  - `mqtt/` — MQTT client
  - `msg/` — property and action tables, JSON messages and error codes
  - `storage/` — persisted network config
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

Wi-Fi, MQTT and BLE callbacks run on their own tasks and only post to the event queue. The device task handles the events and calls every property, action and online handler, so handlers never run at the same time as each other. They do run alongside the app's own loop.

## Wire contract

`msg/` implements `specs__device_mqtt.md`, `specs__dev_prop.md` and `specs__dev_act.md` in the `meo` repo. `provision/` mirrors `hub-integration/meo/src/provision/ble.rs` in `meo-edge`. There's no shared build-time check, so change both sides together (separate commits — independent repos).

## Conventions

- Plain C. Strings live in fixed-size `char` buffers.
- Public names start with `meo_` / `MEO_`; everything else in a `.c` file is `static`.
- Format with the checked-in `.clang-format`.
- Commits: small and scoped; Conventional Commits style (`feat:`, `fix:`, `refactor:`, `docs:`) matches existing history.
- Don't commit Wi-Fi credentials, device keys, or other runtime config.
