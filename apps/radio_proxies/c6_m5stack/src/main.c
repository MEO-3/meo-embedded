#include <driver/gpio.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <meo_radioproxy.h>
#include <stdbool.h>
#include <stdlib.h>

static const char *TAG = "APP";

#define BUTTON GPIO_NUM_9
#define RESET_HOLD_MS 5000
#define POLL_MS 50

static void init_button(void);
static bool is_button_pressed(void);
static void wait_reset_hold(void);

void app_main(void) {
    const meo_radioproxy_config_t config = {.model = "NanoC6", .fw_version = "1.0.0"};
    init_button();
    if (meo_radioproxy_init(&config, NULL) != MEO_OK || meo_radioproxy_start() != MEO_OK) {
        abort();
    }
    while (true) {
        wait_reset_hold();
        meo_radioproxy_reset();
    }
}

static void init_button(void) {
    const gpio_config_t button = {
        .pin_bit_mask = 1ULL << BUTTON,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&button));
}

static bool is_button_pressed(void) {
    return gpio_get_level(BUTTON) == 0;
}

static void wait_reset_hold(void) {
    for (int held_ms = 0; held_ms < RESET_HOLD_MS; held_ms += POLL_MS) {
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
        if (!is_button_pressed()) {
            held_ms = 0;
        }
    }
    ESP_LOGW(TAG, "Release the button to reset");
    // If the button is held during a restart, the board can start in download mode
    while (is_button_pressed()) {
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}
