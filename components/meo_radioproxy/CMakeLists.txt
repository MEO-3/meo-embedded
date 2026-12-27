idf_component_register(
    SRCS "src/meo_hub.c" "src/meo_proxy.c" "src/meo_radioproxy.c" "src/meo_zigbee.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "src"
    PRIV_REQUIRES esp_coex esp_event esp_timer mbedtls meo_common nvs_flash
)
