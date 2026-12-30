#pragma once

#include "meo_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MEO_RADIOPROXY_STATE_PAIRING = 0,
    MEO_RADIOPROXY_STATE_CONNECTING = 1,
    MEO_RADIOPROXY_STATE_CONNECTED = 2,
} meo_radioproxy_state_t;

typedef struct {
    const char *model;
    const char *fw_version;
} meo_radioproxy_config_t;

/** Runs on the MQTT task, so it must not block. */
typedef void (*meo_radioproxy_state_cb)(meo_radioproxy_state_t state);

meo_err_t meo_radioproxy_init(const meo_radioproxy_config_t *config, meo_radioproxy_state_cb on_state);
meo_err_t meo_radioproxy_start(void);

/** Erases the config and the Zigbee network, then restarts the board. Returns only on failure. */
meo_err_t meo_radioproxy_reset(void);

#ifdef __cplusplus
}
#endif
