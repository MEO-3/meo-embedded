#include "meo_event.h"
#include <esp_log.h>
#include <freertos/queue.h>
#include <string.h>

static const char *TAG = "EVENT";

#define QUEUE_LENGTH 12
// Slots requests may not use, so a burst of them cannot push out a connection event
#define QUEUE_RESERVED 6

static QueueHandle_t s_queue;

bool meo_event_init(void) {
    s_queue = xQueueCreate(QUEUE_LENGTH, sizeof(meo_event_t));
    return s_queue != NULL;
}

void meo_event_post(meo_event_type_t type) {
    meo_event_t event = {.type = type};
    if (xQueueSend(s_queue, &event, 0) != pdTRUE) {
        ESP_LOGE(TAG, "Queue full; lost event %u", (unsigned)type);
    }
}

void meo_event_post_request(const char *payload, size_t length) {
    meo_event_t event = {.type = MEO_EVENT_REQUEST, .length = length};
    if (length > sizeof(event.payload) || uxQueueSpacesAvailable(s_queue) <= QUEUE_RESERVED) {
        ESP_LOGW(TAG, "Dropped a %u byte request", (unsigned)length);
        return;
    }
    memcpy(event.payload, payload, length);
    xQueueSend(s_queue, &event, 0);
}

bool meo_event_wait(meo_event_t *event, TickType_t ticks) {
    return xQueueReceive(s_queue, event, ticks) == pdTRUE;
}
