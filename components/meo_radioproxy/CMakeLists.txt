idf_component_register(
    SRCS
        "src/meo_radioproxy.c"
        "src/radioproxy.c"
        "src/radio/zigbee/meo_radio_zigbee.c"
        "src/radio/zigbee/meo_zigbee.c"
        "src/storage/meo_storage.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "src"
    REQUIRES meo_common
    PRIV_REQUIRES esp_coex esp_timer ieee802154 nvs_flash
)
