idf_component_register(
    SRCS "main.c" "peripherals/mpu.c" "peripherals/oled.c"
    REQUIRES dht11 esp_driver_i2c esp_lcd meo_device
)
