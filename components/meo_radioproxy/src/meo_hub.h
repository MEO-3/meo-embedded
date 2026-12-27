#pragma once

#include "meo_radioproxy.h"

// Link to the hub's broker. Reconnects by itself, reports the proxy's state, and hands requests to
// the proxy.

void meo_hub_start(const meo_radioproxy_config_t *config);

// Publish to this topic under the proxy's own. The message is dropped while disconnected.
void meo_hub_publish(const char *topic, const char *payload);
