#include "Meo3_Event.h"
#include <esp_log.h>
#include <string.h>

bool MeoEventQueue::begin() {
    if (!_queue)
        _queue = xQueueCreate(LENGTH, sizeof(MeoEvent));
    return _queue != nullptr;
}

void MeoEventQueue::post(MeoEventType type) {
    MeoEvent event = {};
    event.type = type;
    if (xQueueSend(_queue, &event, 0) != pdTRUE)
        ESP_LOGE("EVENT", "Queue full; lost event %u", (unsigned)type);
}

void MeoEventQueue::postRequest(const char *payload, size_t length) {
    MeoEvent event = {};
    if (length > sizeof(event.payload) || uxQueueSpacesAvailable(_queue) <= RESERVED) {
        ESP_LOGW("EVENT", "Dropped a %u byte request", (unsigned)length);
        return;
    }
    event.type = MeoEventType::Request;
    event.length = length;
    memcpy(event.payload, payload, length);
    xQueueSend(_queue, &event, 0);
}

bool MeoEventQueue::wait(MeoEvent &event, TickType_t ticks) {
    return xQueueReceive(_queue, &event, ticks) == pdTRUE;
}
