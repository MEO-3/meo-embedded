#pragma once

#include <driver/i2c_master.h>
#include <stdint.h>

// ThingBot actuators on the PCA9685. Setters return false for an out-of-range index or value, or
// if the chip does not answer.

bool pcaBegin(i2c_master_bus_handle_t bus);   // all outputs start off
bool pcaMotor(uint8_t idx, int16_t speed);    // -100..100 %, negative is reverse
bool pcaServo(uint8_t idx, int16_t angle);    // 0..180 deg
bool pcaBuzzer(int16_t volume);               // 0..100 %, the level the next beep plays at
bool pcaBeep();                               // one short beep at the set volume
bool pcaLed(uint8_t idx, int16_t brightness); // 0..100 %
