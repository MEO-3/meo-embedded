idf_component_register(
    SRCS
        "src/core/meo_radioproxy.c"
        "src/radio/meo_radio.c"
        "src/radio/zigbee/meo_zigbee.c"
        "src/radio/zigbee/meo_radio_zigbee.c"
        "src/transport/meo_transport_wifi.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "src"
    REQUIRES meo_common
    PRIV_REQUIRES esp_coex esp_event esp_timer mbedtls nvs_flash
)
