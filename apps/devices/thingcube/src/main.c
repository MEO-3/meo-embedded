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

// Prop indexes
enum { TEMP, HUMID, PROP_COUNT };

// Values are sent x100 (23.45 °C -> 2345).
static int16_t scale_value(float value) {
    return (int16_t)lroundf(value * 100);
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

static void update(void) {
    // Sensors stay idle until the edge has provisioned the device.
    if (!meo_is_provisioned()) {
        oled_show_text("ThingCube", "Not provisioned", "BLE pairing...", NULL);
        return;
    }

    // Hold the last good sample; the DHT11 drops reads routinely.
    static float t = NAN, h = NAN;
    dht11_read(DHT11_PIN, &t, &h);
    mpu_reading_t m = {0};
    mpu_read(&m);

    ESP_LOGI(TAG, "%.1fC %.1f%%", t, h);
    ESP_LOGI(TAG, "a=%.2f,%.2f,%.2f g=%.2f,%.2f,%.2f %.1fC", m.ax, m.ay, m.az, m.gx, m.gy, m.gz, m.temp_c);

    if (isnan(t)) {
        oled_show_text("ThingCube", "Sensor?", "no DHT11 reading", NULL);
        return;
    }

    // Push readings only when they move. Exact compare is right here: the DHT11
    // quantises to 1C / 1%RH, so a steady sensor yields identical bits. A push
    // that fails while offline leaves the marker alone, so it retries next tick.
    static float pushed_t = NAN, pushed_h = NAN;
    if (t != pushed_t && meo_notify(TEMP, scale_value(t))) {
        pushed_t = t;
    }
    if (h != pushed_h && meo_notify(HUMID, scale_value(h))) {
        pushed_h = h;
    }

    if (!meo_is_mqtt_connected()) {
        oled_show_text("ThingCube", "connecting...", NULL, NULL);
        return;
    }

    char temp[24], humid[24], accel[24];
    snprintf(temp, sizeof(temp), "Temp  %.1f C", t);
    snprintf(humid, sizeof(humid), "Humid %.1f %%", h);
    snprintf(accel, sizeof(accel), "Acc %.1f %.1f %.1f", m.ax, m.ay, m.az);
    oled_show_text("ThingCube", temp, humid, accel);
}

// The edge's reads answer the last value sent, so the properties need no read handlers.
static const meo_prop_t PROPS[PROP_COUNT] = {
    [TEMP] = {.type = MEO_PROP_TEMPERATURE},
    [HUMID] = {.type = MEO_PROP_HUMIDITY},
};

void app_main(void) {
    init_peripherals();
    oled_show_text("ThingCube", "starting...", NULL, NULL);

    const meo_config_t config = {
        .model = "ThingCube",
        .fw_version = "1.0.0",
        .props = PROPS,
        .prop_count = PROP_COUNT,
    };
    if (meo_start(&config) != ESP_OK) {
        ESP_LOGE(TAG, "meo_start() failed - halting");
        return;
    }

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(2000));
        update();
    }
}
