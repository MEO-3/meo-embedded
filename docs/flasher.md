# Flasher

A window that sets the radio proxy's settings, builds, flashes and shows logs. It runs on Linux and needs [uv](https://docs.astral.sh/uv/) and PlatformIO.

```bash
uv run --project tools/flasher tools/flasher/flasher.py
```

Pick a board in the sidebar and a port, then:

| Button | Does |
|--------|------|
| Build | Saves the settings and builds |
| Flash | Saves the settings, builds what changed and flashes the board |
| Monitor | Shows the board's logs; it cannot send input |
| Stop | Ends the current build, flash or monitor |

Connected a board after starting it? Press Refresh to list its port.

Saved settings are read when the flasher starts. After changing them in menuconfig, restart it, or its next build overwrites them. See [radio proxy settings](build.md#radio-proxy-settings) for where they are stored.
