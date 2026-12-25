// ThingBot — PCA9685 motors, servos, buzzer and LEDs, board button and DHT11 on a MEO device.
#include <Meo3.h>
#include <dht11.h>
#include <driver/i2c_master.h>
#include <esp_log.h>
#include <freertos/task.h>
#include <math.h>

#include "peripherals/button.h"
#include "peripherals/pca.h"
#include "pins.h"

static const char *TAG = "BOT";

static MeoDevice meo;

// Prop indexes, in withProp() order
enum { MOTOR_1, SERVO_1 = MOTOR_1 + MOTOR_COUNT, BUZZER = SERVO_1 + SERVO_COUNT, LED_1, BUTTON = LED_1 + LED_COUNT, TEMP, HUMID };

// Write handlers are plain function pointers, so each motor, servo and LED gets its own instance.
template <uint8_t I> static bool writeMotor(int16_t v) {
    return pcaMotor(I, v);
}

template <uint8_t I> static bool writeServo(int16_t v) {
    return pcaServo(I, v);
}

template <uint8_t I> static bool writeLed(int16_t v) {
    return pcaLed(I, v);
}

// Identify: one beep at the buzzer's volume.
static bool identify(int16_t) {
    return pcaBeep();
}

// Stop the motors when the link to the edge drops, so the robot doesn't drive on unattended.
// Wi-Fi loss shows up within seconds; a silent broker loss only after the MQTT keepalive.
static void onOnline(bool online) {
    if (online) {
        return;
    }
    ESP_LOGW(TAG, "Offline - stopping motors");
    for (uint8_t i = 0; i < MOTOR_COUNT; ++i) {
        if (!pcaMotor(i, 0)) {
            ESP_LOGE(TAG, "Motor %u did not stop", i + 1);
        }
        meo.sendNotify(MOTOR_1 + i, 0); // offline, so this only resets the value a read returns
    }
}

// Values are sent x100 (23.45 °C -> 2345).
static int16_t scaled(float value) {
    return (int16_t)lroundf(value * 100);
}

static void pushSensors() {
    // Hold the last good sample; the DHT11 drops reads routinely.
    static float t = NAN, h = NAN;
    dht11Read(DHT11_PIN, t, h);
    if (isnan(t)) {
        return;
    }

    // Exact compare is right here: the DHT11 quantises to 1C / 1%RH, so a steady sensor yields
    // identical bits.
    static float pushedT = NAN, pushedH = NAN;
    if (t != pushedT && meo.sendNotify(TEMP, scaled(t))) {
        pushedT = t;
    }
    if (h != pushedH && meo.sendNotify(HUMID, scaled(h))) {
        pushedH = h;
    }
}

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

    if (!pcaBegin(bus)) {
        ESP_LOGE(TAG, "PCA9685 not found - motors, servos, buzzer and LEDs are off");
    }
    buttonBegin();
}

extern "C" void app_main() {
    peripheralsBegin();

    // Temperature and humidity have no read handlers: reads answer the last value sent.
    // clang-format off
    meo.withModel("ThingBot")
        .withFwVersion("1.0.0")
        .withProp(MeoProp::Speed, writeMotor<0>)
        .withProp(MeoProp::Speed, writeMotor<1>)
        .withProp(MeoProp::Speed, writeMotor<2>)
        .withProp(MeoProp::Speed, writeMotor<3>)
        .withProp(MeoProp::Angle, writeServo<0>)
        .withProp(MeoProp::Angle, writeServo<1>)
        .withProp(MeoProp::Angle, writeServo<2>)
        .withProp(MeoProp::Angle, writeServo<3>)
        .withProp(MeoProp::Angle, writeServo<4>)
        .withProp(MeoProp::Volume, pcaBuzzer)
        .withProp(MeoProp::Brightness, writeLed<0>)
        .withProp(MeoProp::Brightness, writeLed<1>)
        .withProp(MeoProp::Button)
        .withProp(MeoProp::Temperature)
        .withProp(MeoProp::Humidity)
        .withAct(MeoAct::Identify, identify)
        .withOnline(onOnline);
    // clang-format on
    if (!meo.begin()) {
        ESP_LOGE(TAG, "begin() failed - halting");
        return;
    }

    TickType_t lastPush = xTaskGetTickCount();
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(10));

        // The button and sensors stay idle until the edge has provisioned the device.
        if (!meo.isProvisioned()) {
            continue;
        }

        // A gesture made while offline is dropped rather than replayed late.
        int16_t gesture = buttonPoll();
        if (gesture != 0) {
            meo.sendNotify(BUTTON, gesture);
        }

        if (xTaskGetTickCount() - lastPush >= pdMS_TO_TICKS(2000)) {
            lastPush = xTaskGetTickCount();
            pushSensors();
        }
    }
}
