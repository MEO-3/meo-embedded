#include "meo_declaration.h"
#include <cJSON.h>
#include <esp_log.h>
#include <esp_mac.h>
#include <stdio.h>
#include <string.h>

static const char *TAG = "DECLARATION";

#define NO_PROP UINT8_MAX

static meo_prop_t s_props[MEO_MAX_DECLS];
static meo_act_t s_acts[MEO_MAX_DECLS];
static uint8_t s_prop_count;
static uint8_t s_act_count;
static bool s_closed;
static bool s_invalid;

static bool can_add(void) {
    if (s_closed) {
        ESP_LOGE(TAG, "Add properties and actions before meo_start");
        return false;
    }
    if (s_prop_count + s_act_count >= MEO_MAX_DECLS) {
        ESP_LOGE(TAG, "More than %d properties and actions", MEO_MAX_DECLS);
        s_invalid = true;
        return false;
    }
    return true;
}

uint8_t meo_add_prop(meo_prop_type_t type, meo_write_fn on_write, uint8_t channel) {
    if (!can_add()) {
        return NO_PROP;
    }
    if (on_write && !(meo_prop_max_access(type) & MEO_ACCESS_WRITE)) {
        ESP_LOGE(TAG, "Property type %u cannot be written", (unsigned)type);
        s_invalid = true;
        return NO_PROP;
    }
    s_props[s_prop_count] = (meo_prop_t){.type = type, .on_write = on_write, .channel = channel};
    return s_prop_count++;
}

void meo_add_action(meo_act_type_t type, meo_action_fn on_invoke) {
    if (!can_add()) {
        return;
    }
    if (!on_invoke) {
        ESP_LOGE(TAG, "Action type %u has no handler", (unsigned)type);
        s_invalid = true;
        return;
    }
    s_acts[s_act_count++] = (meo_act_t){.type = type, .on_invoke = on_invoke};
}

bool meo_declaration_close(void) {
    s_closed = true;
    return !s_invalid;
}

const meo_prop_t *meo_declaration_prop(uint8_t idx) {
    return idx < s_prop_count ? &s_props[idx] : NULL;
}

const meo_act_t *meo_declaration_act(uint8_t idx) {
    return idx < s_act_count ? &s_acts[idx] : NULL;
}

uint8_t meo_declaration_access(const meo_prop_t *prop) {
    uint8_t access = meo_prop_max_access(prop->type);
    return prop->on_write ? access : access & ~MEO_ACCESS_WRITE;
}

bool meo_declaration_report(const char *model, const char *fw_version, char *out, size_t size) {
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char mac_text[13];
    snprintf(mac_text, sizeof(mac_text), "%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    cJSON *doc = cJSON_CreateObject();
    cJSON_AddStringToObject(doc, "macAddr", mac_text);
    cJSON_AddStringToObject(doc, "model", model);
    cJSON_AddStringToObject(doc, "fwVersion", fw_version);
    cJSON *props = cJSON_AddArrayToObject(doc, "props");
    for (uint8_t i = 0; i < s_prop_count; i++) {
        const int prop[] = {s_props[i].type, meo_declaration_access(&s_props[i])};
        cJSON_AddItemToArray(props, cJSON_CreateIntArray(prop, 2));
    }
    cJSON *acts = cJSON_AddArrayToObject(doc, "acts");
    for (uint8_t i = 0; i < s_act_count; i++) {
        cJSON_AddItemToArray(acts, cJSON_CreateNumber(s_acts[i].type));
    }

    bool ok = doc && cJSON_PrintPreallocated(doc, out, size, false) && strlen(out) <= MEO_DECLARATION_REPORT_MAX;
    cJSON_Delete(doc);
    return ok;
}
