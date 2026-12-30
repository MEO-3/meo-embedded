#include "meo_mqtt.h"
#include <esp_log.h>
#include <mqtt_client.h>

static const char *TAG = "MQTT";

static esp_mqtt_client_handle_t s_client;
static meo_mqtt_connection_cb s_on_connection;
static meo_mqtt_message_cb s_on_message;

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    const esp_mqtt_event_t *event = data;
    switch (id) {
    case MQTT_EVENT_CONNECTED:
        s_on_connection(true);
        break;
    case MQTT_EVENT_DISCONNECTED:
        s_on_connection(false);
        break;
    case MQTT_EVENT_DATA:
        // A message larger than the client's buffer arrives in parts; no valid request is that big
        if (event->data_len == event->total_data_len) {
            s_on_message(event->topic, event->topic_len, event->data, event->data_len);
        } else if (event->current_data_offset == 0) {
            ESP_LOGW(TAG, "Dropped a %d byte message", event->total_data_len);
        }
        break;
    default:
        break;
    }
}

meo_err_t meo_mqtt_connect(const meo_mqtt_config_t *config, meo_mqtt_connection_cb on_connection, meo_mqtt_message_cb on_message) {
    s_on_connection = on_connection;
    s_on_message = on_message;

    const esp_mqtt_client_config_t client = {
        .broker.address.uri = config->uri,
        .broker.verification.certificate = config->ca_cert,
        .credentials.client_id = config->client_id,
        .credentials.authentication.certificate = config->client_cert,
        .credentials.authentication.key = config->client_key,
        .session.keepalive = 15,
        .session.last_will.topic = config->will_topic,
        .session.last_will.msg = config->will_payload,
        .session.last_will.retain = true,
        .network.reconnect_timeout_ms = 5000,
    };
    s_client = esp_mqtt_client_init(&client);
    if (!s_client) {
        return MEO_ERR_FAILED;
    }
    esp_err_t err = esp_mqtt_client_register_event(s_client, MQTT_EVENT_ANY, on_event, NULL);
    if (err == ESP_OK) {
        err = esp_mqtt_client_start(s_client);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Start failed: %s", esp_err_to_name(err));
        return MEO_ERR_FAILED;
    }
    return MEO_OK;
}

void meo_mqtt_reconnect(void) {
    esp_mqtt_client_disconnect(s_client);
}

meo_err_t meo_mqtt_subscribe(const char *topic, int qos) {
    int id = esp_mqtt_client_subscribe_single(s_client, topic, qos);
    if (id < 0) {
        return MEO_ERR_FAILED;
    }
    return MEO_OK;
}

meo_err_t meo_mqtt_publish(const char *topic, const char *payload, bool retain) {
    if (!s_client) {
        return MEO_ERR_NOT_CONNECTED;
    }
    int id = esp_mqtt_client_publish(s_client, topic, payload, 0, 0, retain);
    if (id < 0) {
        return MEO_ERR_FAILED;
    }
    return MEO_OK;
}
