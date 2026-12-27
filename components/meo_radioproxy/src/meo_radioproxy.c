#include "meo_radioproxy.h"
#include "meo_hub.h"
#include "meo_proxy.h"
#include "meo_wifi.h"
#include "meo_zigbee.h"
#include <esp_coexist.h>
#include <esp_event.h>
#include <esp_log.h>
#include <nvs_flash.h>

static const char *TAG = "RADIOPROXY";

static void on_wifi(bool connected) {
    if (connected) {
        ESP_LOGI(TAG, "Wi-Fi connected");
    }
}

static esp_err_t start_network(const meo_radioproxy_config_t *config) {
    if (!config->wifi_ssid || !config->wifi_ssid[0]) {
        ESP_LOGW(TAG, "No SSID set; Wi-Fi is off");
        return ESP_OK;
    }
    if (!meo_wifi_init(on_wifi)) {
        ESP_LOGE(TAG, "Wi-Fi init failed");
        return ESP_FAIL;
    }
    esp_err_t err = esp_coex_wifi_i154_enable(); // take turns on the antenna with Zigbee
    if (err != ESP_OK) {
        return err;
    }
    // Bad credentials do not stop the proxy: its Zigbee network runs without the hub
    if (meo_wifi_connect(config->wifi_ssid, config->wifi_pass ? config->wifi_pass : "")) {
        meo_hub_start(config);
    }
    return ESP_OK;
}

esp_err_t meo_radioproxy_start(const meo_radioproxy_config_t *config) {
    // Both radios keep data in it. Never erased here: that would lose the Zigbee network.
    esp_err_t err = nvs_flash_init();
    if (err == ESP_OK) {
        err = esp_event_loop_create_default();
    }
    if (err != ESP_OK) {
        return err;
    }
    meo_proxy_start();
    err = start_network(config);
    if (err != ESP_OK) {
        return err;
    }
    meo_zigbee_start();
    return ESP_OK;
}
