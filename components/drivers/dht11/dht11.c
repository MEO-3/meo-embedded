#include "dht11.h"

#include <dht.h>

bool dht11_read(gpio_num_t pin, float *temp_c, float *humidity) {
    float t, h;
    if (dht_read_float_data(DHT_TYPE_DHT11, pin, &h, &t) != ESP_OK) {
        return false;
    }
    *temp_c = t;
    *humidity = h;
    return true;
}
