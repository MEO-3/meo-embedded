#include "mqtt.h"

#include <esp_crt_bundle.h>
#include <esp_log.h>
#include <mqtt_client.h>
#include <string.h>

#include "proxy.h"

static const char *TAG = "MQTT";

#define TOPIC_PREFIX "meo/v1/proxy/" CONFIG_PROXY_ID "/"
#define UUID_LENGTH 36

static const char STATE_ONLINE[] = "{\"online\":true,\"model\":\"NanoC6\",\"fwVersion\":\"1.0.0\",\"radios\":[\"zigbee\"]}";
static const char STATE_OFFLINE[] = "{\"online\":false}";

static esp_mqtt_client_handle_t s_client;

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    const esp_mqtt_event_t *event = data;
    switch (id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "Connected");
        // At most once: a redelivered request would run twice
        esp_mqtt_client_subscribe_single(s_client, TOPIC_PREFIX "zigbee/req", 0);
        esp_mqtt_client_publish(s_client, TOPIC_PREFIX "state", STATE_ONLINE, 0, 0, 1);
        break;
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "Disconnected");
        break;
    case MQTT_EVENT_DATA:
        // A message larger than the client's buffer arrives in parts; no valid request is that big
        if (event->data_len == event->total_data_len) {
            proxy_handle_request(event->data, event->data_len);
        } else if (event->current_data_offset == 0) {
            ESP_LOGW(TAG, "Dropped a %d byte message", event->total_data_len);
        }
        break;
    default:
        break;
    }
}

void mqtt_start(void) {
    if (strlen(CONFIG_PROXY_ID) != UUID_LENGTH || !strlen(CONFIG_PROXY_BROKER_URI)) {
        ESP_LOGW(TAG, "No proxy ID or broker set; MQTT is off");
        return;
    }
    const esp_mqtt_client_config_t config = {
        .broker.address.uri = CONFIG_PROXY_BROKER_URI,
        .broker.verification.crt_bundle_attach = esp_crt_bundle_attach,
        .credentials.client_id = CONFIG_PROXY_ID,
        .credentials.username = CONFIG_PROXY_BROKER_USERNAME,
        .credentials.authentication.password = CONFIG_PROXY_BROKER_PASSWORD,
        .session.keepalive = 15,
        .session.last_will.topic = TOPIC_PREFIX "state",
        .session.last_will.msg = STATE_OFFLINE,
        .session.last_will.retain = 1,
        .network.reconnect_timeout_ms = 5000,
    };
    s_client = esp_mqtt_client_init(&config);
    if (!s_client) {
        ESP_LOGE(TAG, "Invalid broker settings; MQTT is off");
        return;
    }
    ESP_ERROR_CHECK(esp_mqtt_client_register_event(s_client, MQTT_EVENT_ANY, on_event, NULL));
    ESP_ERROR_CHECK(esp_mqtt_client_start(s_client));
}

void mqtt_publish(const char *topic, const char *payload) {
    char full[96];
    snprintf(full, sizeof(full), TOPIC_PREFIX "%s", topic);
    if (!s_client || esp_mqtt_client_publish(s_client, full, payload, 0, 0, 0) < 0) {
        ESP_LOGW(TAG, "Dropped a message to %s", topic);
    }
}
