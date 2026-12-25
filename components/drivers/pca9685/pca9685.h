#pragma once

#include <driver/i2c_master.h>
#include <stdbool.h>
#include <stdint.h>

// PCA9685 16-channel PWM driver at address 0x40, running at 60 Hz.

#define PCA9685_CHANNELS 16
#define PCA9685_DUTY_MAX 4095

// All outputs start off. Returns false if the chip does not answer.
bool pca9685_begin(i2c_master_bus_handle_t bus);

// Hold the output high for the first `duty` of the period's 4096 ticks. Returns false for an
// out-of-range channel or duty, or if the chip does not answer.
bool pca9685_set_duty(uint8_t channel, uint16_t duty);
