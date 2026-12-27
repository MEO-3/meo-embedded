#pragma once

#include <stdbool.h>

// The BLE provisioning service. Saves the network config the edge writes and posts NETWORK_CONFIG.

typedef enum {
    MEO_PROVISION_RECEIVED,
    MEO_PROVISION_CONNECTING,
    MEO_PROVISION_CONNECTED,
    MEO_PROVISION_WIFI_FAILED,
} meo_provision_state_t;

// device_info is the report served over the device info characteristic; it must stay valid
bool meo_provision_start(const char *ble_name, const char *device_info);

// Report the provisioning state to the edge
void meo_provision_set_state(meo_provision_state_t state);
