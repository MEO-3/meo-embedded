idf_component_register(
    SRCS "src/meo_json.c" "src/meo_mqtt.c" "src/meo_wifi.c"
    INCLUDE_DIRS "include"
    REQUIRES json mqtt
    PRIV_REQUIRES esp_event esp_netif esp_timer esp_wifi
)

# cJSON recurses once per nesting level; its default of 1000 lets a small message overflow a task's stack
idf_component_get_property(json_lib json COMPONENT_LIB)
target_compile_definitions(${json_lib} PRIVATE CJSON_NESTING_LIMIT=10)
