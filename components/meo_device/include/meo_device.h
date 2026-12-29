#pragma once

#include "meo_device_type.h"
#include "meo_err.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MEO_DEVICE_STATE_PAIRING = 0,
    MEO_DEVICE_STATE_CONNECTING = 1,
    MEO_DEVICE_STATE_CONNECTED = 2,
} meo_device_state_t;

typedef struct {
    const char *model;
    const char *fw_version;
} meo_device_config_t;

typedef meo_err_t (*meo_write_cb)(uint8_t channel, int16_t value);
typedef meo_err_t (*meo_action_cb)(int16_t value);
typedef void (*meo_device_state_cb)(meo_device_state_t state);

meo_err_t meo_device_init(const meo_device_config_t *config, meo_device_state_cb on_device_state);

uint8_t meo_device_add_prop(meo_prop_type_t type, meo_write_cb on_write, uint8_t channel);
void meo_device_add_action(meo_act_type_t type, meo_action_cb on_invoke);

meo_err_t meo_device_start(void);
meo_err_t meo_device_notify(uint8_t prop, int16_t value);

#ifdef __cplusplus
}
#endif
