idf_component_register(
    SRCS
        "Meo3_Device.cpp"
        "Meo3_Event.cpp"
        "ble/Meo3_Ble.cpp"
        "mqtt/Meo3_Mqtt.cpp"
        "msg/Meo3_Msg.cpp"
        "provision/Meo3_BleProvision.cpp"
        "storage/Meo3_Storage.cpp"
        "wifi/Meo3_Wifi.cpp"
    INCLUDE_DIRS "."
    REQUIRES arduinojson esp-nimble-cpp esp_event esp_hw_support esp_netif esp_timer esp_wifi mqtt nvs_flash
)
