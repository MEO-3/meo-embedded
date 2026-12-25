#pragma once

#include <driver/gpio.h>

// ThingCube pin map — ESP32-C3-DevKitC-02.

// Shared I2C bus: MPU6050 + SSD1306 0.96" OLED.
// GPIO8 doubles as the onboard RGB LED — don't drive it while I2C is up.
#define SDA_PIN GPIO_NUM_8
#define SCL_PIN GPIO_NUM_9

#define MPU6050_ADDR 0x68 // AD0 low
#define OLED_ADDR 0x3C    // some modules use 0x3D (jumper on the back)

#define DHT11_PIN GPIO_NUM_3
