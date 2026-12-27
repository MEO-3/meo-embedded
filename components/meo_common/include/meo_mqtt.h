#pragma once

#include <mqtt_client.h>
#include <stdbool.h>
#include <stddef.h>

// MQTT client. Runs in its own task and reconnects by itself.

// Both run on the MQTT task while it holds the client lock, so they must not block. on_connection
// also gets false after each failed attempt to connect.
typedef void (*meo_mqtt_connection_fn)(bool connected);
typedef void (*meo_mqtt_message_fn)(const char *payload, size_t length);

// The keepalive and reconnect times in config are replaced; its strings are copied
bool meo_mqtt_start(const esp_mqtt_client_config_t *config, meo_mqtt_connection_fn on_connection, meo_mqtt_message_fn on_message);

// Drop the connection; the client then reconnects
void meo_mqtt_reconnect(void);

bool meo_mqtt_subscribe(const char *topic, int qos);
bool meo_mqtt_publish(const char *topic, const char *payload, bool retain);
