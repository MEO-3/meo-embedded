// ThingCube — DHT11 + MPU6050 + SSD1306 on a MEO device.
#include <dht11.h>
#include <driver/i2c_master.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <math.h>
#include <meo.h>
#include <stdio.h>

#include "peripherals/mpu.h"
#include "peripherals/oled.h"
#include "pins.h"

static const char *TAG = "CUBE";

static uint8_t temp, humid;

static float temp_c = NAN, humidity = NAN;
static mpu_reading_t motion;

static void init_peripherals(void);
static void read_sensors(void);
static void push_sensors(void);
static void show_status(void);
static int16_t scale_value(float value);

void app_main(void) {
    init_peripherals();
    oled_show_text("ThingCube", "starting...", NULL, NULL);

    temp = meo_add_prop(MEO_PROP_TEMPERATURE, NULL, 0);
    humid = meo_add_prop(MEO_PROP_HUMIDITY, NULL, 0);

    const meo_config_t config = {
        .model = "ThingCube",
        .fw_version = "1.0.0",
    };
    if (meo_start(&config) != ESP_OK) {
        ESP_LOGE(TAG, "meo_start() failed - halting");
        return;
    }

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(2000));

        // Sensors stay idle until the edge has provisioned the device.
        if (!meo_is_provisioned()) {
            oled_show_text("ThingCube", "Not provisioned", "BLE pairing...", NULL);
            continue;
        }

        read_sensors();
        push_sensors();
        show_status();
    }
}

// One shared bus for the MPU6050 and the OLED.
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

    if (!mpu_init(bus)) {
        ESP_LOGW(TAG, "MPU6050 not found - check wiring/address");
    }
    if (!oled_init(bus)) {
        ESP_LOGW(TAG, "SSD1306 not found - check wiring/address");
    }
}

static void read_sensors(void) {
    // Hold the last good sample; the DHT11 drops reads routinely.
    dht11_read(DHT11_PIN, &temp_c, &humidity);
    motion = (mpu_reading_t){0};
    mpu_read(&motion);

    ESP_LOGI(TAG, "%.1fC %.1f%%", temp_c, humidity);
    ESP_LOGI(TAG, "a=%.2f,%.2f,%.2f g=%.2f,%.2f,%.2f %.1fC", motion.ax, motion.ay, motion.az, motion.gx, motion.gy, motion.gz, motion.temp_c);
}

static void push_sensors(void) {
    if (isnan(temp_c)) {
        return;
    }

    // Push readings only when they move. Exact compare is right here: the DHT11
    // quantises to 1C / 1%RH, so a steady sensor yields identical bits. A push
    // that fails while offline leaves the marker alone, so it retries next tick.
    static float pushed_temp = NAN, pushed_humid = NAN;
    if (temp_c != pushed_temp && meo_notify(temp, scale_value(temp_c))) {
        pushed_temp = temp_c;
    }
    if (humidity != pushed_humid && meo_notify(humid, scale_value(humidity))) {
        pushed_humid = humidity;
    }
}

static void show_status(void) {
    if (isnan(temp_c)) {
        oled_show_text("ThingCube", "Sensor?", "no DHT11 reading", NULL);
        return;
    }
    if (!meo_is_mqtt_connected()) {
        oled_show_text("ThingCube", "connecting...", NULL, NULL);
        return;
    }

    char temp_text[24], humid_text[24], accel_text[24];
    snprintf(temp_text, sizeof(temp_text), "Temp  %.1f C", temp_c);
    snprintf(humid_text, sizeof(humid_text), "Humid %.1f %%", humidity);
    snprintf(accel_text, sizeof(accel_text), "Acc %.1f %.1f %.1f", motion.ax, motion.ay, motion.az);
    oled_show_text("ThingCube", temp_text, humid_text, accel_text);
}

// Values are sent x100 (23.45 °C -> 2345).
static int16_t scale_value(float value) {
    return (int16_t)lroundf(value * 100);
}
