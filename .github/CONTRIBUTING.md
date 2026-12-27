# Contributing

This is the ESP32 firmware that runs on MEO 3 devices and radio proxies. It's one of four independent repos in the MEO 3 workspace (`meo-edge` edge service, `meo-cloud`, this firmware, `meo` packaging and specs); commit in each separately.

## Repo layout

- `components/meo_common/` — code the other components share: `meo_wifi` (station), `meo_mqtt` (client) and `meo_json`. It reports through callbacks and depends on neither of them
- `components/meo_device/` — the device component:
  - `include/` — the public API: `meo.h`, and the property and action types in `meo_types.h`
  - `src/meo_device.c` — `meo_start`, the device task and lifecycle
  - `src/meo_event` — the queue that carries Wi-Fi, MQTT and BLE events to the device task
  - `src/meo_declaration` — holds the properties and actions the app adds, and builds the report the edge reads
  - `src/meo_msg` — JSON messages and error codes
  - `src/meo_provision` — BLE provisioning GATT service
  - `src/meo_ble` — NimBLE setup and advertising
  - `src/meo_storage` — persisted network config
- `components/meo_radioproxy/` — the radio proxy component:
  - `include/meo_radioproxy.h` — the public API
  - `src/meo_radioproxy.c` — startup
  - `src/meo_hub` — link to the hub's broker, and the proxy's state
  - `src/meo_proxy` — translates between the hub's messages and the radio, on its own task
  - `src/meo_zigbee` — Zigbee coordinator
- `components/drivers/` — hardware drivers that more than one app uses
- `apps/devices/<name>/` — one PlatformIO project per product; drivers only it uses are in `src/peripherals/`
- `apps/radio_proxies/<name>/` — one PlatformIO project per proxy board
- `tools/flasher/` — desktop tool to configure, build and flash the apps; a uv project
- `docs/` — guides, and the `meo_device` API in `specs/specs__lib_api.md`

## Build, flash, monitor

See [Build and flash](../docs/build.md). There's no test suite yet.

- The PlatformIO platform is pinned to an exact version, which also pins ESP-IDF. Change it in every app together.
- An app's `CMakeLists.txt` names each component it uses. Don't add all of `components/`: ESP-IDF builds everything it finds there, and `meo_device` and `meo_radioproxy` need different radios.
- Dependencies go in a component's `idf_component.yml`, not in `lib_deps`. Commit `dependencies.lock`.
- Settings go in `sdkconfig.defaults`. `sdkconfig.<env>` is generated from it once, so delete it after changing the defaults.
- Keep the offsets in `partitions.csv` stable: devices in use cannot change them over the air.

## Threads

In `meo_device`, Wi-Fi, MQTT and BLE callbacks run on their own tasks and only post to the event queue. The device task handles the events and calls every property, action and online handler, so handlers never run at the same time as each other. They do run alongside the app's own loop.

In `meo_radioproxy`, the MQTT and Zigbee tasks each hold their library's lock during callbacks, so they only post to the proxy task, which calls both libraries.

## Wire contract

`meo_msg` implements `specs__device_mqtt.md`, `specs__dev_prop.md` and `specs__dev_act.md` in the `meo` repo. `meo_provision` mirrors `hub-integration/meo/src/provision/ble.rs` in `meo-edge`. `meo_radioproxy` implements `specs__radio_proxy.md` in the `meo` repo. There's no shared build-time check, so change both sides together (separate commits — independent repos).

## Conventions

- Plain C. Strings live in fixed-size `char` buffers.
- Public names start with `meo_` / `MEO_`; everything else in a `.c` file is `static`.
- An app's `main.c` declares its functions at the top, then has `app_main`, then the function bodies.
- Name functions verb first: `verb_noun` for `static` ones (`push_sensors`), `module_verb_noun` for public ones (`pca_set_motor`), or `module_verb` when the module is the noun (`button_poll`). Setup is `init`. Questions use `is` (`meo_is_provisioned`), and callbacks `on_event` (`on_online`).
- Format with the checked-in `.clang-format`.
- Commits: small and scoped; Conventional Commits style (`feat:`, `fix:`, `refactor:`, `docs:`) matches existing history.
- Don't commit Wi-Fi credentials, device keys, or other runtime config.
