#pragma once

#include "../Meo3_Event.h"
#include <mqtt_client.h>

// MQTT client. Runs in its own task, reconnects by itself, and posts MqttUp, MqttDown and Request.
class MeoMqtt {
  public:
    bool begin(MeoEventQueue *events, const char *host, uint16_t port, const char *clientId);

    // Drop the connection; the client then reconnects
    void reconnect();

    bool subscribe(const char *topic, int qos);
    bool publish(const char *topic, const char *payload);

  private:
    MeoEventQueue *_events = nullptr;
    esp_mqtt_client_handle_t _client = nullptr;

    static void _onEvent(void *ctx, esp_event_base_t base, int32_t id, void *data);
};
