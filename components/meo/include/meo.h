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

// idx is the entry's index in its table. Returning false reports a failure to the edge.
typedef bool (*meo_write_fn)(uint8_t idx, int16_t value);
typedef int16_t (*meo_read_fn)(uint8_t idx);
typedef bool (*meo_invoke_fn)(uint8_t idx, int16_t value); // value is 0 when the edge sends none

// Either handler may be NULL: a read without one answers the last value written or sent (0 after
// boot), a write without one is refused.
typedef struct {
    meo_prop_type_t type;
    meo_write_fn on_write;
    meo_read_fn on_read;
} meo_prop_t;

typedef struct {
    meo_act_type_t type;
    meo_invoke_fn on_invoke;
} meo_act_t;

// The tables and strings must stay valid while the device runs. Changing the tables after
// provisioning requires re-provisioning.
typedef struct {
    const char *model;      // default "MEO Device"
    const char *fw_version; // default "0.0.0"
    const meo_prop_t *props;
    uint8_t prop_count;
    const meo_act_t *acts;
    uint8_t act_count;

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
// connection. ESP_ERR_INVALID_ARG if a table entry is not allowed.
esp_err_t meo_start(const meo_config_t *config);

// The rest are safe to call from any task.

// Publish the value of the property at this index. Send decimals scaled x100 (23.45 -> 2345).
// Returns false while offline or for an undeclared index.
bool meo_notify(uint8_t idx, int16_t value);

bool meo_is_provisioned(void); // has joined Wi-Fi since boot
bool meo_is_wifi_connected(void);
bool meo_is_mqtt_connected(void);

#ifdef __cplusplus
}
#endif
