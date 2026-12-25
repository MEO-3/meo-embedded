// Radio proxy on the M5Stack NanoC6 (ESP32-C6): lends its Zigbee radio to a hub over MQTT.
// Implements specs__radio_proxy.md in the meo repo.
#include <esp_err.h>
#include <esp_event.h>
#include <nvs_flash.h>

#include "mqtt.h"
#include "proxy.h"
#include "wifi.h"
#include "zigbee.h"

void app_main(void) {
    ESP_ERROR_CHECK(nvs_flash_init()); // both radios keep data in it
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    proxy_start();
    if (wifi_start()) {
        mqtt_start();
    }
    zigbee_start();
}
