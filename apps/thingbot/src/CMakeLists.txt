idf_component_register(
    SRCS "main.cpp" "peripherals/button.cpp" "peripherals/pca.cpp"
    REQUIRES drivers esp_driver_gpio esp_driver_i2c esp_timer meo
)
