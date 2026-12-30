#pragma once

#include "meo_err.h"
#include <stdbool.h>
#include <stddef.h>

typedef void (*meo_mqtt_connection_cb)(bool connected);
typedef void (*meo_mqtt_message_cb)(const char *topic, size_t topic_length, const char *payload, size_t length);

typedef struct {
    const char *uri;
    const char *client_id;
    const char *ca_cert;
    const char *client_cert;
    const char *client_key;
    const char *will_topic;
    const char *will_payload;
} meo_mqtt_config_t;

meo_err_t meo_mqtt_connect(const meo_mqtt_config_t *config, meo_mqtt_connection_cb on_connection, meo_mqtt_message_cb on_message);
void meo_mqtt_reconnect(void);
meo_err_t meo_mqtt_subscribe(const char *topic, int qos);
meo_err_t meo_mqtt_publish(const char *topic, const char *payload, bool retain);
