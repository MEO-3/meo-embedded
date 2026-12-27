idf_component_register(
    SRCS
        "src/meo_ble.c"
        "src/meo_declaration.c"
        "src/meo_device.c"
        "src/meo_event.c"
        "src/meo_msg.c"
        "src/meo_provision.c"
        "src/meo_storage.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "src"
    PRIV_REQUIRES bt esp_hw_support meo_common nvs_flash
)
