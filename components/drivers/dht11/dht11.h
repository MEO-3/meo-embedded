#pragma once

#include <driver/gpio.h>
#include <stdbool.h>

// DHT11 temperature and humidity sensor.

// Read the sensor. It drops reads routinely, so on failure this returns false and leaves the
// outputs as they were. The sensor needs about 2 s between reads.
bool dht11_read(gpio_num_t pin, float *temp_c, float *humidity);
