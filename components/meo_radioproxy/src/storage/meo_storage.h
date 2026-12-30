#pragma once

#include "meo_err.h"
#include <stddef.h>
#include <stdint.h>

// Written by tools/config.py
typedef struct {
    char *wifi_ssid;
    char *wifi_password;
    char *broker_uri;
    char *ca_cert;
    char *client_cert;
    char *client_key;
    char *hub_id;
    uint16_t proxy_id;
} meo_storage_config_t;

meo_err_t meo_storage_init(void);

meo_err_t meo_storage_load_config(meo_storage_config_t *config);
meo_err_t meo_storage_erase_config(void);

meo_err_t meo_storage_load_hub(char *hub_id, size_t size);
meo_err_t meo_storage_save_hub(const char *hub_id);
meo_err_t meo_storage_forget_hub(void);

meo_err_t meo_storage_erase_networks(void);
