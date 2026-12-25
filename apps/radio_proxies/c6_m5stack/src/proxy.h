#pragma once

#include <stddef.h>
#include <stdint.h>

#include "zigbee.h"

// Translates between the hub's JSON messages and the Zigbee radio, on a task of its own. The MQTT
// and Zigbee tasks each hold their library's lock while they call in here, so these functions only
// queue: calling the other library directly could deadlock.

void proxy_start(void);

// A request from the hub
void proxy_handle_request(const char *payload, size_t length);

// Reports from the radio
void proxy_post_result(uint32_t seq, zigbee_result_t result);
void proxy_post_joined(uint64_t addr);
void proxy_post_left(uint64_t addr);
void proxy_post_frame(const zigbee_frame_t *frame);
