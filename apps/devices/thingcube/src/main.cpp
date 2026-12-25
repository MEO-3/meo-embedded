// ThingCube — DHT11 + MPU6050 + SSD1306 on a MEO device.
#include <Meo3.h>
#include <dht11.h>
#include <driver/i2c_master.h>
#include <esp_log.h>
#include <freertos/task.h>
#include <math.h>
#include <stdio.h>

#include "peripherals/mpu.h"
#include "peripherals/oled.h"
#include "pins.h"

static const char *TAG = "CUBE";

static MeoDevice meo;

// Prop indexes, in withProp() order
enum { TEMP, HUMID };

// Values are sent x100 (23.45 °C -> 2345).
static int16_t scaled(float value) {
    return (int16_t)lroundf(value * 100);
}

// One shared bus for the MPU6050 and the OLED.
static void peripheralsBegin() {
    i2c_master_bus_config_t config = {};
    config.i2c_port = -1; // any free port
    config.sda_io_num = SDA_PIN;
    config.scl_io_num = SCL_PIN;
    config.clk_source = I2C_CLK_SRC_DEFAULT;
    config.glitch_ignore_cnt = 7;
    config.flags.enable_internal_pullup = true;
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_new_master_bus(&config, &bus));

    if (!mpuBegin(bus)) {
        ESP_LOGW(TAG, "MPU6050 not found - check wiring/address");
    }
    if (!oledBegin(bus)) {
        ESP_LOGW(TAG, "SSD1306 not found - check wiring/address");
    }
}

static void update() {
    // Sensors stay idle until the edge has provisioned the device.
    if (!meo.isProvisioned()) {
        oledText("ThingCube", "Not provisioned", "BLE pairing...");
        return;
    }

    // Hold the last good sample; the DHT11 drops reads routinely.
    static float t = NAN, h = NAN;
    dht11Read(DHT11_PIN, t, h);
    MpuReading m = {};
    mpuRead(m);

    ESP_LOGI(TAG, "%.1fC %.1f%%", t, h);
    ESP_LOGI(TAG, "a=%.2f,%.2f,%.2f g=%.2f,%.2f,%.2f %.1fC", m.ax, m.ay, m.az, m.gx, m.gy, m.gz, m.tempC);

    if (isnan(t)) {
        oledText("ThingCube", "Sensor?", "no DHT11 reading");
        return;
    }

    // Push readings only when they move. Exact compare is right here: the DHT11
    // quantises to 1C / 1%RH, so a steady sensor yields identical bits. A push
    // that fails while offline leaves the marker alone, so it retries next tick.
    static float pushedT = NAN, pushedH = NAN;
    if (t != pushedT && meo.sendNotify(TEMP, scaled(t))) {
        pushedT = t;
    }
    if (h != pushedH && meo.sendNotify(HUMID, scaled(h))) {
        pushedH = h;
    }

    if (!meo.isMqttConnected()) {
        oledText("ThingCube", "connecting...");
        return;
    }

    char temp[24], humid[24], accel[24];
    snprintf(temp, sizeof(temp), "Temp  %.1f C", t);
    snprintf(humid, sizeof(humid), "Humid %.1f %%", h);
    snprintf(accel, sizeof(accel), "Acc %.1f %.1f %.1f", m.ax, m.ay, m.az);
    oledText("ThingCube", temp, humid, accel);
}

extern "C" void app_main() {
    peripheralsBegin();
    oledText("ThingCube", "starting...");

    // The edge's reads answer the last value sent, so the properties need no read handlers.
    // clang-format off
    meo.withModel("ThingCube")
        .withFwVersion("1.0.0")
        .withProp(MeoProp::Temperature)
        .withProp(MeoProp::Humidity);
    // clang-format on
    if (!meo.begin()) {
        ESP_LOGE(TAG, "begin() failed - halting");
        return;
    }

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(2000));
        update();
    }
}
