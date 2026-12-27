#pragma once

#include <stdint.h>

// Zigbee coordinator. Forms a network on the first boot and resumes it on later ones, closed to new
// devices. Reports what happens on it to the proxy.

#define MEO_ZIGBEE_DATA_MAX 256

// The values are the error codes in specs__radio_proxy.md in the meo repo
typedef enum {
    MEO_ZIGBEE_OK = 0,
    MEO_ZIGBEE_INVALID_REQUEST = 1,
    MEO_ZIGBEE_UNKNOWN_DEVICE = 2,
    MEO_ZIGBEE_NOT_CONFIRMED = 3,
    MEO_ZIGBEE_FAILED = 4,
} meo_zigbee_result_t;

// A raw ZCL frame, or a ZDO frame when the endpoint is 0
typedef struct {
    uint64_t addr;    // IEEE address of the device
    uint8_t endpoint; // on the device
    uint16_t cluster;
    uint16_t length;
    uint8_t data[MEO_ZIGBEE_DATA_MAX];
} meo_zigbee_frame_t;

void meo_zigbee_start(void);

// Let devices join for this many seconds; 0 closes the network
meo_zigbee_result_t meo_zigbee_permit_join(uint8_t duration);

// Both return MEO_ZIGBEE_OK once started, and then report the result to the proxy under seq
meo_zigbee_result_t meo_zigbee_remove(uint32_t seq, uint64_t addr);
meo_zigbee_result_t meo_zigbee_send(uint32_t seq, const meo_zigbee_frame_t *frame);
