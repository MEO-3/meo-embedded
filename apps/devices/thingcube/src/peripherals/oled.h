#pragma once

#include <driver/i2c_master.h>
#include <stdbool.h>

// SSD1306 0.96" 128x64 OLED.

bool oled_init(i2c_master_bus_handle_t bus);

// Replace the whole screen with up to 4 lines of text, 21 characters each. Pass NULL to leave
// a line blank.
void oled_show_text(const char *l1, const char *l2, const char *l3, const char *l4);
