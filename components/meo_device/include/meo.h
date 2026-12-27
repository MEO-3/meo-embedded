#pragma once

#include "meo_types.h"
#include <esp_err.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// A MEO device. It runs in its own task, and every handler is called on that task, one at a time.

// Properties and actions together
#define MEO_MAX_DECLS 16

// Runs a write from the edge. channel is the number given to meo_add_prop. Returning false reports
// a failure to the edge.
typedef bool (*meo_write_fn)(uint8_t channel, int16_t value);
typedef bool (*meo_action_fn)(int16_t value); // value is 0 when the edge sends none

// Add everything before meo_start, always in the same order. Changing what is added requires
// re-provisioning. A mistake here is logged, and makes meo_start fail.

// Returns the id to pass to meo_notify. on_write is NULL if the edge cannot write the property.
uint8_t meo_add_prop(meo_prop_type_t type, meo_write_fn on_write, uint8_t channel);

void meo_add_action(meo_act_type_t type, meo_action_fn on_invoke);

// The strings must stay valid while the device runs.
typedef struct {
    const char *model;      // default "MEO Device"
    const char *fw_version; // default "0.0.0"

    // Called with true once the edge can reach the device and with false when the link drops. No
    // write or action handler runs between a false and the next true.
    void (*on_online)(bool online);

    // Development only: override the provisioned network and broker
    const char *wifi_ssid;
    const char *wifi_pass;
    const char *broker_host;
    uint16_t broker_port; // default 1883
} meo_config_t;

// Start storage, Wi-Fi, BLE provisioning and the device task. Returns without waiting for a
// connection. ESP_ERR_INVALID_ARG if an added property or action is not allowed.
esp_err_t meo_start(const meo_config_t *config);

// The rest are safe to call from any task.

// Publish the value of a property, which is also what the edge reads from then on. Send decimals scaled x100 (23.45 -> 2345).
// Returns false while offline or for an unknown id.
bool meo_notify(uint8_t prop, int16_t value);

bool meo_is_provisioned(void); // has joined Wi-Fi since boot
bool meo_is_wifi_connected(void);
bool meo_is_mqtt_connected(void);

#ifdef __cplusplus
}
#endif
