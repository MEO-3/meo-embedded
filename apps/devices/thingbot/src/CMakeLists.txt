idf_component_register(
    SRCS "main.c" "peripherals/button.c" "peripherals/pca.c"
    REQUIRES dht11 esp_driver_gpio esp_driver_i2c esp_timer meo_device pca9685
)
