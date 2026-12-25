idf_component_register(
    SRCS
        "meo_device.c"
        "meo_event.c"
        "ble/meo_ble.c"
        "mqtt/meo_mqtt.c"
        "msg/meo_msg.c"
        "provision/meo_provision.c"
        "storage/meo_storage.c"
        "wifi/meo_wifi.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "."
    PRIV_REQUIRES bt esp_event esp_hw_support esp_netif esp_timer esp_wifi json mqtt nvs_flash
)

# cJSON recurses once per nesting level; its default of 1000 lets a small message overflow a task's stack
idf_component_get_property(json_lib json COMPONENT_LIB)
target_compile_definitions(${json_lib} PRIVATE CJSON_NESTING_LIMIT=10)
