#include "radio/zigbee/meo_radio_zigbee.h"
#include "radioproxy.h"
#include <cJSON.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static const char *TAG = "RADIO_ZIGBEE";

#define QUEUE_LENGTH 16
#define MAX_JOIN_S 254

// From docs/json/mqtt/radio-proxy-messages.json in the meo repo
enum { OP_PERMIT_JOIN = 1, OP_REMOVE = 2, OP_SEND = 3 };

typedef enum {
    ITEM_REQUEST,
    ITEM_RESULT,
    ITEM_JOINED,
    ITEM_LEFT,
    ITEM_FRAME,
} item_type_t;

typedef struct {
    item_type_t type;
    uint32_t seq;
    uint8_t op;
    uint8_t join_seconds;
    meo_zigbee_result_t result;
    meo_zigbee_frame_t frame;
} item_t;

static QueueHandle_t s_queue;

// Runs on the MQTT and Zigbee tasks. Calling either library from here can deadlock.
static bool post(const item_t *item) {
    if (xQueueSend(s_queue, item, 0) != pdTRUE) {
        ESP_LOGW(TAG, "Queue full; dropped a message");
        return false;
    }
    return true;
}

void meo_radio_zigbee_post_result(uint32_t seq, meo_zigbee_result_t result) {
    const item_t item = {.type = ITEM_RESULT, .seq = seq, .result = result};
    post(&item);
}

void meo_radio_zigbee_post_joined(uint64_t addr) {
    const item_t item = {.type = ITEM_JOINED, .frame.addr = addr};
    post(&item);
}

void meo_radio_zigbee_post_left(uint64_t addr) {
    const item_t item = {.type = ITEM_LEFT, .frame.addr = addr};
    post(&item);
}

void meo_radio_zigbee_post_frame(const meo_zigbee_frame_t *frame) {
    const item_t item = {.type = ITEM_FRAME, .frame = *frame};
    post(&item);
}

static bool get_int(const cJSON *doc, const char *key, int64_t min, int64_t max, int64_t *out) {
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(doc, key);
    if (!cJSON_IsNumber(item) || item->valuedouble < min || item->valuedouble > max) {
        return false;
    }
    *out = item->valuedouble;
    return *out == item->valuedouble;
}

static size_t get_hex(const cJSON *doc, const char *key, uint8_t *out, size_t max) {
    static const char DIGITS[] = "0123456789abcdef";
    const char *text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(doc, key));
    size_t length = text ? strlen(text) : 0;
    if (length % 2 != 0 || length / 2 > max) {
        return 0;
    }
    for (size_t i = 0; i < length; i++) {
        const char *digit = strchr(DIGITS, text[i]);
        if (!digit) {
            return 0;
        }
        out[i / 2] = out[i / 2] << 4 | (digit - DIGITS);
    }
    return length / 2;
}

static bool get_addr(const cJSON *doc, uint64_t *out) {
    uint8_t bytes[8];
    if (get_hex(doc, "addr", bytes, sizeof(bytes)) != sizeof(bytes)) {
        return false;
    }
    *out = 0;
    for (size_t i = 0; i < sizeof(bytes); i++) {
        *out = *out << 8 | bytes[i];
    }
    return true;
}

static bool parse_request(const cJSON *doc, item_t *item) {
    int64_t op, value;
    if (!get_int(doc, "op", 0, UINT8_MAX, &op)) {
        return false;
    }
    item->op = op;

    switch (op) {
    case OP_PERMIT_JOIN:
        if (!get_int(doc, "duration", 0, MAX_JOIN_S, &value)) {
            return false;
        }
        item->join_seconds = value;
        return true;

    case OP_REMOVE:
        return get_addr(doc, &item->frame.addr);

    case OP_SEND:
        if (!get_addr(doc, &item->frame.addr) || !get_int(doc, "endpoint", 0, UINT8_MAX, &value)) {
            return false;
        }
        item->frame.endpoint = value;
        if (!get_int(doc, "cluster", 0, UINT16_MAX, &value)) {
            return false;
        }
        item->frame.cluster = value;
        item->frame.length = get_hex(doc, "data", item->frame.data, sizeof(item->frame.data));
        return item->frame.length > 0;

    default:
        return false;
    }
}

static void publish_result(uint32_t seq, meo_zigbee_result_t result) {
    char payload[64];
    if (result == MEO_ZIGBEE_OK) {
        snprintf(payload, sizeof(payload), "{\"seq\":%" PRIu32 ",\"ok\":true}", seq);
    } else {
        snprintf(payload, sizeof(payload), "{\"seq\":%" PRIu32 ",\"ok\":false,\"error\":%d}", seq, result);
    }
    radioproxy_publish("zigbee/res", payload);
}

void meo_radio_zigbee_handle_request(const char *payload, size_t length) {
    cJSON *doc = cJSON_ParseWithLength(payload, length);
    item_t item = {.type = ITEM_REQUEST};
    int64_t seq;
    if (!get_int(doc, "seq", 0, UINT32_MAX, &seq)) {
        ESP_LOGW(TAG, "Dropped a request without a valid seq");
        cJSON_Delete(doc);
        return;
    }
    item.seq = seq;
    if (!parse_request(doc, &item)) {
        publish_result(item.seq, MEO_ZIGBEE_INVALID_REQUEST);
    } else if (!post(&item)) {
        publish_result(item.seq, MEO_ZIGBEE_FAILED);
    }
    cJSON_Delete(doc);
}

static void run_request(const item_t *item) {
    meo_zigbee_result_t result;
    switch (item->op) {
    case OP_PERMIT_JOIN:
        publish_result(item->seq, meo_zigbee_permit_join(item->join_seconds));
        return;
    case OP_REMOVE:
        result = meo_zigbee_remove(item->seq, item->frame.addr);
        break;
    default:
        result = meo_zigbee_send(item->seq, &item->frame);
        break;
    }
    if (result != MEO_ZIGBEE_OK) {
        publish_result(item->seq, result);
    }
}

static void publish_device_event(const char *event, uint64_t addr) {
    char payload[64];
    snprintf(payload, sizeof(payload), "{\"event\":\"%s\",\"addr\":\"%016" PRIx64 "\"}", event, addr);
    radioproxy_publish("zigbee/notify", payload);
}

static void publish_frame(const meo_zigbee_frame_t *frame) {
    static char data[2 * MEO_ZIGBEE_DATA_MAX + 1];
    static char payload[sizeof(data) + 100];
    data[0] = '\0';
    for (size_t i = 0; i < frame->length; i++) {
        snprintf(data + 2 * i, 3, "%02x", frame->data[i]);
    }
    snprintf(payload, sizeof(payload), "{\"event\":\"message\",\"addr\":\"%016" PRIx64 "\",\"endpoint\":%u,\"cluster\":%u,\"data\":\"%s\"}", frame->addr, frame->endpoint, frame->cluster, data);
    radioproxy_publish("zigbee/notify", payload);
}

static void run(void *arg) {
    item_t item;
    while (true) {
        xQueueReceive(s_queue, &item, portMAX_DELAY);
        switch (item.type) {
        case ITEM_REQUEST:
            run_request(&item);
            break;
        case ITEM_RESULT:
            publish_result(item.seq, item.result);
            break;
        case ITEM_JOINED:
            publish_device_event("joined", item.frame.addr);
            break;
        case ITEM_LEFT:
            publish_device_event("left", item.frame.addr);
            break;
        case ITEM_FRAME:
            publish_frame(&item.frame);
            break;
        }
    }
}

meo_err_t meo_radio_zigbee_start(void) {
    s_queue = xQueueCreate(QUEUE_LENGTH, sizeof(item_t));
    if (!s_queue || xTaskCreate(run, "radio_zigbee", 6144, NULL, 5, NULL) != pdPASS) {
        return MEO_ERR_NO_MEM;
    }
    return meo_zigbee_start();
}
