#pragma once

#include "meo.h"
#include <stddef.h>

// The property and action tables, and the messages exchanged with the edge about them.

// Returns false if an entry is not allowed. The tables must stay valid.
bool meo_msg_init(const meo_prop_t *props, uint8_t prop_count, const meo_act_t *acts, uint8_t act_count);

// The access the device declares for this property: its type's, without write if it has no handler
uint8_t meo_msg_prop_access(const meo_prop_t *prop);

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
