#include "meo_wifi.h"
#include <esp_event.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <stdatomic.h>
#include <string.h>

static const char *TAG = "WIFI";

#define RETRY_INTERVAL_US 2000000

static esp_timer_handle_t s_retry_timer;
static atomic_bool s_connected;
static meo_wifi_connection_fn s_on_connection;

static void on_retry(void *arg) {
    esp_wifi_connect();
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    if (base == IP_EVENT) {
        if (!atomic_exchange(&s_connected, true)) {
            s_on_connection(true);
        }
        return;
    }

    const wifi_event_sta_disconnected_t *event = data;
    ESP_LOGW(TAG, "Disconnected, reason %u", event->reason);
    if (atomic_exchange(&s_connected, false)) {
        s_on_connection(false);
    }
    esp_timer_start_once(s_retry_timer, RETRY_INTERVAL_US);
}

bool meo_wifi_init(meo_wifi_connection_fn on_connection) {
    s_on_connection = on_connection;
    if (esp_netif_init() != ESP_OK) {
        return false;
    }
    esp_err_t err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) { // the app may have created it already
        return false;
    }
    if (!esp_netif_create_default_wifi_sta()) {
        return false;
    }

    const esp_timer_create_args_t timer = {.callback = on_retry, .name = "meo_wifi"};
    if (esp_timer_create(&timer, &s_retry_timer) != ESP_OK) {
        return false;
    }

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    return esp_wifi_init(&init) == ESP_OK && esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK && // the caller keeps the credentials
           esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, on_event, NULL) == ESP_OK && esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL) == ESP_OK && esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK && esp_wifi_start() == ESP_OK;
}

bool meo_wifi_connect(const char *ssid, const char *password) {
    wifi_config_t config = {0};
    size_t ssid_len = strlen(ssid);
    size_t password_len = strlen(password);
    if (ssid_len > sizeof(config.sta.ssid) || password_len > sizeof(config.sta.password)) {
        ESP_LOGE(TAG, "SSID or password too long");
        return false;
    }
    // Both fields need no NUL terminator when full
    memcpy(config.sta.ssid, ssid, ssid_len);
    memcpy(config.sta.password, password, password_len);
    config.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;

    // The settings cannot change while an earlier attempt is running
    esp_timer_stop(s_retry_timer);
    esp_wifi_disconnect();

    ESP_LOGI(TAG, "Connecting to %s", ssid);
    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &config);
    if (err == ESP_OK) {
        err = esp_wifi_connect();
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Connect failed: %s", esp_err_to_name(err));
    }
    return err == ESP_OK;
}

bool meo_wifi_is_connected(void) {
    return s_connected;
}
