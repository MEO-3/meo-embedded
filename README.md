# MEO 3 Embedded

Firmware for MEO 3 devices and radio proxies, on ESP-IDF with PlatformIO.

## Apps

| App | Board | Hardware |
|-----|-------|----------|
| `apps/devices/thingcube` | ESP32-C3-DevKitC-02 | DHT11, MPU6050, SSD1306 |
| `apps/devices/thingbot` | ESP32-C3-DevKitM-1 | PCA9685 (motors, servos, buzzer, LEDs), button, DHT11 |
| `apps/radio_proxies/c6_m5stack` | M5Stack NanoC6 | Zigbee radio, lent to a hub over MQTT |

## Quick start

```bash
pio run -d apps/devices/thingcube -t upload               # build and flash
uv run --project tools/flasher tools/flasher/flasher.py   # or use the flasher window
```

## Documents

| Document | Covers |
|----------|--------|
| [Build and flash](docs/build.md) | PlatformIO commands, radio proxy settings |
| [Flasher](docs/flasher.md) | The window that configures, builds, flashes and shows logs |
| [Components](docs/components.md) | What each shared component does, and a minimal device |
| [Device library API](docs/specs/specs__lib_api.md) | Every `meo_device` call and its rules |
| [Contributing](.github/CONTRIBUTING.md) | Repo layout, threads and code conventions |
