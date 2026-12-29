#include "meo_wifi.h"
#include <esp_check.h>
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
static meo_wifi_connection_cb s_on_connection;

static void on_retry(void *arg) {
    esp_wifi_connect();
}

static void report_connection(bool connected) {
    if (s_on_connection) {
        s_on_connection(connected);
    }
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    if (base == IP_EVENT) {
        if (!atomic_exchange(&s_connected, true)) {
            ESP_LOGI(TAG, "Connected");
            report_connection(true);
        }
        return;
    }

    const wifi_event_sta_disconnected_t *event = data;
    ESP_LOGW(TAG, "Disconnected, reason %u", event->reason);
    if (atomic_exchange(&s_connected, false)) {
        report_connection(false);
    }
    esp_timer_start_once(s_retry_timer, RETRY_INTERVAL_US);
}

static esp_err_t start_station(void) {
    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "Network init failed");
    esp_err_t err = esp_event_loop_create_default();
    if (err != ESP_ERR_INVALID_STATE) { // the app may have created it already
        ESP_RETURN_ON_ERROR(err, TAG, "Event loop init failed");
    }
    ESP_RETURN_ON_FALSE(esp_netif_create_default_wifi_sta(), ESP_FAIL, TAG, "Interface init failed");

    const esp_timer_create_args_t timer = {.callback = on_retry, .name = "meo_wifi"};
    ESP_RETURN_ON_ERROR(esp_timer_create(&timer, &s_retry_timer), TAG, "Timer init failed");

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&init), TAG, "Driver init failed");
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG, "Storage setup failed"); // the caller keeps the credentials
    ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, on_event, NULL), TAG, "Event setup failed");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL), TAG, "Event setup failed");
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG, "Mode setup failed");
    return esp_wifi_start();
}

meo_err_t meo_wifi_init(void) {
    esp_err_t err = start_station();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Init failed: %s", esp_err_to_name(err));
        return MEO_ERR_FAILED;
    }
    return MEO_OK;
}

meo_err_t meo_wifi_connect(const meo_wifi_config_t *config, meo_wifi_connection_cb on_connection) {
    wifi_config_t station = {0};
    size_t ssid_len = strlen(config->ssid);
    size_t password_len = strlen(config->password);
    if (ssid_len > sizeof(station.sta.ssid) || password_len > sizeof(station.sta.password)) {
        ESP_LOGE(TAG, "SSID or password too long");
        return MEO_ERR_INVALID_ARG;
    }
    // Both fields need no NUL terminator when full
    memcpy(station.sta.ssid, config->ssid, ssid_len);
    memcpy(station.sta.password, config->password, password_len);
    station.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;

    s_on_connection = on_connection;

    // The settings cannot change while an earlier attempt is running
    esp_timer_stop(s_retry_timer);
    esp_wifi_disconnect();

    ESP_LOGI(TAG, "Connecting to %s", config->ssid);
    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &station);
    if (err == ESP_OK) {
        err = esp_wifi_connect();
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Connect failed: %s", esp_err_to_name(err));
        return MEO_ERR_FAILED;
    }
    return MEO_OK;
}

bool meo_wifi_is_connected(void) {
    return s_connected;
}
