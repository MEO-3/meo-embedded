#pragma once

#include <driver/i2c_master.h>

// SSD1306 0.96" 128x64 OLED.

bool oledBegin(i2c_master_bus_handle_t bus);

// Replace the whole screen with up to 4 lines of text, 21 characters each. Pass nullptr to leave
// a line blank.
void oledText(const char *l1, const char *l2 = nullptr, const char *l3 = nullptr,
              const char *l4 = nullptr);
