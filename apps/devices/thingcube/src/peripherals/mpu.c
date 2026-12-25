#include "mpu.h"

#include <math.h>

#include "../pins.h"

static const int TIMEOUT_MS = 100;

static i2c_master_dev_handle_t dev = NULL;

static bool write_reg(uint8_t reg, uint8_t value) {
    uint8_t data[] = {reg, value};
    return i2c_master_transmit(dev, data, sizeof(data), TIMEOUT_MS) == ESP_OK;
}

bool mpu_begin(i2c_master_bus_handle_t bus) {
    if (i2c_master_probe(bus, MPU6050_ADDR, TIMEOUT_MS) != ESP_OK) {
        return false;
    }
    const i2c_device_config_t config = {.device_address = MPU6050_ADDR, .scl_speed_hz = 100000};
    if (i2c_master_bus_add_device(bus, &config, &dev) != ESP_OK) {
        return false;
    }
    bool ok = write_reg(0x6B, 0x01) && // PWR_MGMT_1: wake up, clock from the X gyro
              write_reg(0x1B, 0x08) && // GYRO_CONFIG: +-500 deg/s
              write_reg(0x1C, 0x00);   // ACCEL_CONFIG: +-2 g
    if (!ok) {
        i2c_master_bus_rm_device(dev);
        dev = NULL;
    }
    return ok;
}

// The big-endian 16-bit value at word i
static float word(const uint8_t *raw, int i) {
    return (int16_t)(raw[i * 2] << 8 | raw[i * 2 + 1]);
}

bool mpu_read(mpu_reading_t *out) {
    if (!dev) {
        return false;
    }

    // ACCEL_XOUT_H: accel, temperature and gyro follow each other, big-endian
    uint8_t reg = 0x3B;
    uint8_t raw[14];
    if (i2c_master_transmit_receive(dev, &reg, 1, raw, sizeof(raw), TIMEOUT_MS) != ESP_OK) {
        return false;
    }

    const float ACCEL = 9.80665f / 16384;            // at +-2 g
    const float GYRO = (float)M_PI / 180.0f / 65.5f; // at +-500 deg/s
    out->ax = word(raw, 0) * ACCEL;
    out->ay = word(raw, 1) * ACCEL;
    out->az = word(raw, 2) * ACCEL;
    out->temp_c = word(raw, 3) / 340 + 36.53f;
    out->gx = word(raw, 4) * GYRO;
    out->gy = word(raw, 5) * GYRO;
    out->gz = word(raw, 6) * GYRO;
    return true;
}
