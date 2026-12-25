#pragma once

#include <stdbool.h>

// Wi-Fi station. Posts WIFI_UP once it has an IP address and WIFI_LOST when the link drops.

bool meo_wifi_init(void);

// Join this network, and keep retrying until it succeeds or another one is given
bool meo_wifi_connect(const char *ssid, const char *password);

bool meo_wifi_is_connected(void);
