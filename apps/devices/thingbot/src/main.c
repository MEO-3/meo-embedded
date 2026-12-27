// ThingBot — PCA9685 motors, servos, buzzer and LEDs, board button and DHT11 on a MEO device.
#include <dht11.h>
#include <driver/i2c_master.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <math.h>
#include <meo.h>

#include "peripherals/button.h"
#include "peripherals/pca.h"
#include "pins.h"

static const char *TAG = "BOT";

// Prop indexes
enum { MOTOR_1, SERVO_1 = MOTOR_1 + MOTOR_COUNT, BUZZER = SERVO_1 + SERVO_COUNT, LED_1, BUTTON = LED_1 + LED_COUNT, TEMP, HUMID, PROP_COUNT };

static bool write_motor(uint8_t idx, int16_t value) {
    return pca_set_motor(idx - MOTOR_1, value);
}

static bool write_servo(uint8_t idx, int16_t value) {
    return pca_set_servo(idx - SERVO_1, value);
}

static bool write_led(uint8_t idx, int16_t value) {
    return pca_set_led(idx - LED_1, value);
}

static bool write_buzzer(uint8_t idx, int16_t value) {
    return pca_set_volume(value);
}

// Identify: one beep at the buzzer's volume.
static bool identify(uint8_t idx, int16_t value) {
    return pca_beep();
}

// Stop the motors when the link to the edge drops, so the robot doesn't drive on unattended.
// Wi-Fi loss shows up within seconds; a silent broker loss only after the MQTT keepalive.
static void on_online(bool online) {
    if (online) {
        return;
    }
    ESP_LOGW(TAG, "Offline - stopping motors");
    for (uint8_t i = 0; i < MOTOR_COUNT; i++) {
        if (!pca_set_motor(i, 0)) {
            ESP_LOGE(TAG, "Motor %u did not stop", i + 1);
        }
        meo_notify(MOTOR_1 + i, 0); // offline, so this only resets the value a read returns
    }
}

// Values are sent x100 (23.45 °C -> 2345).
static int16_t scale_value(float value) {
    return (int16_t)lroundf(value * 100);
}

static void push_sensors(void) {
    // Hold the last good sample; the DHT11 drops reads routinely.
    static float t = NAN, h = NAN;
    dht11_read(DHT11_PIN, &t, &h);
    if (isnan(t)) {
        return;
    }

    // Exact compare is right here: the DHT11 quantises to 1C / 1%RH, so a steady sensor yields
    // identical bits.
    static float pushed_t = NAN, pushed_h = NAN;
    if (t != pushed_t && meo_notify(TEMP, scale_value(t))) {
        pushed_t = t;
    }
    if (h != pushed_h && meo_notify(HUMID, scale_value(h))) {
        pushed_h = h;
    }
}

static void init_peripherals(void) {
    const i2c_master_bus_config_t config = {
        .i2c_port = -1, // any free port
        .sda_io_num = SDA_PIN,
        .scl_io_num = SCL_PIN,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_new_master_bus(&config, &bus));

    if (!pca_init(bus)) {
        ESP_LOGE(TAG, "PCA9685 not found - motors, servos, buzzer and LEDs are off");
    }
    button_init();
}

// Temperature and humidity have no read handlers: reads answer the last value sent.
static const meo_prop_t PROPS[PROP_COUNT] = {
    [MOTOR_1... MOTOR_1 + MOTOR_COUNT - 1] = {.type = MEO_PROP_SPEED, .on_write = write_motor}, [SERVO_1... SERVO_1 + SERVO_COUNT - 1] = {.type = MEO_PROP_ANGLE, .on_write = write_servo}, [BUZZER] = {.type = MEO_PROP_VOLUME, .on_write = write_buzzer}, [LED_1... LED_1 + LED_COUNT - 1] = {.type = MEO_PROP_BRIGHTNESS, .on_write = write_led}, [BUTTON] = {.type = MEO_PROP_BUTTON}, [TEMP] = {.type = MEO_PROP_TEMPERATURE}, [HUMID] = {.type = MEO_PROP_HUMIDITY},
};

static const meo_act_t ACTS[] = {
    {.type = MEO_ACT_IDENTIFY, .on_invoke = identify},
};

void app_main(void) {
    init_peripherals();

    const meo_config_t config = {
        .model = "ThingBot",
        .fw_version = "1.0.0",
        .props = PROPS,
        .prop_count = PROP_COUNT,
        .acts = ACTS,
        .act_count = sizeof(ACTS) / sizeof(ACTS[0]),
        .on_online = on_online,
    };
    if (meo_start(&config) != ESP_OK) {
        ESP_LOGE(TAG, "meo_start() failed - halting");
        return;
    }

    TickType_t last_push = xTaskGetTickCount();
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(10));

        // The button and sensors stay idle until the edge has provisioned the device.
        if (!meo_is_provisioned()) {
            continue;
        }

        // A gesture made while offline is dropped rather than replayed late.
        int16_t gesture = button_poll();
        if (gesture != 0) {
            meo_notify(BUTTON, gesture);
        }

        if (xTaskGetTickCount() - last_push >= pdMS_TO_TICKS(2000)) {
            last_push = xTaskGetTickCount();
            push_sensors();
        }
    }
}
