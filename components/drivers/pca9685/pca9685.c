#include "pca9685.h"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const uint8_t PCA9685_ADDR = 0x40;
static const int TIMEOUT_MS = 100;

static const uint8_t REG_MODE1 = 0x00;
static const uint8_t REG_LED0 = 0x06; // 4 registers per channel
static const uint8_t REG_ALL_OFF_H = 0xFD;
static const uint8_t REG_PRESCALE = 0xFE;

static const uint8_t MODE1_SLEEP = 0x10;
static const uint8_t MODE1_AUTO_INCREMENT = 0x20;

static i2c_master_dev_handle_t dev = NULL;

static bool write_reg(uint8_t reg, uint8_t value) {
    uint8_t data[] = {reg, value};
    return i2c_master_transmit(dev, data, sizeof(data), TIMEOUT_MS) == ESP_OK;
}

bool pca9685_begin(i2c_master_bus_handle_t bus) {
    if (i2c_master_probe(bus, PCA9685_ADDR, TIMEOUT_MS) != ESP_OK) {
        return false;
    }
    const i2c_device_config_t config = {.device_address = PCA9685_ADDR, .scl_speed_hz = 100000};
    if (i2c_master_bus_add_device(bus, &config, &dev) != ESP_OK) {
        return false;
    }

    // The chip keeps its outputs through an ESP32 reset, so turn them off first. Analog servos
    // expect ~60 Hz: 25 MHz / (4096 * 60) - 1 = 101. The prescaler only changes during sleep.
    bool ok = write_reg(REG_ALL_OFF_H, 0x10) && write_reg(REG_MODE1, MODE1_SLEEP) && write_reg(REG_PRESCALE, 101) && write_reg(REG_MODE1, MODE1_AUTO_INCREMENT);
    vTaskDelay(pdMS_TO_TICKS(10)); // the oscillator needs 500 us to start
    return ok;
}

bool pca9685_set_duty(uint8_t channel, uint16_t duty) {
    if (!dev || channel >= PCA9685_CHANNELS || duty > PCA9685_DUTY_MAX) {
        return false;
    }
    uint8_t data[] = {(uint8_t)(REG_LED0 + 4 * channel), 0, 0, (uint8_t)duty, (uint8_t)(duty >> 8)};
    return i2c_master_transmit(dev, data, sizeof(data), TIMEOUT_MS) == ESP_OK;
}
