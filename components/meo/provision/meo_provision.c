#include "provision/meo_provision.h"
#include "ble/meo_ble.h"
#include "meo_event.h"
#include "storage/meo_storage.h"
#include <cJSON.h>
#include <esp_log.h>
#include <esp_mac.h>
#include <host/ble_hs.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

static const char *TAG = "PROV";

#define DEFAULT_BROKER_PORT 1883

// Status reports. Each is a constant, so the BLE task can read one while another task changes it.
#define STATE(state) "{\"state\":\"" state "\"}"
#define FAILED(message) "{\"state\":\"failed\",\"message\":\"" message "\"}"

static const char *const STATES[] = {
    [MEO_PROVISION_RECEIVED] = STATE("received"),
    [MEO_PROVISION_CONNECTING] = STATE("connecting"),
    [MEO_PROVISION_CONNECTED] = STATE("connected"),
    [MEO_PROVISION_WIFI_FAILED] = FAILED("Wi-Fi connection failed"),
};

static const char *_Atomic s_status = STATE("received");
static uint16_t s_status_handle; // 0 until the stack has registered the service
static const char *s_device_info;
static char s_mac[18];

static void set_status(const char *status) {
    s_status = status;
    if (s_status_handle) {
        ble_gatts_chr_updated(s_status_handle); // notifies subscribers
    }
}

void meo_provision_set_state(meo_provision_state_t state) {
    set_status(STATES[state]);
}

// Copies a string field into out; a missing one is empty. Returns false if it does not fit.
static bool copy_field(const cJSON *doc, const char *key, char *out, size_t size) {
    const char *value = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(doc, key));
    return strlcpy(out, value ? value : "", size) < size;
}

// Saves the config; returns the status to report
static const char *save_config(const cJSON *doc) {
    if (!cJSON_IsObject(doc)) {
        return FAILED("Invalid network config JSON");
    }

    meo_net_config_t config = {0};
    if (!copy_field(doc, "devId", config.dev_id, sizeof(config.dev_id)) || strlen(config.dev_id) != sizeof(config.dev_id) - 1) {
        return FAILED("devId must be a UUID");
    }
    if (!copy_field(doc, "ssid", config.ssid, sizeof(config.ssid))) {
        return FAILED("Wi-Fi SSID is too long");
    }
    if (!config.ssid[0]) {
        return FAILED("Wi-Fi SSID is required");
    }
    if (!copy_field(doc, "password", config.password, sizeof(config.password))) {
        return FAILED("Wi-Fi password is too long");
    }
    if (!copy_field(doc, "brokerHost", config.broker_host, sizeof(config.broker_host))) {
        return FAILED("broker host is too long");
    }
    if (!config.broker_host[0]) {
        return FAILED("broker host is required");
    }

    const cJSON *port = cJSON_GetObjectItemCaseSensitive(doc, "brokerPort");
    bool port_ok = cJSON_IsNumber(port) && port->valueint > 0 && port->valueint <= UINT16_MAX;
    config.broker_port = port_ok ? port->valueint : DEFAULT_BROKER_PORT;

    if (!meo_storage_save(&config)) {
        return FAILED("Could not save network config");
    }
    ESP_LOGI(TAG, "Network config received (broker %s:%u)", config.broker_host, config.broker_port);
    return STATES[MEO_PROVISION_RECEIVED];
}

static int read_text(struct ble_gatt_access_ctxt *ctxt, const char *text) {
    return os_mbuf_append(ctxt->om, text, strlen(text)) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}

static int on_read_mac(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg) {
    return read_text(ctxt, s_mac);
}

static int on_read_info(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg) {
    return read_text(ctxt, s_device_info);
}

static int on_read_status(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg) {
    return read_text(ctxt, s_status);
}

static int on_write_config(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg) {
    static char payload[BLE_ATT_ATTR_MAX_LEN]; // only the BLE task uses it
    uint16_t length;
    if (ble_hs_mbuf_to_flat(ctxt->om, payload, sizeof(payload), &length) != 0) {
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }

    cJSON *doc = cJSON_ParseWithLength(payload, length);
    const char *status = save_config(doc);
    cJSON_Delete(doc);

    // Before the event, so it cannot overwrite the state the device task sets next
    set_status(status);
    if (status == STATES[MEO_PROVISION_RECEIVED]) {
        meo_event_post(MEO_EVENT_NETWORK_CONFIG);
    } else {
        ESP_LOGE(TAG, "%s", status);
    }
    return 0;
}

// MEO Edge provisioning contract; mirrors hub-integration/meo/src/provision/ble.rs in meo-edge.
// 7f5a00NN-0f23-4b6a-9f5e-3c2a9f7e0100, last byte first
#define PROVISION_UUID(n) BLE_UUID128_DECLARE(0x00, 0x01, 0x7e, 0x9f, 0x2a, 0x3c, 0x5e, 0x9f, 0x6a, 0x4b, 0x23, 0x0f, n, 0x00, 0x5a, 0x7f)

static const struct ble_gatt_svc_def SERVICES[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = PROVISION_UUID(0x00),
        .characteristics =
            (struct ble_gatt_chr_def[]){
                {.uuid = PROVISION_UUID(0x01), .access_cb = on_read_mac, .flags = BLE_GATT_CHR_F_READ},
                {.uuid = PROVISION_UUID(0x02), .access_cb = on_write_config, .flags = BLE_GATT_CHR_F_WRITE},
                {.uuid = PROVISION_UUID(0x03), .access_cb = on_read_status, .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY, .val_handle = &s_status_handle},
                {.uuid = PROVISION_UUID(0x04), .access_cb = on_read_info, .flags = BLE_GATT_CHR_F_READ},
                {0},
            },
    },
    {0},
};

bool meo_provision_start(const char *ble_name, const char *device_info) {
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(s_mac, sizeof(s_mac), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    s_device_info = device_info;
    return meo_ble_start(ble_name, SERVICES);
}
