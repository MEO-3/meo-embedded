#pragma once

#include <stdint.h>

// Zigbee coordinator. Forms a network on the first boot and resumes it on later ones, closed to new
// devices. Reports what happens on it to the proxy.

#define ZIGBEE_DATA_MAX 256

// The values are the error codes in specs__radio_proxy.md in the meo repo
typedef enum {
    ZIGBEE_OK = 0,
    ZIGBEE_INVALID_REQUEST = 1,
    ZIGBEE_UNKNOWN_DEVICE = 2,
    ZIGBEE_NOT_CONFIRMED = 3,
    ZIGBEE_FAILED = 4,
} zigbee_result_t;

// A raw ZCL frame, or a ZDO frame when the endpoint is 0
typedef struct {
    uint64_t addr;    // IEEE address of the device
    uint8_t endpoint; // on the device
    uint16_t cluster;
    uint16_t length;
    uint8_t data[ZIGBEE_DATA_MAX];
} zigbee_frame_t;

void zigbee_start(void);

// Let devices join for this many seconds; 0 closes the network
zigbee_result_t zigbee_permit_join(uint8_t duration);

// Both return ZIGBEE_OK once started, and then report the result to the proxy under seq
zigbee_result_t zigbee_remove(uint32_t seq, uint64_t addr);
zigbee_result_t zigbee_send(uint32_t seq, const zigbee_frame_t *frame);
