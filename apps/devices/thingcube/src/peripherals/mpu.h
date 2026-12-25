#pragma once

#include <driver/i2c_master.h>
#include <stdbool.h>

// MPU6050 6-axis IMU.

typedef struct {
    float ax, ay, az; // m/s^2
    float gx, gy, gz; // rad/s
    float temp_c;     // die temperature, not ambient — use the DHT11 for that
} mpu_reading_t;

bool mpu_begin(i2c_master_bus_handle_t bus);
bool mpu_read(mpu_reading_t *out);
