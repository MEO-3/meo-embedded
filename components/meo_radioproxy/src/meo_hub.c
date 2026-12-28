#include "meo_hub.h"
#include "meo_mqtt.h"
#include "meo_proxy.h"
#include <cJSON.h>
#include <esp_crt_bundle.h>
#include <esp_log.h>
#include <stdio.h>

static const char *TAG = "HUB";

static char s_prefix[64];
static char s_topic_state[80];
static char s_topic_req[80];
static char *s_state_online;

static char *build_state(const char *model, const char *fw_version) {
    static const char *const RADIOS[] = {"zigbee"};
    cJSON *doc = cJSON_CreateObject();
    cJSON_AddTrueToObject(doc, "online");
    cJSON_AddStringToObject(doc, "model", model);
    cJSON_AddStringToObject(doc, "fwVersion", fw_version);
    cJSON_AddItemToObject(doc, "radios", cJSON_CreateStringArray(RADIOS, 1));
    char *text = cJSON_PrintUnformatted(doc);
    cJSON_Delete(doc);
    return text;
}

static void on_connection(bool connected) {
    if (!connected) {
        ESP_LOGW(TAG, "Disconnected");
        return;
    }
    ESP_LOGI(TAG, "Connected");
    // At most once: a redelivered request would run twice
    meo_mqtt_subscribe(s_topic_req, 0);
    meo_mqtt_publish(s_topic_state, s_state_online, true);
}

void meo_hub_start(const meo_radioproxy_config_t *config) {
    if (!config->node_id || !config->node_id[0] || !config->proxy_id || !config->broker_uri || !config->broker_uri[0]) {
        ESP_LOGW(TAG, "No node ID, proxy ID or broker set; MQTT is off");
        return;
    }
    s_state_online = build_state(config->model, config->fw_version);
    if (!s_state_online) {
        ESP_LOGE(TAG, "Out of memory; MQTT is off");
        return;
    }
    char id[43]; // UUID, colon and up to 5 digits
    snprintf(id, sizeof(id), "%s:%u", config->node_id, config->proxy_id);
    snprintf(s_prefix, sizeof(s_prefix), "meo/v1/node/%s/proxy/%u/", config->node_id, config->proxy_id);
    snprintf(s_topic_state, sizeof(s_topic_state), "%sstate", s_prefix);
    snprintf(s_topic_req, sizeof(s_topic_req), "%szigbee/req", s_prefix);

    const esp_mqtt_client_config_t mqtt = {
        .broker.address.uri = config->broker_uri,
        .broker.verification.crt_bundle_attach = esp_crt_bundle_attach,
        .credentials.client_id = id,
        .credentials.username = config->broker_username,
        .credentials.authentication.password = config->broker_password,
        .session.last_will.topic = s_topic_state,
        .session.last_will.msg = "{\"online\":false}",
        .session.last_will.retain = 1,
    };
    if (!meo_mqtt_start(&mqtt, on_connection, meo_proxy_handle_request)) {
        ESP_LOGE(TAG, "Could not start MQTT; check the broker settings");
    }
}

void meo_hub_publish(const char *topic, const char *payload) {
    char full[96];
    snprintf(full, sizeof(full), "%s%s", s_prefix, topic);
    if (!meo_mqtt_publish(full, payload, false)) {
        ESP_LOGW(TAG, "Dropped a message to %s", topic);
    }
}
