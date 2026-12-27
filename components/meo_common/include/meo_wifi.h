#pragma once

#include <stdbool.h>

// Wi-Fi station.

// Called with true once there is an IP address and with false when the link drops. Runs on the
// system event task, so it must not block.
typedef void (*meo_wifi_connection_fn)(bool connected);

bool meo_wifi_init(meo_wifi_connection_fn on_connection);

// Join this network, and keep retrying until it succeeds or another one is given
bool meo_wifi_connect(const char *ssid, const char *password);

bool meo_wifi_is_connected(void);
