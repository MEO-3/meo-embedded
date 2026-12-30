# MEO 3 Embedded

Firmware for MEO 3 devices and radio proxies, on ESP-IDF with PlatformIO.

## Apps

| App | Board | Hardware |
|-----|-------|----------|
| `apps/radio_proxies/c6_m5stack` | M5Stack NanoC6 | Zigbee radio, lent to a hub over MQTT |

## Quick start

```bash
pio run -d apps/radio_proxies/c6_m5stack -t upload     # build and flash
```

## Documents

| Document | Covers |
|----------|--------|
| [Build and flash](docs/build.md) | PlatformIO commands, radio proxy settings |
| [Components](docs/components.md) | What each shared component does, and a minimal device |
| [Device library API](docs/specs/specs__lib_api.md) | Every `meo_device` call and its rules |
| [Contributing](.github/CONTRIBUTING.md) | Repo layout, threads and code conventions |

## License

[Apache-2.0](LICENSE). You can use the components in closed firmware.
