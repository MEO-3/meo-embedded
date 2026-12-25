#include "mqtt/meo_mqtt.h"
#include "meo_event.h"
#include <esp_log.h>
#include <mqtt_client.h>

static const char *TAG = "MQTT";

static esp_mqtt_client_handle_t s_client;

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    const esp_mqtt_event_t *event = data;
    switch (id) {
    case MQTT_EVENT_CONNECTED:
        meo_event_post(MEO_EVENT_MQTT_UP);
        break;
    case MQTT_EVENT_DISCONNECTED:
        meo_event_post(MEO_EVENT_MQTT_DOWN);
        break;
    case MQTT_EVENT_DATA:
        // A message larger than the client's buffer arrives in parts; no valid request is that big
        if (event->data_len == event->total_data_len) {
            meo_event_post_request(event->data, event->data_len);
        } else if (event->current_data_offset == 0) {
            ESP_LOGW(TAG, "Dropped a %d byte message", event->total_data_len);
        }
        break;
    default:
        break;
    }
}

bool meo_mqtt_start(const char *host, uint16_t port, const char *client_id) {
    const esp_mqtt_client_config_t config = {
        .broker.address.hostname = host,
        .broker.address.port = port,
        .broker.address.transport = MQTT_TRANSPORT_OVER_TCP,
        .credentials.client_id = client_id,
        .session.keepalive = 15,
        .network.reconnect_timeout_ms = 5000,
    };
    s_client = esp_mqtt_client_init(&config);
    return s_client &&
           esp_mqtt_client_register_event(s_client, MQTT_EVENT_ANY, on_event, NULL) == ESP_OK &&
           esp_mqtt_client_start(s_client) == ESP_OK;
}

void meo_mqtt_reconnect(void) {
    esp_mqtt_client_disconnect(s_client);
}

bool meo_mqtt_subscribe(const char *topic, int qos) {
    return esp_mqtt_client_subscribe_single(s_client, topic, qos) >= 0;
}

bool meo_mqtt_publish(const char *topic, const char *payload) {
    return esp_mqtt_client_publish(s_client, topic, payload, 0, 0, 0) >= 0;
}
