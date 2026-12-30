#include "radioproxy.h"
#include "meo_mqtt.h"
#include "meo_wifi.h"
#include "radio/zigbee/meo_radio_zigbee.h"
#include "storage/meo_storage.h"
#include <cJSON.h>
#include <esp_coexist.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

static const char *TAG = "RADIOPROXY";

#define UUID_SIZE 37

static meo_storage_config_t s_storage;
static bool s_configured;

static char s_prefix[64];
static char s_topic_state[80];
static char s_topic_zigbee_req[80];
static char *s_state_online;

static SemaphoreHandle_t s_wifi_connected;
static void (*s_on_connection)(bool connected);
static atomic_bool s_connected;

meo_err_t radioproxy_load_config(void) {
    meo_err_t err = meo_storage_init();
    if (err == MEO_OK) {
        s_configured = meo_storage_load_config(&s_storage) == MEO_OK;
    }
    return err;
}

bool radioproxy_has_config(void) {
    return s_configured;
}

meo_err_t radioproxy_erase_config(void) {
    // Zigbee is still running and could save its network again, so the next start erases that
    meo_err_t err = meo_storage_forget_hub();
    if (err == MEO_OK) {
        err = meo_storage_erase_config();
    }
    return err;
}

meo_err_t radioproxy_erase_zigbee_if_hub_changed(void) {
    char hub_id[UUID_SIZE];
    meo_err_t err = meo_storage_load_hub(hub_id, sizeof(hub_id));
    // The config is also missing if writing it was interrupted: keep the Zigbee network then
    if (err == MEO_OK && (!s_configured || strcmp(hub_id, s_storage.hub_id) == 0)) {
        return MEO_OK;
    }
    if (err == MEO_OK || err == MEO_ERR_NOT_FOUND) {
        ESP_LOGI(TAG, "Erasing the Zigbee network");
        err = meo_storage_erase_networks();
    }
    if (err == MEO_OK && s_configured) {
        err = meo_storage_save_hub(s_storage.hub_id);
    }
    return err;
}

static void on_wifi_connection(bool connected) {
    if (connected) {
        xSemaphoreGive(s_wifi_connected);
    }
}

meo_err_t radioproxy_connect_wifi(void) {
    s_wifi_connected = xSemaphoreCreateBinary();
    if (!s_wifi_connected) {
        return MEO_ERR_NO_MEM;
    }
    meo_err_t err = meo_wifi_init();
    if (err != MEO_OK) {
        return err;
    }
    esp_err_t coex = esp_coex_wifi_i154_enable();
    if (coex != ESP_OK) {
        ESP_LOGE(TAG, "Coexistence failed: %s", esp_err_to_name(coex));
        return MEO_ERR_FAILED;
    }
    const meo_wifi_config_t wifi = {.ssid = s_storage.wifi_ssid, .password = s_storage.wifi_password};
    err = meo_wifi_connect(&wifi, on_wifi_connection);
    if (err == MEO_OK) {
        xSemaphoreTake(s_wifi_connected, portMAX_DELAY);
    }
    return err;
}

meo_err_t radioproxy_start_zigbee(void) {
    return meo_radio_zigbee_start();
}

static meo_err_t subscribe_and_publish_online(void) {
    // QoS 0, so that a request never runs twice
    meo_err_t err = meo_mqtt_subscribe(s_topic_zigbee_req, 0);
    if (err == MEO_OK) {
        err = meo_mqtt_publish(s_topic_state, s_state_online, true);
    }
    return err;
}

static void on_mqtt_connection(bool connected) {
    s_connected = connected;
    if (connected && subscribe_and_publish_online() != MEO_OK) {
        ESP_LOGW(TAG, "Could not subscribe or publish; reconnecting");
        meo_mqtt_reconnect();
        return;
    }
    s_on_connection(connected);
}

static void on_mqtt_message(const char *topic, size_t topic_length, const char *payload, size_t length) {
    meo_radio_zigbee_handle_request(payload, length);
}

static char *build_state(const meo_radioproxy_config_t *config) {
    static const char *const RADIOS[] = {"zigbee"};
    cJSON *doc = cJSON_CreateObject();
    cJSON_AddTrueToObject(doc, "online");
    cJSON_AddStringToObject(doc, "model", config->model);
    cJSON_AddStringToObject(doc, "fwVersion", config->fw_version);
    cJSON_AddItemToObject(doc, "radios", cJSON_CreateStringArray(RADIOS, 1));
    char *text = cJSON_PrintUnformatted(doc);
    cJSON_Delete(doc);
    return text;
}

meo_err_t radioproxy_connect_mqtt(const meo_radioproxy_config_t *config, void (*on_connection)(bool connected)) {
    s_on_connection = on_connection;
    s_state_online = build_state(config);
    if (!s_state_online) {
        return MEO_ERR_NO_MEM;
    }
    char client_id[48];
    snprintf(client_id, sizeof(client_id), "%s:%u", s_storage.hub_id, s_storage.proxy_id);
    snprintf(s_prefix, sizeof(s_prefix), "meo/v1/hub/%s/proxy/%u/", s_storage.hub_id, s_storage.proxy_id);
    snprintf(s_topic_state, sizeof(s_topic_state), "%sstate", s_prefix);
    snprintf(s_topic_zigbee_req, sizeof(s_topic_zigbee_req), "%szigbee/req", s_prefix);

    const meo_mqtt_config_t mqtt = {
        .uri = s_storage.broker_uri,
        .client_id = client_id,
        .ca_cert = s_storage.ca_cert,
        .client_cert = s_storage.client_cert,
        .client_key = s_storage.client_key,
        .will_topic = s_topic_state,
        .will_payload = "{\"online\":false}",
    };
    return meo_mqtt_connect(&mqtt, on_mqtt_connection, on_mqtt_message);
}

void radioproxy_publish(const char *subtopic, const char *payload) {
    char topic[96];
    snprintf(topic, sizeof(topic), "%s%s", s_prefix, subtopic);
    // Publishing can hang for seconds while MQTT reconnects
    if (!s_connected || meo_mqtt_publish(topic, payload, false) != MEO_OK) {
        ESP_LOGW(TAG, "Dropped a message to %s", topic);
    }
}
