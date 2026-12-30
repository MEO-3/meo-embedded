# Contributing

This is the ESP32 firmware that runs on MEO 3 devices and radio proxies. The workspace is made of independent repos (`meo` docs and specs, `meo-hub`, this firmware, and the private cloud and apps); commit in each separately.

This repo is open source. The firmware must work with a hub people run themselves, and must not depend on a private repo.

## Repo layout

- `components/meo_common/` — code the other components share: `meo_wifi` (station) and `meo_mqtt` (client). It reports through callbacks and depends on neither of them
- `components/meo_device/` — the device component:
  - `include/` — the public API: `meo_device.h`, and the property and action types in `meo_device_type.h`
  - `src/meo_device.c` — the device task and its state, the properties and actions the app adds, and the hub's requests on them. Knows no transport or pairing method; both report to it through callbacks
  - `src/transport/meo_transport.h` — how the device reaches the hub; `meo_transport_wifi` implements it over Wi-Fi and MQTT
  - `src/provision/meo_provision.h` — how the device is paired; `meo_provision_ble` implements it. `meo_device_info` builds the report the hub reads
  - `src/ble/meo_ble` — the Bluetooth stack
  - `src/storage/meo_storage` — settings kept across restarts
- `components/meo_radioproxy/` — the radio proxy component:
  - `include/meo_radioproxy.h` — the public API
  - `src/meo_radioproxy.c` — the public API and the proxy's state: connects Wi-Fi, starts Zigbee, then connects MQTT, each once the one before is done
  - `src/radioproxy` — how each of those is done: the config, Wi-Fi, MQTT and its topics, and erasing the Zigbee network
  - `src/radio/<name>/` — one folder per radio. In `zigbee/`, `meo_zigbee` is the coordinator and `meo_radio_zigbee` translates between it and the hub's messages, on its own task
  - `src/storage/meo_storage` — reads and erases what is kept in flash; `radioproxy` decides when
- `components/drivers/` — hardware drivers that more than one app uses
- `apps/devices/<name>/` — one PlatformIO project per product; drivers only it uses are in `src/peripherals/`
- `apps/radio_proxies/<name>/` — one PlatformIO project per proxy board
- `tools/` — scripts that flash and configure a board; MEO Studio runs them
- `docs/` — guides, and the `meo_device` API in `specs/specs__lib_api.md`

## Build, flash, monitor

See [Build and flash](../docs/build.md). There's no test suite yet.

- The PlatformIO platform is pinned to an exact version, which also pins ESP-IDF. Change it in every app together.
- An app's `CMakeLists.txt` names each component it uses. Don't add all of `components/`: ESP-IDF builds everything it finds there, and `meo_device` and `meo_radioproxy` need different radios.
- Dependencies go in a component's `idf_component.yml`, not in `lib_deps`. Commit `dependencies.lock`.
- Settings go in `sdkconfig.defaults`. `sdkconfig.<env>` is generated from it once, so delete it after changing the defaults.
- Keep the offsets in `partitions.csv` stable: devices in use cannot change them over the air.

## Threads

In `meo_device`, Wi-Fi, MQTT and BLE callbacks run on their own tasks and only post to the queue in `meo_device.c`; malformed requests are answered on the MQTT task. A callback must never wait for room in the queue: MQTT holds a lock then that the device task needs to publish, so both would stop. The device task handles the events and calls every property, action and state handler, so handlers never run at the same time as each other. They do run alongside the app's own loop.

In `meo_radioproxy`, the MQTT and Zigbee tasks each hold their library's lock during callbacks, so they only post to the `radio_zigbee` task, which calls both libraries. `meo_radioproxy_start` creates a short-lived `connect` task that waits for Wi-Fi, then for the Zigbee network, and then connects MQTT, so the app is never blocked. Zigbee needs to come after Wi-Fi is connected: while Wi-Fi searches for its network, Zigbee gets too little time on the antenna to form one. The app's state handler runs on the MQTT task.

## Wire contract

In `meo_device`, `meo_transport_wifi` and `meo_device.c` implement `mqtt/device-messages`, `device-model/properties` and `device-model/actions` from `docs/json/` in the `meo` repo. `meo_provision_ble` mirrors `hub-integration/meo/src/provision/ble.rs` in `meo-hub`. `meo_radioproxy` implements `mqtt/radio-proxy-messages` from there. There's no shared build-time check, so change both sides together (separate commits — independent repos).

## Conventions

- Plain C. Strings live in fixed-size `char` buffers.
- Public names start with `meo_` / `MEO_`; everything else in a `.c` file is `static`.
- An app's `main.c` declares its functions at the top, then has `app_main`, then the function bodies.
- Name functions verb first: `verb_noun` for `static` ones (`push_sensors`), `module_verb_noun` for public ones (`pca_set_motor`), or `module_verb` when the module is the noun (`button_poll`). Setup is `init`. Questions use `is` (`meo_wifi_is_connected`), and callbacks `on_event` (`on_message`).
- Functions that can fail return `meo_err_t`. Where an ESP-IDF call fails, log its `esp_err_t` and return a `meo_err_t`. Use `bool` only for yes/no answers.
- In `meo_device`, `transport/` and `provision/` have one header of plain functions, which each `meo_transport_<name>.c` or `meo_provision_<name>.c` implements. To add one, write a file with the same functions and choose it in `CMakeLists.txt`; nothing else changes.
- Format with the checked-in `.clang-format`.
- Commits: small and scoped; Conventional Commits style (`feat:`, `fix:`, `refactor:`, `docs:`) matches existing history.
- Don't commit Wi-Fi credentials, device keys, or other runtime config.
