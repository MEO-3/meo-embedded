#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The messages exchanged with the edge about the declared properties and actions.

// Call before the broker connection starts
void meo_msg_set_dev_id(const char *dev_id);

// Follow the broker connection. go_online returns false if it cannot subscribe to requests.
bool meo_msg_go_online(void);
void meo_msg_go_offline(void);
bool meo_msg_is_online(void);

// Run a request from the edge and reply to it
void meo_msg_handle_request(const char *payload, size_t length);

// Safe to call from any task
bool meo_msg_notify(uint8_t idx, int16_t value);
