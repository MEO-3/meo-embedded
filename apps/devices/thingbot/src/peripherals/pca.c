#include "pca.h"

#include <esp_timer.h>
#include <pca9685.h>
#include <stdlib.h>

#include "../pins.h"

static const uint64_t BEEP_US = 200000;

static esp_timer_handle_t beep_timer = NULL;
static int16_t buzzer_volume = 50;

static uint16_t percent_to_duty(int percent) {
    return percent * PCA9685_DUTY_MAX / 100;
}

static void end_beep(void *arg) {
    pca9685_set_duty(BUZZER_CH, 0);
}

bool pca_init(i2c_master_bus_handle_t bus) {
    const esp_timer_create_args_t timer = {.callback = end_beep, .name = "beep"};
    return esp_timer_create(&timer, &beep_timer) == ESP_OK && pca9685_init(bus);
}

bool pca_set_motor(uint8_t idx, int16_t speed) {
    if (idx >= MOTOR_COUNT || speed < -100 || speed > 100) {
        return false;
    }
    // One channel of the pair carries the duty, the other is held low. Clear the idle one first,
    // so both are never on together.
    uint8_t active = MOTOR_CH[idx][speed >= 0 ? 0 : 1];
    uint8_t idle = MOTOR_CH[idx][speed >= 0 ? 1 : 0];
    return pca9685_set_duty(idle, 0) && pca9685_set_duty(active, percent_to_duty(abs(speed)));
}

bool pca_set_servo(uint8_t idx, int16_t angle) {
    if (idx >= SERVO_COUNT || angle < 0 || angle > 180) {
        return false;
    }
    // 0..180 deg maps to 150..600 ticks of the 60 Hz period.
    return pca9685_set_duty(SERVO_CH[idx], 150 + angle * 450 / 180);
}

bool pca_set_volume(int16_t volume) {
    if (volume < 0 || volume > 100) {
        return false;
    }
    buzzer_volume = volume;
    return true;
}

bool pca_beep(void) {
    // Ended by a timer rather than a delay, so a beep never stalls the device task.
    esp_timer_stop(beep_timer);
    bool ok = pca9685_set_duty(BUZZER_CH, percent_to_duty(buzzer_volume));
    esp_timer_start_once(beep_timer, BEEP_US);
    return ok;
}

bool pca_set_led(uint8_t idx, int16_t brightness) {
    if (idx >= LED_COUNT || brightness < 0 || brightness > 100) {
        return false;
    }
    return pca9685_set_duty(LED_CH[idx], percent_to_duty(brightness));
}
