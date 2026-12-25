#include "button.h"

#include <esp_timer.h>

#include "../pins.h"

static const int64_t DEBOUNCE_MS = 30;
static const int64_t DOUBLE_MS = 300; // max gap between the two presses of a double press
static const int64_t LONG_MS = 800;   // min hold for a long press

void button_begin(void) {
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << SW_PIN,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&config));
}

int16_t button_poll(void) {
    static bool down = false;
    static int64_t edge_at = 0;
    static uint8_t presses = 0;

    int64_t now = esp_timer_get_time() / 1000;
    bool pressed = gpio_get_level(SW_PIN) == 0;
    if (pressed != down && now - edge_at >= DEBOUNCE_MS) {
        down = pressed;
        if (!down && now - edge_at >= LONG_MS) {
            presses = 0;
            edge_at = now;
            return 3;
        }
        if (!down) {
            presses++;
        }
        edge_at = now;
    }

    // A single press is only known once the double-press window has passed.
    if (!down && presses > 0 && now - edge_at >= DOUBLE_MS) {
        int16_t gesture = presses >= 2 ? 2 : 1;
        presses = 0;
        return gesture;
    }
    return 0;
}
