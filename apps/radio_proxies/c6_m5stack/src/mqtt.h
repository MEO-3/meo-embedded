#pragma once

// Link to the hub's broker. Reconnects by itself, reports the proxy's state, and hands requests to
// the proxy.

void mqtt_start(void);

// Publish to this topic under the proxy's own. The message is dropped while disconnected.
void mqtt_publish(const char *topic, const char *payload);
