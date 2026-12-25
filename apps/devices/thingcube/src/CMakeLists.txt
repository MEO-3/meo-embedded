idf_component_register(
    SRCS "main.cpp" "peripherals/mpu.cpp" "peripherals/oled.cpp"
    REQUIRES drivers esp_driver_i2c esp_lcd meo
)
