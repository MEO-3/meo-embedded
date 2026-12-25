#include "wifi.h"

#include <esp_coexist.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include <esp_wifi.h>

static const char *TAG = "WIFI";

#define RETRY_INTERVAL_US 2000000

static esp_timer_handle_t s_retry_timer;

static void on_retry(void *arg) {
    esp_wifi_connect();
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    if (base == IP_EVENT) {
        const ip_event_got_ip_t *event = data;
        ESP_LOGI(TAG, "Connected, IP " IPSTR, IP2STR(&event->ip_info.ip));
    } else if (id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *event = data;
        ESP_LOGW(TAG, "Disconnected, reason %u", event->reason);
        esp_timer_start_once(s_retry_timer, RETRY_INTERVAL_US);
    }
}

bool wifi_start(void) {
    wifi_config_t config = {
        .sta = {
            .ssid = CONFIG_PROXY_WIFI_SSID,
            .password = CONFIG_PROXY_WIFI_PASSWORD,
            .sae_pwe_h2e = WPA3_SAE_PWE_BOTH,
        },
    };
    if (!config.sta.ssid[0]) {
        ESP_LOGW(TAG, "No SSID set; Wi-Fi is off");
        return false;
    }

    ESP_ERROR_CHECK(esp_netif_init());
    esp_netif_create_default_wifi_sta();

    const esp_timer_create_args_t timer = {.callback = on_retry, .name = "wifi_retry"};
    ESP_ERROR_CHECK(esp_timer_create(&timer, &s_retry_timer));

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM)); // the credentials are built in
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &config));
    ESP_ERROR_CHECK(esp_coex_wifi_i154_enable()); // take turns on the antenna with Zigbee
    ESP_ERROR_CHECK(esp_wifi_start());
    return true;
}
