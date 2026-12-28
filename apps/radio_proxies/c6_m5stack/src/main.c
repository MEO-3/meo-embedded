// Radio proxy on the M5Stack NanoC6 (ESP32-C6). The settings come from menuconfig.
#include <meo_radioproxy.h>

void app_main(void) {
    const meo_radioproxy_config_t config = {
        .model = "NanoC6",
        .fw_version = "1.0.0",
        .wifi_ssid = CONFIG_PROXY_WIFI_SSID,
        .wifi_pass = CONFIG_PROXY_WIFI_PASSWORD,
        .node_id = CONFIG_PROXY_NODE_ID,
        .proxy_id = CONFIG_PROXY_ID,
        .broker_uri = CONFIG_PROXY_BROKER_URI,
        .broker_username = CONFIG_PROXY_BROKER_USERNAME,
        .broker_password = CONFIG_PROXY_BROKER_PASSWORD,
    };
    ESP_ERROR_CHECK(meo_radioproxy_start(&config));
}
