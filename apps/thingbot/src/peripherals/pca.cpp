#include "pca.h"

#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <stdlib.h>

#include "../pins.h"

static const uint8_t PCA9685_ADDR = 0x40;
static const int TIMEOUT_MS = 100;

static const uint8_t REG_MODE1 = 0x00;
static const uint8_t REG_LED0 = 0x06; // 4 registers per channel
static const uint8_t REG_ALL_OFF_H = 0xFD;
static const uint8_t REG_PRESCALE = 0xFE;

static const uint8_t MODE1_SLEEP = 0x10;
static const uint8_t MODE1_AUTO_INCREMENT = 0x20;

static const uint16_t PWM_MAX = 4095; // 12-bit duty
static const uint64_t BEEP_US = 200000;

static i2c_master_dev_handle_t dev = nullptr;
static esp_timer_handle_t beepTimer = nullptr;
static int16_t buzzerVolume = 50;

static bool writeReg(uint8_t reg, uint8_t value) {
    uint8_t data[] = {reg, value};
    return i2c_master_transmit(dev, data, sizeof(data), TIMEOUT_MS) == ESP_OK;
}

// The output is high for the first `duty` of 4096 ticks.
static bool setDuty(uint8_t channel, uint16_t duty) {
    if (!dev) {
        return false;
    }
    uint8_t data[] = {(uint8_t)(REG_LED0 + 4 * channel), 0, 0, (uint8_t)duty, (uint8_t)(duty >> 8)};
    return i2c_master_transmit(dev, data, sizeof(data), TIMEOUT_MS) == ESP_OK;
}

static uint16_t percentToDuty(int percent) {
    return percent * PWM_MAX / 100;
}

bool pcaBegin(i2c_master_bus_handle_t bus) {
    esp_timer_create_args_t timer = {};
    timer.callback = [](void *) { setDuty(BUZZER_CH, 0); };
    timer.name = "beep";
    if (esp_timer_create(&timer, &beepTimer) != ESP_OK ||
        i2c_master_probe(bus, PCA9685_ADDR, TIMEOUT_MS) != ESP_OK) {
        return false;
    }
    i2c_device_config_t config = {};
    config.device_address = PCA9685_ADDR;
    config.scl_speed_hz = 100000;
    if (i2c_master_bus_add_device(bus, &config, &dev) != ESP_OK) {
        return false;
    }

    // The chip keeps its outputs through an ESP32 reset, so turn them off first. Analog servos
    // expect ~60 Hz: 25 MHz / (4096 * 60) - 1 = 101. The prescaler only changes during sleep.
    bool ok = writeReg(REG_ALL_OFF_H, 0x10) && writeReg(REG_MODE1, MODE1_SLEEP) &&
              writeReg(REG_PRESCALE, 101) && writeReg(REG_MODE1, MODE1_AUTO_INCREMENT);
    vTaskDelay(pdMS_TO_TICKS(10)); // the oscillator needs 500 us to start
    return ok;
}

bool pcaMotor(uint8_t idx, int16_t speed) {
    if (idx >= MOTOR_COUNT || speed < -100 || speed > 100) {
        return false;
    }
    // One channel of the pair carries the duty, the other is held low. Clear the idle one first,
    // so both are never on together.
    uint8_t active = MOTOR_CH[idx][speed >= 0 ? 0 : 1];
    uint8_t idle = MOTOR_CH[idx][speed >= 0 ? 1 : 0];
    return setDuty(idle, 0) && setDuty(active, percentToDuty(abs(speed)));
}

bool pcaServo(uint8_t idx, int16_t angle) {
    if (idx >= SERVO_COUNT || angle < 0 || angle > 180) {
        return false;
    }
    // 0..180 deg maps to 150..600 ticks of the 60 Hz period.
    return setDuty(SERVO_CH[idx], 150 + angle * 450 / 180);
}

bool pcaBuzzer(int16_t volume) {
    if (volume < 0 || volume > 100) {
        return false;
    }
    buzzerVolume = volume;
    return true;
}

bool pcaBeep() {
    // Ended by a timer rather than a delay, so a beep never stalls the device task.
    esp_timer_stop(beepTimer);
    bool ok = setDuty(BUZZER_CH, percentToDuty(buzzerVolume));
    esp_timer_start_once(beepTimer, BEEP_US);
    return ok;
}

bool pcaLed(uint8_t idx, int16_t brightness) {
    if (idx >= LED_COUNT || brightness < 0 || brightness > 100) {
        return false;
    }
    return setDuty(LED_CH[idx], percentToDuty(brightness));
}
