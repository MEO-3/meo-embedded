#include "dht11.h"

#include <dht.h>

bool dht11Read(gpio_num_t pin, float &tempC, float &humidity) {
    float t, h;
    if (dht_read_float_data(DHT_TYPE_DHT11, pin, &h, &t) != ESP_OK) {
        return false;
    }
    tempC = t;
    humidity = h;
    return true;
}
