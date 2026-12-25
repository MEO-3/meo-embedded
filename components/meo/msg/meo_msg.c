#include "msg/meo_msg.h"
#include "mqtt/meo_mqtt.h"
#include <cJSON.h>
#include <esp_log.h>
#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>

static const char *TAG = "MSG";

// Request ops and error codes; see specs__device_mqtt.md in the meo repo
enum { OP_READ = 1, OP_WRITE = 2, OP_INVOKE = 3 };
enum { ERR_BAD_REQUEST = 1, ERR_UNKNOWN_INDEX = 2, ERR_HANDLE_FAILED = 3, ERR_OP_NOT_SUPPORTED = 4 };

static const meo_prop_t *s_props;
static const meo_act_t *s_acts;
static uint8_t s_prop_count;
static uint8_t s_act_count;

// Last value of each property; the app's task and the device task both use it
static _Atomic int16_t s_last[MEO_MAX_DECLS];
static atomic_bool s_online;

static char s_topic_req[64];
static char s_topic_res[64];
static char s_topic_notify[64];

bool meo_msg_init(const meo_prop_t *props, uint8_t prop_count, const meo_act_t *acts, uint8_t act_count) {
    if (prop_count + act_count > MEO_MAX_DECLS) {
        ESP_LOGE(TAG, "More than %d properties and actions", MEO_MAX_DECLS);
        return false;
    }
    for (uint8_t i = 0; i < prop_count; i++) {
        uint8_t access = meo_prop_max_access(props[i].type);
        if ((props[i].on_write && !(access & MEO_ACCESS_WRITE)) || (props[i].on_read && !(access & MEO_ACCESS_READ))) {
            ESP_LOGE(TAG, "Prop %u: type %u does not allow this handler", i, (unsigned)props[i].type);
            return false;
        }
    }
    for (uint8_t i = 0; i < act_count; i++) {
        if (!acts[i].on_invoke) {
            ESP_LOGE(TAG, "Act %u has no invoke handler", i);
            return false;
        }
    }
    s_props = props;
    s_prop_count = prop_count;
    s_acts = acts;
    s_act_count = act_count;
    return true;
}

uint8_t meo_msg_prop_access(const meo_prop_t *prop) {
    uint8_t access = meo_prop_max_access(prop->type);
    return prop->on_write ? access : access & ~MEO_ACCESS_WRITE;
}

void meo_msg_set_dev_id(const char *dev_id) {
    snprintf(s_topic_req, sizeof(s_topic_req), "meo/v1/device/%s/req", dev_id);
    snprintf(s_topic_res, sizeof(s_topic_res), "meo/v1/device/%s/res", dev_id);
    snprintf(s_topic_notify, sizeof(s_topic_notify), "meo/v1/device/%s/notify", dev_id);
}

bool meo_msg_go_online(void) {
    // Clean session on every connect, so subscribe each time
    s_online = meo_mqtt_subscribe(s_topic_req, 1);
    if (s_online) {
        ESP_LOGI(TAG, "Messaging online (%s)", s_topic_req);
    }
    return s_online;
}

void meo_msg_go_offline(void) {
    s_online = false;
}

bool meo_msg_is_online(void) {
    return s_online;
}

bool meo_msg_notify(uint8_t idx, int16_t value) {
    if (idx >= s_prop_count) {
        ESP_LOGW(TAG, "notify: no prop at index %u", idx);
        return false;
    }
    // Only a readable property holds a value; a notify-only one is an event
    if (meo_msg_prop_access(&s_props[idx]) & MEO_ACCESS_READ) {
        s_last[idx] = value;
    }
    if (!s_online) {
        return false;
    }
    char payload[32];
    snprintf(payload, sizeof(payload), "{\"prop\":%u,\"value\":%d}", idx, value);
    return meo_mqtt_publish(s_topic_notify, payload);
}

static void reply_ok(uint32_t seq) {
    char payload[48];
    snprintf(payload, sizeof(payload), "{\"seq\":%" PRIu32 ",\"ok\":true}", seq);
    meo_mqtt_publish(s_topic_res, payload);
}

static void reply_value(uint32_t seq, int16_t value) {
    char payload[48];
    snprintf(payload, sizeof(payload), "{\"seq\":%" PRIu32 ",\"ok\":true,\"value\":%d}", seq, value);
    meo_mqtt_publish(s_topic_res, payload);
}

static void reply_error(uint32_t seq, int code) {
    char payload[48];
    snprintf(payload, sizeof(payload), "{\"seq\":%" PRIu32 ",\"ok\":false,\"error\":%d}", seq, code);
    meo_mqtt_publish(s_topic_res, payload);
}

static void handle_prop(uint32_t seq, int op, uint8_t idx, int16_t value) {
    if (idx >= s_prop_count) {
        ESP_LOGW(TAG, "Unknown prop idx %u", idx);
        reply_error(seq, ERR_UNKNOWN_INDEX);
        return;
    }

    const meo_prop_t *prop = &s_props[idx];
    if (!(meo_msg_prop_access(prop) & (op == OP_READ ? MEO_ACCESS_READ : MEO_ACCESS_WRITE))) {
        reply_error(seq, ERR_OP_NOT_SUPPORTED);
        return;
    }

    if (op == OP_READ) {
        if (prop->on_read) {
            s_last[idx] = prop->on_read(idx);
        }
        reply_value(seq, s_last[idx]);
        return;
    }

    if (!prop->on_write(idx, value)) {
        reply_error(seq, ERR_HANDLE_FAILED);
        return;
    }
    s_last[idx] = value;
    reply_value(seq, value);
}

static void handle_act(uint32_t seq, uint8_t idx, int16_t value) {
    if (idx >= s_act_count) {
        ESP_LOGW(TAG, "Unknown act idx %u", idx);
        reply_error(seq, ERR_UNKNOWN_INDEX);
        return;
    }
    if (!s_acts[idx].on_invoke(idx, value)) {
        reply_error(seq, ERR_HANDLE_FAILED);
        return;
    }
    reply_ok(seq);
}

// Reads an integer field. Returns false if it is missing, not a whole number or out of range.
static bool get_int(const cJSON *doc, const char *key, int64_t min, int64_t max, int64_t *out) {
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(doc, key);
    if (!cJSON_IsNumber(item) || item->valuedouble < min || item->valuedouble > max) {
        return false;
    }
    *out = (int64_t)item->valuedouble;
    return (double)*out == item->valuedouble;
}

static void handle_doc(const cJSON *doc) {
    int64_t seq;
    if (!get_int(doc, "seq", 0, UINT32_MAX, &seq)) {
        ESP_LOGW(TAG, "Dropped message without valid seq");
        return;
    }

    int64_t op = 0, idx = 0, value = 0;
    bool ok = get_int(doc, "op", OP_READ, OP_INVOKE, &op) && get_int(doc, op == OP_INVOKE ? "act" : "prop", 0, UINT8_MAX, &idx);
    // Write needs a value; for invoke it is optional, and read ignores it
    if (ok && !get_int(doc, "value", INT16_MIN, INT16_MAX, &value)) {
        const cJSON *item = cJSON_GetObjectItemCaseSensitive(doc, "value");
        ok = op != OP_WRITE && (!item || cJSON_IsNull(item));
        value = 0;
    }
    if (!ok) {
        ESP_LOGW(TAG, "Bad request seq=%" PRIu32, (uint32_t)seq);
        reply_error(seq, ERR_BAD_REQUEST);
        return;
    }

    if (op == OP_INVOKE) {
        handle_act(seq, idx, value);
    } else {
        handle_prop(seq, op, idx, value);
    }
}

void meo_msg_handle_request(const char *payload, size_t length) {
    cJSON *doc = cJSON_ParseWithLength(payload, length);
    handle_doc(doc); // a failed parse is NULL, which has no seq
    cJSON_Delete(doc);
}
