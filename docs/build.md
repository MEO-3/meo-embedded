# Build and flash

Each app is its own PlatformIO project:

```bash
pio run -d apps/radio_proxies/c6_m5stack              # build
pio run -d apps/radio_proxies/c6_m5stack -t upload    # flash
pio device monitor -d apps/radio_proxies/c6_m5stack   # logs, over the native USB port
```

The [flasher](flasher.md) does the same from a window.

## Radio proxy settings

Devices get their network over BLE. A radio proxy has its Wi-Fi, node ID, proxy ID and broker built in; set them in the flasher, or under "Radio proxy" in:

```bash
pio run -d apps/radio_proxies/c6_m5stack -t menuconfig
```

Both save to the app's `sdkconfig.<env>`, passwords included. Git ignores that file, but the passwords are also readable in the built firmware, so don't share a build that has them.
