#include "storage/meo_storage.h"
#include <nvs.h>
#include <nvs_flash.h>

#define KEY "net"

static nvs_handle_t s_nvs;

bool meo_storage_init(void) {
    esp_err_t err = nvs_flash_init();
    // The partition is full or from another NVS version; it cannot be used until it is erased
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        if (nvs_flash_erase() != ESP_OK) {
            return false;
        }
        err = nvs_flash_init();
    }
    return err == ESP_OK && nvs_open("meo", NVS_READWRITE, &s_nvs) == ESP_OK;
}

bool meo_storage_load(meo_net_config_t *config) {
    size_t size = sizeof(*config);
    return nvs_get_blob(s_nvs, KEY, config, &size) == ESP_OK && size == sizeof(*config);
}

bool meo_storage_save(const meo_net_config_t *config) {
    return nvs_set_blob(s_nvs, KEY, config, sizeof(*config)) == ESP_OK && nvs_commit(s_nvs) == ESP_OK;
}
