idf_component_register(
    SRCS
        "src/meo_device.c"
        "src/ble/meo_ble.c"
        "src/provision/meo_provision_ble.c"
        "src/provision/meo_device_info.c"
        "src/storage/meo_storage.c"
        "src/transport/meo_transport_wifi.c"
        "src/transport/meo_wifi_settings.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "src"
    REQUIRES meo_common
    PRIV_REQUIRES bt esp_hw_support nvs_flash
)
