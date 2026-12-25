#pragma once

#include <stdbool.h>
#include <stdint.h>

// MQTT client. Runs in its own task, reconnects by itself, and posts MQTT_UP, MQTT_DOWN and REQUEST.

bool meo_mqtt_start(const char *host, uint16_t port, const char *client_id);

// Drop the connection; the client then reconnects
void meo_mqtt_reconnect(void);

bool meo_mqtt_subscribe(const char *topic, int qos);
bool meo_mqtt_publish(const char *topic, const char *payload);
