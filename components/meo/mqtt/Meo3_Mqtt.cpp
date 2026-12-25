#include "Meo3_Mqtt.h"
#include <esp_log.h>

static const char *TAG = "MQTT";

bool MeoMqtt::begin(MeoEventQueue *events, const char *host, uint16_t port, const char *clientId) {
    _events = events;

    esp_mqtt_client_config_t config = {};
    config.broker.address.hostname = host;
    config.broker.address.port = port;
    config.broker.address.transport = MQTT_TRANSPORT_OVER_TCP;
    config.credentials.client_id = clientId;
    config.session.keepalive = 15;
    config.network.reconnect_timeout_ms = 5000;

    _client = esp_mqtt_client_init(&config);
    return _client &&
           esp_mqtt_client_register_event(_client, MQTT_EVENT_ANY, &_onEvent, this) == ESP_OK &&
           esp_mqtt_client_start(_client) == ESP_OK;
}

void MeoMqtt::reconnect() {
    esp_mqtt_client_disconnect(_client);
}

bool MeoMqtt::subscribe(const char *topic, int qos) {
    return esp_mqtt_client_subscribe_single(_client, topic, qos) >= 0;
}

bool MeoMqtt::publish(const char *topic, const char *payload) {
    return esp_mqtt_client_publish(_client, topic, payload, 0, 0, 0) >= 0;
}

void MeoMqtt::_onEvent(void *ctx, esp_event_base_t, int32_t id, void *data) {
    MeoMqtt *self = static_cast<MeoMqtt *>(ctx);
    esp_mqtt_event_handle_t event = static_cast<esp_mqtt_event_handle_t>(data);
    switch (id) {
    case MQTT_EVENT_CONNECTED:
        self->_events->post(MeoEventType::MqttUp);
        break;
    case MQTT_EVENT_DISCONNECTED:
        self->_events->post(MeoEventType::MqttDown);
        break;
    case MQTT_EVENT_DATA:
        // A message larger than the client's buffer arrives in parts; no valid request is that big
        if (event->data_len == event->total_data_len)
            self->_events->postRequest(event->data, event->data_len);
        else if (event->current_data_offset == 0)
            ESP_LOGW(TAG, "Dropped a %d byte message", event->total_data_len);
        break;
    default:
        break;
    }
}
