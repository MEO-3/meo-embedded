# Build and flash

Each app is its own PlatformIO project:

```bash
pio run -d apps/radio_proxies/c6_m5stack              # build
pio run -d apps/radio_proxies/c6_m5stack -t upload    # flash
pio device monitor -d apps/radio_proxies/c6_m5stack   # logs, over the native USB port
```

The scripts of this repo do the same, and also write the config. They need [uv](https://docs.astral.sh/uv/), which gets PlatformIO and everything else:

```bash
uv run --script tools/flash.py radio_proxies/c6_m5stack /dev/ttyACM0
uv run --script tools/config.py radio_proxies/c6_m5stack /dev/ttyACM0 < config.json
```

Studio lists the apps in `apps/index.json`, grouped by `kind`; add new ones there.

## Config

Devices get their network over BLE. A radio proxy gets its Wi-Fi, broker, IDs and certificates from `tools/config.py`, which leaves the firmware alone. Flash the app first: the board needs its partition table.

To erase the config and the Zigbee network of a NanoC6, hold its button for 5 seconds while it runs, then release it.

`apps/index.json` lists the fields of each app.

| `type` | Input in Studio | Type in NVS |
|--------|-----------------|-------------|
| `text`, `secret` | Text that matches `pattern` | string |
| `file` | A text file, normally named as in `hint` | string |

The values are in the NVS partition that the field's `partition` names, in a namespace with the same name, under each field's `key` (at most 15 characters). A radio proxy has two:

| Partition | Holds |
|-----------|-------|
| `wifi` | Wi-Fi name and password |
| `config` | Broker address, certificates and IDs |

`tools/config.py` replaces only the partitions it gets values for, so the Wi-Fi can change without the certificates:

```bash
echo '{"wifi_ssid": "My Wi-Fi", "wifi_password": "password1"}' | uv run --script tools/config.py radio_proxies/c6_m5stack /dev/ttyACM0
```

With a `client_cert`, the script also writes `hub_id` (string) and `proxy_id` (`u16`), which it reads from the certificate's name, `{hubId}:{proxyId}`. The values aren't encrypted, so anyone who has the board can read them.
