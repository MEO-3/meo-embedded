# Build and flash

Each app is its own PlatformIO project:

```bash
pio run -d apps/radio_proxies/c6_m5stack              # build
pio run -d apps/radio_proxies/c6_m5stack -t upload    # flash
pio device monitor -d apps/radio_proxies/c6_m5stack   # logs, over the native USB port
```

MEO Studio does this in its Embedded pages, with the scripts of this repo. They need [uv](https://docs.astral.sh/uv/), which gets PlatformIO and everything else:

```bash
uv run --script tools/flash.py radio_proxies/c6_m5stack /dev/ttyACM0
uv run --script tools/config.py radio_proxies/c6_m5stack /dev/ttyACM0 < config.json
```

Studio lists the apps in `apps/index.json`, grouped by `kind`; add new ones there.

## Config

Devices get their network over BLE. A radio proxy gets its Wi-Fi, broker, IDs and certificates from `tools/config.py`, which replaces its `config` partition and leaves the firmware alone. Flash the app first: the board needs its partition table.

`apps/index.json` lists the fields of each app.

| `type` | Input in Studio | Type in NVS |
|--------|-----------------|-------------|
| `text`, `secret` | Text that matches `pattern` | string |
| `file` | A text file, normally named as in `hint` | string |

The values are in the NVS partition `config`, namespace `config`, under each field's `key` (at most 15 characters). For an app with a `client_cert`, the script also writes `node_id` (string) and `proxy_id` (`u16`), which it reads from the certificate's name, `{nodeId}:{proxyId}`. They aren't encrypted, so anyone who has the board can read them.
