#include "meo_radioproxy.h"
#include "radioproxy.h"
#include <esp_log.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const char *TAG = "MEO_RADIOPROXY";

static meo_radioproxy_config_t s_config;
static meo_radioproxy_state_cb s_on_state;
static meo_radioproxy_state_t s_state;

static void set_state(meo_radioproxy_state_t state) {
    static const char *const NAMES[] = {"pairing", "connecting", "connected"};
    s_state = state;
    ESP_LOGI(TAG, "State: %s", NAMES[state]);
    if (s_on_state) {
        s_on_state(state);
    }
}

static void on_mqtt_connection(bool connected) {
    meo_radioproxy_state_t state = connected ? MEO_RADIOPROXY_STATE_CONNECTED : MEO_RADIOPROXY_STATE_CONNECTING;
    if (state != s_state) {
        set_state(state);
    }
}

static void connect(void *arg) {
    if (radioproxy_connect_wifi() != MEO_OK || radioproxy_start_zigbee() != MEO_OK || radioproxy_connect_mqtt(&s_config, on_mqtt_connection) != MEO_OK) {
        ESP_LOGE(TAG, "Startup failed; restarting");
        esp_restart();
    }
    vTaskDelete(NULL);
}

meo_err_t meo_radioproxy_init(const meo_radioproxy_config_t *config, meo_radioproxy_state_cb on_state) {
    s_config = *config;
    s_on_state = on_state;
    meo_err_t err = radioproxy_load_config();
    if (err == MEO_OK) {
        err = radioproxy_erase_zigbee_if_hub_changed();
    }
    return err;
}

meo_err_t meo_radioproxy_start(void) {
    if (!radioproxy_has_config()) {
        set_state(MEO_RADIOPROXY_STATE_PAIRING);
        return MEO_OK;
    }
    set_state(MEO_RADIOPROXY_STATE_CONNECTING);
    if (xTaskCreate(connect, "connect", 4096, NULL, 5, NULL) != pdPASS) {
        return MEO_ERR_NO_MEM;
    }
    return MEO_OK;
}

meo_err_t meo_radioproxy_reset(void) {
    meo_err_t err = radioproxy_erase_config();
    if (err == MEO_OK) {
        esp_restart();
    }
    return err;
}
