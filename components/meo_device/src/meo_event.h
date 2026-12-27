#pragma once

#include <freertos/FreeRTOS.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Carries events from the Wi-Fi, MQTT and BLE tasks to the device task, in the order they happened.

typedef enum {
    MEO_EVENT_NETWORK_CONFIG, // the edge wrote a new network config over BLE; it is in storage
    MEO_EVENT_WIFI_UP,
    MEO_EVENT_WIFI_LOST,
    MEO_EVENT_MQTT_UP,
    MEO_EVENT_MQTT_DOWN,
    MEO_EVENT_REQUEST, // a message from the edge, in payload
} meo_event_type_t;

typedef struct {
    meo_event_type_t type;
    uint16_t length;
    char payload[256];
} meo_event_t;

bool meo_event_init(void);

// Both never block. An MQTT callback holds the client lock, which the device task needs to
// publish, so waiting here for the device task to make room could deadlock.
void meo_event_post(meo_event_type_t type);
void meo_event_post_request(const char *payload, size_t length);

// Returns false if no event arrives in time
bool meo_event_wait(meo_event_t *event, TickType_t ticks);
