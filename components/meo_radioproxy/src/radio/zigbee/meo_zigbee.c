#include "radio/zigbee/meo_zigbee.h"
#include "radio/zigbee/meo_radio_zigbee.h"
#include <esp_ieee802154.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <esp_zigbee.h>
#include <ezbee/zha.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <string.h>

static const char *TAG = "ZIGBEE";

#define ENDPOINT 1
#define ALL_CHANNELS 0x07FFF800
#define MAX_CHILDREN 10
#define RETRY_INTERVAL_US 1000000
#define MAX_PENDING 8
#define PENDING_TIMEOUT pdMS_TO_TICKS(30000)

static esp_timer_handle_t s_retry_timer;
static ezb_bdb_comm_mode_mask_t s_retry_mode;
static SemaphoreHandle_t s_running;

typedef struct {
    bool used;
    TickType_t sent;
    uint32_t seq;
    ezb_shortaddr_t addr;
    uint8_t endpoint;
    uint16_t cluster;
} pending_t;

static pending_t s_pending[MAX_PENDING];

static void on_retry(void *arg) {
    esp_zigbee_lock_acquire(portMAX_DELAY);
    ezb_bdb_start_top_level_commissioning(s_retry_mode);
    esp_zigbee_lock_release();
}

static void retry(ezb_bdb_comm_mode_mask_t mode) {
    s_retry_mode = mode;
    esp_timer_start_once(s_retry_timer, RETRY_INTERVAL_US);
}

static void on_network_running(void) {
    ESP_LOGI(TAG, "Network 0x%04x on channel %d", ezb_nwk_get_panid(), ezb_nwk_get_current_channel());
    xSemaphoreGive(s_running);
}

static bool on_signal(const ezb_app_signal_t *signal) {
    ezb_app_signal_type_t type = ezb_app_signal_get_type(signal);
    const void *params = ezb_app_signal_get_params(signal);

    switch (type) {
    case EZB_ZDO_SIGNAL_SKIP_STARTUP:
        ezb_bdb_start_top_level_commissioning(EZB_BDB_MODE_INITIALIZATION);
        break;

    case EZB_BDB_SIGNAL_DEVICE_FIRST_START:
    case EZB_BDB_SIGNAL_DEVICE_REBOOT: {
        ezb_bdb_comm_status_t status = *(const ezb_bdb_comm_status_t *)params;
        if (status != EZB_BDB_STATUS_SUCCESS) {
            ESP_LOGW(TAG, "Start failed, status 0x%02x", status);
            retry(EZB_BDB_MODE_INITIALIZATION);
        } else if (ezb_bdb_is_factory_new()) {
            ezb_bdb_start_top_level_commissioning(EZB_BDB_MODE_NETWORK_FORMATION);
        } else {
            on_network_running();
        }
        break;
    }

    case EZB_BDB_SIGNAL_FORMATION: {
        ezb_bdb_comm_status_t status = *(const ezb_bdb_comm_status_t *)params;
        if (status != EZB_BDB_STATUS_SUCCESS) {
            ESP_LOGW(TAG, "Forming a network failed, status 0x%02x", status);
            retry(EZB_BDB_MODE_NETWORK_FORMATION);
        } else {
            on_network_running();
        }
        break;
    }

    case EZB_ZDO_SIGNAL_DEVICE_ANNCE: {
        const ezb_zdo_signal_device_annce_params_t *device = params;
        ESP_LOGI(TAG, "Device 0x%04x joined", device->short_addr);
        meo_radio_zigbee_post_joined(device->device_addr.u64);
        break;
    }

    case EZB_ZDO_SIGNAL_LEAVE_INDICATION: {
        const ezb_zdo_signal_leave_indication_params_t *device = params;
        if (device->leave_type != EZB_ZDO_LEAVE_TYPE_REJOIN) {
            ESP_LOGI(TAG, "Device 0x%04x left", device->short_addr);
            meo_radio_zigbee_post_left(device->device_addr.u64);
        }
        break;
    }

    default:
        ESP_LOGD(TAG, "Signal %s", ezb_app_signal_to_string(type));
        break;
    }
    return true;
}

static bool on_frame(const ezb_apsde_data_ind_t *ind) {
    bool zdo = ind->dst_endpoint == 0 && ind->profile_id == EZB_AF_ZDP_PROFILE_ID;
    bool zcl = ind->dst_endpoint == ENDPOINT || ind->dst_address.addr_mode == EZB_ADDR_MODE_GROUP;
    if (ind->status != 0 || !(zcl || (zdo && ind->cluster_id & 0x8000))) {
        return false;
    }

    ezb_extaddr_t addr;
    if (ind->src_address.addr_mode == EZB_ADDR_MODE_EXT) {
        addr = ind->src_address.u.extended_addr;
    } else if (ezb_address_extended_by_short(ind->src_address.u.short_addr, &addr) != EZB_ERR_NONE) {
        ESP_LOGW(TAG, "Dropped a frame from unknown device 0x%04x", ind->src_address.u.short_addr);
        return false;
    }
    if (ind->asdu_length > MEO_ZIGBEE_DATA_MAX) {
        ESP_LOGW(TAG, "Dropped a %u byte frame", ind->asdu_length);
        return false;
    }

    meo_zigbee_frame_t frame = {
        .addr = addr.u64,
        .endpoint = ind->src_endpoint,
        .cluster = ind->cluster_id,
        .length = ind->asdu_length,
    };
    memcpy(frame.data, ind->asdu, ind->asdu_length);
    meo_radio_zigbee_post_frame(&frame);
    return !zdo;
}

static bool lock_if_started(void) {
    return esp_zigbee_is_started() && esp_zigbee_lock_acquire(portMAX_DELAY);
}

static pending_t *find_pending(ezb_shortaddr_t addr, uint8_t endpoint, uint16_t cluster) {
    for (int i = 0; i < MAX_PENDING; i++) {
        pending_t *pending = &s_pending[i];
        if (pending->used && pending->addr == addr && pending->endpoint == endpoint && pending->cluster == cluster) {
            return pending;
        }
    }
    return NULL;
}

static void on_confirm(const ezb_apsde_data_confirm_t *confirm) {
    ezb_shortaddr_t addr = confirm->dst_address.u.short_addr;
    if (confirm->dst_address.addr_mode == EZB_ADDR_MODE_EXT && ezb_address_short_by_extended(&confirm->dst_address.u.extended_addr, &addr) != EZB_ERR_NONE) {
        return;
    }
    pending_t *pending = find_pending(addr, confirm->dst_endpoint, confirm->cluster_id);
    if (pending) {
        pending->used = false;
        meo_radio_zigbee_post_result(pending->seq, confirm->status == 0 ? MEO_ZIGBEE_OK : MEO_ZIGBEE_NOT_CONFIRMED);
    }
}

static meo_zigbee_result_t send_locked(uint32_t seq, const meo_zigbee_frame_t *frame) {
    const ezb_extaddr_t ext_addr = {.u64 = frame->addr};
    ezb_shortaddr_t addr;
    if (ezb_address_short_by_extended(&ext_addr, &addr) != EZB_ERR_NONE) {
        return MEO_ZIGBEE_UNKNOWN_DEVICE;
    }

    TickType_t now = xTaskGetTickCount();
    pending_t *slot = NULL;
    for (int i = 0; i < MAX_PENDING; i++) {
        if (s_pending[i].used && now - s_pending[i].sent > PENDING_TIMEOUT) {
            s_pending[i].used = false;
        }
        if (!s_pending[i].used) {
            slot = &s_pending[i];
        }
    }
    // Confirmations have no ID, so send one frame at a time to each device, endpoint and cluster
    if (!slot || find_pending(addr, frame->endpoint, frame->cluster)) {
        return MEO_ZIGBEE_FAILED;
    }

    bool zdo = frame->endpoint == 0;
    const ezb_apsde_data_req_t request = {
        .dst_address = EZB_ADDRESS_SHORT(addr),
        .src_endpoint = zdo ? 0 : ENDPOINT,
        .dst_endpoint = frame->endpoint,
        .cluster_id = frame->cluster,
        .profile_id = zdo ? EZB_AF_ZDP_PROFILE_ID : EZB_AF_HA_PROFILE_ID,
        .tx_options = EZB_APSDE_TX_OPT_ACK_TX | EZB_APSDE_TX_OPT_FRAG_PERMITTED,
        .asdu_length = frame->length,
        .asdu = (uint8_t *)frame->data,
    };
    *slot = (pending_t){.used = true, .sent = now, .seq = seq, .addr = addr, .endpoint = frame->endpoint, .cluster = frame->cluster};
    if (ezb_apsde_data_request(&request) != EZB_ERR_NONE) {
        slot->used = false;
        return MEO_ZIGBEE_FAILED;
    }
    return MEO_ZIGBEE_OK;
}

meo_zigbee_result_t meo_zigbee_send(uint32_t seq, const meo_zigbee_frame_t *frame) {
    if (!lock_if_started()) {
        return MEO_ZIGBEE_FAILED;
    }
    meo_zigbee_result_t result = send_locked(seq, frame);
    esp_zigbee_lock_release();
    return result;
}

static void on_leave_result(const ezb_zdo_nwk_mgmt_leave_req_result_t *result, void *ctx) {
    bool ok = result->error == EZB_ERR_NONE && result->rsp && result->rsp->status == 0;
    meo_radio_zigbee_post_result((uint32_t)ctx, ok ? MEO_ZIGBEE_OK : MEO_ZIGBEE_NOT_CONFIRMED);
}

meo_zigbee_result_t meo_zigbee_remove(uint32_t seq, uint64_t addr) {
    meo_zigbee_result_t result = MEO_ZIGBEE_OK;
    ezb_zdo_nwk_mgmt_leave_req_t request = {
        .field.device_addr.u64 = addr,
        .cb = on_leave_result,
        .user_ctx = (void *)seq,
    };
    if (!lock_if_started()) {
        return MEO_ZIGBEE_FAILED;
    }
    if (ezb_address_short_by_extended(&request.field.device_addr, &request.dst_nwk_addr) != EZB_ERR_NONE) {
        result = MEO_ZIGBEE_UNKNOWN_DEVICE;
    } else if (ezb_zdo_nwk_mgmt_leave_req(&request) != EZB_ERR_NONE) {
        result = MEO_ZIGBEE_FAILED;
    }
    esp_zigbee_lock_release();
    return result;
}

meo_zigbee_result_t meo_zigbee_permit_join(uint8_t seconds) {
    if (!lock_if_started()) {
        return MEO_ZIGBEE_FAILED;
    }
    ezb_err_t err = seconds ? ezb_bdb_open_network(seconds) : ezb_bdb_close_network();
    esp_zigbee_lock_release();
    return err == EZB_ERR_NONE ? MEO_ZIGBEE_OK : MEO_ZIGBEE_FAILED;
}

static void run(void *arg) {
    const esp_zigbee_config_t config = {
        .device_config =
            {
                .device_type = EZB_NWK_DEVICE_TYPE_COORDINATOR,
                .zczr_config.max_children = MAX_CHILDREN,
            },
        .platform_config =
            {
                .storage_partition_name = "nvs",
                .radio_config.radio_mode = ESP_ZIGBEE_RADIO_MODE_NATIVE,
            },
    };
    ESP_ERROR_CHECK(esp_zigbee_init(&config));

    ezb_aps_secur_enable_distributed_security(false);
    ESP_ERROR_CHECK(ezb_bdb_set_primary_channel_set(ALL_CHANNELS));
    ESP_ERROR_CHECK(ezb_app_signal_add_handler(on_signal));
    ezb_apsde_data_indication_handler_register(on_frame);
    ezb_apsde_data_confirm_handler_register(on_confirm);

    ezb_zha_custom_gateway_config_t gateway = EZB_ZHA_CUSTOM_GATEWAY_CONFIG();
    ezb_af_device_desc_t device = ezb_af_create_device_desc();
    ESP_ERROR_CHECK(ezb_af_device_add_endpoint_desc(device, ezb_zha_create_custom_gateway(ENDPOINT, &gateway)));
    ESP_ERROR_CHECK(ezb_af_device_desc_register(device));

    ESP_ERROR_CHECK(esp_zigbee_start(false));
    esp_zigbee_launch_mainloop();
    vTaskDelete(NULL);
}

meo_err_t meo_zigbee_start(void) {
    s_running = xSemaphoreCreateBinary();
    const esp_timer_create_args_t timer = {.callback = on_retry, .name = "meo_zigbee_retry"};
    const esp_ieee802154_coex_config_t normal_priority = esp_ieee802154_get_coex_config();
    esp_ieee802154_set_coex_config((esp_ieee802154_coex_config_t){.idle = IEEE802154_HIGH, .txrx = IEEE802154_HIGH, .txrx_at = IEEE802154_HIGH});
    if (!s_running || esp_timer_create(&timer, &s_retry_timer) != ESP_OK || xTaskCreate(run, "zigbee", 8192, NULL, 5, NULL) != pdPASS) {
        return MEO_ERR_NO_MEM;
    }
    xSemaphoreTake(s_running, portMAX_DELAY);
    esp_ieee802154_set_coex_config(normal_priority);
    return MEO_OK;
}
