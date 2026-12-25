#pragma once

#include <stdint.h>

// The board button on SW_PIN.

void button_begin(void);

// Returns 1 (single), 2 (double) or 3 (long press) once a gesture completes, else 0. Must be
// polled at least every 10 ms.
int16_t button_poll(void);
