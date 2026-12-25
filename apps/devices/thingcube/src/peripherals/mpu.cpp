#include "mpu.h"

#include <math.h>

#include "../pins.h"

static const int TIMEOUT_MS = 100;

static i2c_master_dev_handle_t dev = nullptr;

static bool writeReg(uint8_t reg, uint8_t value) {
    uint8_t data[] = {reg, value};
    return i2c_master_transmit(dev, data, sizeof(data), TIMEOUT_MS) == ESP_OK;
}

bool mpuBegin(i2c_master_bus_handle_t bus) {
    if (i2c_master_probe(bus, MPU6050_ADDR, TIMEOUT_MS) != ESP_OK) {
        return false;
    }
    i2c_device_config_t config = {};
    config.device_address = MPU6050_ADDR;
    config.scl_speed_hz = 100000;
    if (i2c_master_bus_add_device(bus, &config, &dev) != ESP_OK) {
        return false;
    }
    bool ok = writeReg(0x6B, 0x01) && // PWR_MGMT_1: wake up, clock from the X gyro
              writeReg(0x1B, 0x08) && // GYRO_CONFIG: +-500 deg/s
              writeReg(0x1C, 0x00);   // ACCEL_CONFIG: +-2 g
    if (!ok) {
        i2c_master_bus_rm_device(dev);
        dev = nullptr;
    }
    return ok;
}

bool mpuRead(MpuReading &out) {
    if (!dev) {
        return false;
    }

    // ACCEL_XOUT_H: accel, temperature and gyro follow each other, big-endian
    uint8_t reg = 0x3B;
    uint8_t raw[14];
    if (i2c_master_transmit_receive(dev, &reg, 1, raw, sizeof(raw), TIMEOUT_MS) != ESP_OK) {
        return false;
    }
    auto word = [&raw](int i) { return (float)(int16_t)(raw[i * 2] << 8 | raw[i * 2 + 1]); };

    const float ACCEL = 9.80665f / 16384;            // at +-2 g
    const float GYRO = (float)M_PI / 180.0f / 65.5f; // at +-500 deg/s
    out.ax = word(0) * ACCEL;
    out.ay = word(1) * ACCEL;
    out.az = word(2) * ACCEL;
    out.tempC = word(3) / 340 + 36.53f;
    out.gx = word(4) * GYRO;
    out.gy = word(5) * GYRO;
    out.gz = word(6) * GYRO;
    return true;
}
