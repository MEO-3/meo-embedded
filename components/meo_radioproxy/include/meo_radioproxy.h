#pragma once

#include <esp_err.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// A MEO radio proxy: lends the chip's Zigbee radio to a hub over MQTT.
// Implements specs__radio_proxy.md in the meo repo.

typedef struct {
    const char *model;
    const char *fw_version;

    // Without an SSID, Wi-Fi and the hub link stay off
    const char *wifi_ssid;
    const char *wifi_pass;

    // Without both ids and a URI, the hub link stays off
    const char *node_id;    // the hub's UUID, lowercase with hyphens
    uint16_t proxy_id;      // assigned by the hub; 0 is not set
    const char *broker_uri; // mqtts:// or mqtt://
    const char *broker_username;
    const char *broker_password;
} meo_radioproxy_config_t;

// Start NVS, Wi-Fi, the hub link and the Zigbee coordinator. Returns without waiting for a
// connection. Call it once; the config is not used afterwards.
esp_err_t meo_radioproxy_start(const meo_radioproxy_config_t *config);

#ifdef __cplusplus
}
#endif
