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

static uint8_t motor1, motor2, motor3, motor4;
static uint8_t button, temp, humid;

static void init_peripherals(void);
static void add_props(void);
static bool write_buzzer(uint8_t channel, int16_t value);
static bool identify(int16_t value);
static void on_online(bool online);
static void stop_motor(uint8_t channel, uint8_t prop);
static void push_sensors(void);
static int16_t scale_value(float value);

void app_main(void) {
    init_peripherals();
    add_props();

    const meo_config_t config = {
        .model = "ThingBot",
        .fw_version = "1.0.0",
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
            meo_notify(button, gesture);
        }

        if (xTaskGetTickCount() - last_push >= pdMS_TO_TICKS(2000)) {
            last_push = xTaskGetTickCount();
            push_sensors();
        }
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

static void add_props(void) {
    motor1 = meo_add_prop(MEO_PROP_SPEED, pca_set_motor, 0);
    motor2 = meo_add_prop(MEO_PROP_SPEED, pca_set_motor, 1);
    motor3 = meo_add_prop(MEO_PROP_SPEED, pca_set_motor, 2);
    motor4 = meo_add_prop(MEO_PROP_SPEED, pca_set_motor, 3);

    meo_add_prop(MEO_PROP_ANGLE, pca_set_servo, 0);
    meo_add_prop(MEO_PROP_ANGLE, pca_set_servo, 1);
    meo_add_prop(MEO_PROP_ANGLE, pca_set_servo, 2);
    meo_add_prop(MEO_PROP_ANGLE, pca_set_servo, 3);
    meo_add_prop(MEO_PROP_ANGLE, pca_set_servo, 4);

    meo_add_prop(MEO_PROP_VOLUME, write_buzzer, 0);

    meo_add_prop(MEO_PROP_BRIGHTNESS, pca_set_led, 0);
    meo_add_prop(MEO_PROP_BRIGHTNESS, pca_set_led, 1);

    button = meo_add_prop(MEO_PROP_BUTTON, NULL, 0);
    temp = meo_add_prop(MEO_PROP_TEMPERATURE, NULL, 0);
    humid = meo_add_prop(MEO_PROP_HUMIDITY, NULL, 0);

    meo_add_action(MEO_ACT_IDENTIFY, identify);
}

static bool write_buzzer(uint8_t channel, int16_t value) {
    return pca_set_volume(value);
}

// Identify: one beep at the buzzer's volume.
static bool identify(int16_t value) {
    return pca_beep();
}

// Stop the motors when the link to the edge drops, so the robot doesn't drive on unattended.
// Wi-Fi loss shows up within seconds; a silent broker loss only after the MQTT keepalive.
static void on_online(bool online) {
    if (online) {
        return;
    }
    ESP_LOGW(TAG, "Offline - stopping motors");
    stop_motor(0, motor1);
    stop_motor(1, motor2);
    stop_motor(2, motor3);
    stop_motor(3, motor4);
}

static void stop_motor(uint8_t channel, uint8_t prop) {
    if (!pca_set_motor(channel, 0)) {
        ESP_LOGE(TAG, "Motor %u did not stop", channel + 1);
    }
    meo_notify(prop, 0); // offline, so this only resets the value a read returns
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
    if (t != pushed_t && meo_notify(temp, scale_value(t))) {
        pushed_t = t;
    }
    if (h != pushed_h && meo_notify(humid, scale_value(h))) {
        pushed_h = h;
    }
}

// Values are sent x100 (23.45 °C -> 2345).
static int16_t scale_value(float value) {
    return (int16_t)lroundf(value * 100);
}
