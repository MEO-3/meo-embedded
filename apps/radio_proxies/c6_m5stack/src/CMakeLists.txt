idf_component_register(
    SRCS "main.c" "mqtt.c" "proxy.c" "wifi.c" "zigbee.c"
    REQUIRES esp_coex esp_event esp_netif esp_timer esp_wifi json mbedtls mqtt nvs_flash
)

# cJSON recurses once per nesting level; its default of 1000 lets a small message overflow a task's stack
idf_component_get_property(json_lib json COMPONENT_LIB)
target_compile_definitions(${json_lib} PRIVATE CJSON_NESTING_LIMIT=10)
