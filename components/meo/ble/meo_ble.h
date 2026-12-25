#pragma once

#include <host/ble_gatt.h>
#include <stdbool.h>

// The BLE stack as a peripheral that advertises one service.

// Start the stack with this advertised name; one over 29 characters is cut. services is a NimBLE
// service table and must stay valid; the first one is advertised.
bool meo_ble_start(const char *name, const struct ble_gatt_svc_def *services);

// While advertising is on it resumes after a client disconnects
void meo_ble_start_advertising(void);
void meo_ble_stop_advertising(void);
