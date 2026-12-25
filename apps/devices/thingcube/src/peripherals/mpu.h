#pragma once

#include <driver/i2c_master.h>

// MPU6050 6-axis IMU.

struct MpuReading {
    float ax, ay, az; // m/s^2
    float gx, gy, gz; // rad/s
    float tempC;      // die temperature, not ambient — use the DHT11 for that
};

bool mpuBegin(i2c_master_bus_handle_t bus);
bool mpuRead(MpuReading &out);
