#pragma once

#include <stdbool.h>
#include <stdint.h>

// The network config the edge writes during provisioning, kept in NVS.

// Sizes include the NUL terminator
typedef struct {
    char dev_id[37]; // a UUID
    char ssid[33];
    char password[65];
    char broker_host[64];
    uint16_t broker_port;
} meo_net_config_t;

bool meo_storage_init(void);

// Returns false if none is stored
bool meo_storage_load(meo_net_config_t *config);
bool meo_storage_save(const meo_net_config_t *config);
