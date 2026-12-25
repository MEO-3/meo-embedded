#pragma once

#include <stdbool.h>

// Wi-Fi station. Joins the network set in menuconfig and reconnects by itself.

// Returns false if no network is set
bool wifi_start(void);
