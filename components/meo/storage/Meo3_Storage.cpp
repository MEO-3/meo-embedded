#include "Meo3_Storage.h"
#include <nvs_flash.h>

bool MeoStorage::begin() {
    if (_nvs)
        return true;
    esp_err_t err = nvs_flash_init();
    // The partition is full or from another NVS version; it cannot be used until it is erased
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        if (nvs_flash_erase() != ESP_OK)
            return false;
        err = nvs_flash_init();
    }
    return err == ESP_OK && nvs_open("meo", NVS_READWRITE, &_nvs) == ESP_OK;
}

bool MeoStorage::loadString(const char *key, std::string &valueOut) {
    size_t size = 0; // includes the NUL terminator
    if (nvs_get_str(_nvs, key, nullptr, &size) != ESP_OK)
        return false;
    std::string value(size, '\0');
    if (nvs_get_str(_nvs, key, value.data(), &size) != ESP_OK)
        return false;
    value.resize(size - 1);
    valueOut = value;
    return true;
}

bool MeoStorage::saveString(const char *key, const std::string &value) {
    return nvs_set_str(_nvs, key, value.c_str()) == ESP_OK && nvs_commit(_nvs) == ESP_OK;
}

bool MeoStorage::loadShort(const char *key, int16_t &valueOut) {
    return nvs_get_i16(_nvs, key, &valueOut) == ESP_OK;
}

bool MeoStorage::saveShort(const char *key, int16_t value) {
    return nvs_set_i16(_nvs, key, value) == ESP_OK && nvs_commit(_nvs) == ESP_OK;
}
