#include "meo.h"
#include "meo_ble.h"
#include "meo_declaration.h"
#include "meo_event.h"
#include "meo_mqtt.h"
#include "meo_msg.h"
#include "meo_provision.h"
#include "meo_storage.h"
#include "meo_wifi.h"
#include <esp_log.h>
#include <esp_mac.h>
#include <freertos/task.h>
#include <stdatomic.h>
#include <stdio.h>

static const char *TAG = "DEVICE";

#define JOIN_TIMEOUT_MS 15000

static meo_config_t s_config;
static bool s_started;
static atomic_bool s_provisioned;

static bool s_joining; // waiting up to JOIN_TIMEOUT_MS for Wi-Fi
static TickType_t s_join_start;

static void on_wifi(bool connected) {
    meo_event_post(connected ? MEO_EVENT_WIFI_UP : MEO_EVENT_WIFI_LOST);
}

static void on_mqtt(bool connected) {
    meo_event_post(connected ? MEO_EVENT_MQTT_UP : MEO_EVENT_MQTT_DOWN);
}

// Open provisioning so the edge can send another network. Wi-Fi keeps retrying meanwhile, so the
// device also recovers when its network comes back.
static void join_failed(void) {
    s_joining = false;
    meo_provision_set_state(MEO_PROVISION_WIFI_FAILED);
    meo_ble_start_advertising();
    ESP_LOGW(TAG, "Wi-Fi connection failed; BLE advertising");
}

static void join(const char *ssid, const char *password) {
    s_join_start = xTaskGetTickCount();
    s_joining = true;
    if (!meo_wifi_connect(ssid, password)) {
        join_failed();
    }
}

// Join the network saved by BLE provisioning, or advertise if there is none.
static void join_stored(void) {
    meo_net_config_t net;
    if (!meo_storage_load(&net)) {
        meo_ble_start_advertising();
        ESP_LOGI(TAG, "Not provisioned; BLE advertising");
        return;
    }
    join(net.ssid, net.password);
}

// The id comes from storage, the broker from the app's config or storage. Without an id messaging
// stays off, but the device still runs.
static void start_msg(void) {
    meo_net_config_t net;
    if (!meo_storage_load(&net)) {
        ESP_LOGW(TAG, "No device id stored; messaging disabled (re-provision)");
        return;
    }
    const char *host = net.broker_host;
    uint16_t port = net.broker_port;
    if (s_config.broker_host) {
        host = s_config.broker_host;
        port = s_config.broker_port;
    }

    meo_msg_set_dev_id(net.dev_id);
    const esp_mqtt_client_config_t mqtt = {
        .broker.address.hostname = host,
        .broker.address.port = port,
        .broker.address.transport = MQTT_TRANSPORT_OVER_TCP,
        .credentials.client_id = net.dev_id,
    };
    if (meo_mqtt_start(&mqtt, on_mqtt, meo_event_post_request)) {
        ESP_LOGI(TAG, "Messaging starting as %s (broker %s:%u)", net.dev_id, host, port);
    } else {
        ESP_LOGE(TAG, "Messaging init failed");
    }
}

static void go_offline(void) {
    if (!meo_msg_is_online()) {
        return;
    }
    meo_msg_go_offline();
    ESP_LOGW(TAG, "Offline");
    if (s_config.on_online) {
        s_config.on_online(false);
    }
}

static void handle_event(const meo_event_t *event) {
    switch (event->type) {
    case MEO_EVENT_NETWORK_CONFIG:
        // Once provisioned, a new config is only stored; it takes effect on the next boot
        if (!s_provisioned) {
            meo_provision_set_state(MEO_PROVISION_CONNECTING);
            join_stored();
        }
        break;

    case MEO_EVENT_WIFI_UP:
        s_joining = false;
        meo_provision_set_state(MEO_PROVISION_CONNECTED);
        meo_ble_stop_advertising();
        ESP_LOGI(TAG, "Wi-Fi connected");
        if (!s_provisioned) {
            s_provisioned = true;
            start_msg();
        }
        break;

    case MEO_EVENT_WIFI_LOST:
        // Reported well before the MQTT client would notice. Its connection may outlive a short
        // drop, so restart it to get an MQTT_UP again.
        if (meo_msg_is_online()) {
            go_offline();
            meo_mqtt_reconnect();
        }
        break;

    case MEO_EVENT_MQTT_UP:
        // Wi-Fi may have dropped since this event was posted
        if (meo_wifi_is_connected() && meo_msg_go_online()) {
            if (s_config.on_online) {
                s_config.on_online(true);
            }
        } else {
            meo_mqtt_reconnect();
        }
        break;

    case MEO_EVENT_MQTT_DOWN:
        go_offline();
        break;

    case MEO_EVENT_REQUEST:
        // Dropped once offline: a late command must not run after the offline handler
        if (meo_msg_is_online()) {
            meo_msg_handle_request(event->payload, event->length);
        }
        break;
    }
}

static void run(void *arg) {
    if (s_config.wifi_ssid) {
        join(s_config.wifi_ssid, s_config.wifi_pass ? s_config.wifi_pass : "");
    } else {
        join_stored();
    }

    meo_event_t event;
    while (true) {
        TickType_t wait = portMAX_DELAY;
        if (s_joining) {
            TickType_t elapsed = xTaskGetTickCount() - s_join_start;
            TickType_t timeout = pdMS_TO_TICKS(JOIN_TIMEOUT_MS);
            wait = elapsed < timeout ? timeout - elapsed : 0;
        }
        if (meo_event_wait(&event, wait)) {
            handle_event(&event);
        } else {
            join_failed();
        }
    }
}

esp_err_t meo_start(const meo_config_t *config) {
    if (s_started) {
        return ESP_ERR_INVALID_STATE;
    }
    s_started = true;

    s_config = *config;
    if (!s_config.model || !s_config.model[0]) {
        s_config.model = "MEO Device";
    }
    if (!s_config.fw_version || !s_config.fw_version[0]) {
        s_config.fw_version = "0.0.0";
    }
    if (!s_config.broker_port) {
        s_config.broker_port = 1883;
    }
    if (!meo_declaration_close()) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!meo_event_init() || !meo_storage_init()) {
        ESP_LOGE(TAG, "Storage init failed");
        return ESP_FAIL;
    }
    if (!meo_wifi_init(on_wifi)) {
        ESP_LOGE(TAG, "Wi-Fi init failed");
        return ESP_FAIL;
    }

    static char info[MEO_DECLARATION_REPORT_MAX + 8]; // cJSON wants a few bytes to spare
    if (!meo_declaration_report(s_config.model, s_config.fw_version, info, sizeof(info))) {
        // Served empty, so the edge cannot provision the device
        ESP_LOGE(TAG, "Device info report over %d B; shorten the model name", MEO_DECLARATION_REPORT_MAX);
        info[0] = '\0';
    }

    // The end of the MAC tells devices of one model apart. A long model is cut to keep it, since a
    // BLE name holds 29 characters.
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char name[30];
    snprintf(name, sizeof(name), "%.24s %02X%02X", s_config.model, mac[4], mac[5]);
    if (!meo_provision_start(name, info)) {
        ESP_LOGE(TAG, "BLE provisioning init failed");
        return ESP_FAIL;
    }
    return xTaskCreate(run, "meo", 6144, NULL, 5, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

bool meo_notify(uint8_t prop, int16_t value) {
    return meo_msg_notify(prop, value);
}

bool meo_is_provisioned(void) {
    return s_provisioned;
}

bool meo_is_wifi_connected(void) {
    return meo_wifi_is_connected();
}

bool meo_is_mqtt_connected(void) {
    return meo_msg_is_online();
}
