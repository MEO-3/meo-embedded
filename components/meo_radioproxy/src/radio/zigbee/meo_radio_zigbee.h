#pragma once

#include "meo_err.h"
#include "radio/zigbee/meo_zigbee.h"
#include <stddef.h>
#include <stdint.h>

meo_err_t meo_radio_zigbee_start(void);

void meo_radio_zigbee_handle_request(const char *payload, size_t length);
void meo_radio_zigbee_post_result(uint32_t seq, meo_zigbee_result_t result);
void meo_radio_zigbee_post_joined(uint64_t addr);
void meo_radio_zigbee_post_left(uint64_t addr);
void meo_radio_zigbee_post_frame(const meo_zigbee_frame_t *frame);
