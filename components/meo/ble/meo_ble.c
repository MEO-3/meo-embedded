#include "ble/meo_ble.h"
#include <esp_log.h>
#include <host/ble_hs.h>
#include <host/util/util.h>
#include <nimble/nimble_port.h>
#include <nimble/nimble_port_freertos.h>
#include <services/gap/ble_svc_gap.h>
#include <services/gatt/ble_svc_gatt.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

// NimBLE defines it but has no header for it
void ble_store_config_init(void);

static const char *TAG = "BLE";

static char s_name[30]; // a scan response has room for 29 characters
static const ble_uuid128_t *s_service_uuid;
static uint8_t s_addr_type;

static atomic_bool s_synced;      // the stack is ready
static atomic_bool s_advertising; // advertise whenever no client is connected
static atomic_bool s_connected;

static void advertise(void);

static int on_gap_event(struct ble_gap_event *event, void *arg) {
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        s_connected = event->connect.status == 0;
        advertise(); // a failed connection ended advertising too
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        s_connected = false;
        advertise();
        break;
    default:
        break;
    }
    return 0;
}

static void advertise(void) {
    if (!s_advertising || !s_synced || s_connected || ble_gap_adv_active()) {
        return;
    }

    // The 128-bit service UUID fills the advertisement, so the name goes in the scan response
    const struct ble_hs_adv_fields adv = {
        .flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP,
        .uuids128 = s_service_uuid,
        .num_uuids128 = 1,
        .uuids128_is_complete = 1,
    };
    const struct ble_hs_adv_fields scan_response = {
        .name = (const uint8_t *)s_name,
        .name_len = strlen(s_name),
        .name_is_complete = 1,
    };
    const struct ble_gap_adv_params params = {
        .conn_mode = BLE_GAP_CONN_MODE_UND,
        .disc_mode = BLE_GAP_DISC_MODE_GEN,
    };
    int rc = ble_gap_adv_set_fields(&adv);
    if (rc == 0) {
        rc = ble_gap_adv_rsp_set_fields(&scan_response);
    }
    if (rc == 0) {
        rc = ble_gap_adv_start(s_addr_type, NULL, BLE_HS_FOREVER, &params, on_gap_event, NULL);
    }
    if (rc != 0 && rc != BLE_HS_EALREADY) {
        ESP_LOGE(TAG, "Advertising failed, rc=%d", rc);
    }
}

static void on_sync(void) {
    int rc = ble_hs_util_ensure_addr(0);
    if (rc == 0) {
        rc = ble_hs_id_infer_auto(0, &s_addr_type);
    }
    if (rc != 0) {
        ESP_LOGE(TAG, "No usable address, rc=%d", rc);
        return;
    }
    s_synced = true;
    advertise();
}

// The stack syncs again by itself after a reset
static void on_reset(int reason) {
    ESP_LOGW(TAG, "Stack reset, reason=%d", reason);
    s_synced = false;
    s_connected = false;
}

static void run_host(void *arg) {
    nimble_port_run();
    nimble_port_freertos_deinit();
}

bool meo_ble_start(const char *name, const struct ble_gatt_svc_def *services) {
    snprintf(s_name, sizeof(s_name), "%s", name);
    s_service_uuid = BLE_UUID128(services[0].uuid);

    if (nimble_port_init() != ESP_OK) {
        return false;
    }
    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;

    ble_svc_gap_init();
    ble_svc_gatt_init();
    if (ble_gatts_count_cfg(services) != 0 || ble_gatts_add_svcs(services) != 0 || ble_svc_gap_device_name_set(s_name) != 0) {
        return false;
    }
    ble_store_config_init();
    nimble_port_freertos_init(run_host);
    return true;
}

void meo_ble_start_advertising(void) {
    s_advertising = true;
    advertise();
}

void meo_ble_stop_advertising(void) {
    s_advertising = false;
    ble_gap_adv_stop();
}
