#pragma once

#include "meo_err.h"
#include <stdint.h>

#define MEO_ZIGBEE_DATA_MAX 256

// Error codes from docs/json/mqtt/radio-proxy-messages.json in the meo repo
typedef enum {
    MEO_ZIGBEE_OK = 0,
    MEO_ZIGBEE_INVALID_REQUEST = 1,
    MEO_ZIGBEE_UNKNOWN_DEVICE = 2,
    MEO_ZIGBEE_NOT_CONFIRMED = 3,
    MEO_ZIGBEE_FAILED = 4,
} meo_zigbee_result_t;

typedef struct {
    uint64_t addr;
    uint8_t endpoint;
    uint16_t cluster;
    uint16_t length;
    uint8_t data[MEO_ZIGBEE_DATA_MAX];
} meo_zigbee_frame_t;

meo_err_t meo_zigbee_start(void);

meo_zigbee_result_t meo_zigbee_permit_join(uint8_t seconds);

meo_zigbee_result_t meo_zigbee_remove(uint32_t seq, uint64_t addr);
meo_zigbee_result_t meo_zigbee_send(uint32_t seq, const meo_zigbee_frame_t *frame);
