#pragma once

#include "meo_err.h"
#include <stdbool.h>

typedef struct {
    const char *ssid;
    const char *password;
} meo_wifi_config_t;

typedef void (*meo_wifi_connection_cb)(bool connected);

meo_err_t meo_wifi_init(void);
meo_err_t meo_wifi_connect(const meo_wifi_config_t *config, meo_wifi_connection_cb on_connection);
bool meo_wifi_is_connected(void);
