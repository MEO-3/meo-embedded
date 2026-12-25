#include "Meo3_Wifi.h"
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <string.h>

static const char *TAG = "WIFI";

bool MeoWifi::begin(MeoEventQueue *events) {
    _events = events;

    if (esp_netif_init() != ESP_OK)
        return false;
    esp_err_t err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) // the app may have created it already
        return false;
    if (!esp_netif_create_default_wifi_sta())
        return false;

    esp_timer_create_args_t timer = {};
    timer.callback = [](void *) { esp_wifi_connect(); };
    timer.name = "meo_wifi";
    if (esp_timer_create(&timer, &_retryTimer) != ESP_OK)
        return false;

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    return esp_wifi_init(&init) == ESP_OK &&
           esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK && // MeoStorage keeps the credentials
           esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, &_onEvent, this) ==
               ESP_OK &&
           esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &_onEvent, this) == ESP_OK &&
           esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK && esp_wifi_start() == ESP_OK;
}

bool MeoWifi::connect(const std::string &ssid, const std::string &pass) {
    wifi_config_t config = {};
    if (ssid.size() > sizeof(config.sta.ssid) || pass.size() > sizeof(config.sta.password)) {
        ESP_LOGE(TAG, "SSID or password too long");
        return false;
    }
    memcpy(config.sta.ssid, ssid.data(), ssid.size());
    memcpy(config.sta.password, pass.data(), pass.size());
    config.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;

    // The settings cannot change while an earlier attempt is running
    esp_timer_stop(_retryTimer);
    esp_wifi_disconnect();

    ESP_LOGI(TAG, "Connecting to %s", ssid.c_str());
    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &config);
    if (err == ESP_OK)
        err = esp_wifi_connect();
    if (err != ESP_OK)
        ESP_LOGE(TAG, "Connect failed: %s", esp_err_to_name(err));
    return err == ESP_OK;
}

void MeoWifi::_onEvent(void *ctx, esp_event_base_t base, int32_t id, void *data) {
    MeoWifi *self = static_cast<MeoWifi *>(ctx);
    if (base == IP_EVENT) {
        if (!self->_connected.exchange(true))
            self->_events->post(MeoEventType::WifiUp);
        return;
    }

    ESP_LOGW(TAG, "Disconnected, reason %u",
             static_cast<wifi_event_sta_disconnected_t *>(data)->reason);
    if (self->_connected.exchange(false))
        self->_events->post(MeoEventType::WifiLost);
    esp_timer_start_once(self->_retryTimer, RETRY_INTERVAL_US);
}
