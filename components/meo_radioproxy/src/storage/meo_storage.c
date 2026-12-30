#include "storage/meo_storage.h"
#include <esp_log.h>
#include <nvs_flash.h>
#include <stdbool.h>
#include <stdlib.h>

static const char *TAG = "STORAGE";

#define CONFIG_PARTITION "config"
#define WIFI_PARTITION "wifi"
#define NAMESPACE "radioproxy"
#define KEY_HUB_ID "hub_id"

static meo_err_t check(esp_err_t err, const char *action) {
    if (err == ESP_OK) {
        return MEO_OK;
    }
    ESP_LOGE(TAG, "%s failed: %s", action, esp_err_to_name(err));
    return MEO_ERR_FAILED;
}

meo_err_t meo_storage_init(void) {
    return check(nvs_flash_init(), "Init");
}

static char *load_text(nvs_handle_t nvs, const char *key) {
    size_t size;
    if (nvs_get_str(nvs, key, NULL, &size) != ESP_OK) {
        return NULL;
    }
    char *text = malloc(size);
    if (text && nvs_get_str(nvs, key, text, &size) != ESP_OK) {
        free(text);
        return NULL;
    }
    return text;
}

static bool open_partition(const char *name, nvs_handle_t *nvs) {
    return nvs_flash_init_partition(name) == ESP_OK && nvs_open_from_partition(name, name, NVS_READONLY, nvs) == ESP_OK;
}

static bool load_wifi(meo_storage_config_t *config) {
    nvs_handle_t nvs;
    if (!open_partition(WIFI_PARTITION, &nvs)) {
        return false;
    }
    config->wifi_ssid = load_text(nvs, "wifi_ssid");
    config->wifi_password = load_text(nvs, "wifi_password");
    nvs_close(nvs);
    return config->wifi_ssid && config->wifi_password;
}

static bool load_broker(meo_storage_config_t *config) {
    nvs_handle_t nvs;
    if (!open_partition(CONFIG_PARTITION, &nvs)) {
        return false;
    }
    config->broker_uri = load_text(nvs, "broker_uri");
    config->ca_cert = load_text(nvs, "ca_cert");
    config->client_cert = load_text(nvs, "client_cert");
    config->client_key = load_text(nvs, "client_key");
    config->hub_id = load_text(nvs, KEY_HUB_ID);
    bool has_proxy_id = nvs_get_u16(nvs, "proxy_id", &config->proxy_id) == ESP_OK;
    nvs_close(nvs);
    return has_proxy_id && config->broker_uri && config->ca_cert && config->client_cert && config->client_key && config->hub_id;
}

meo_err_t meo_storage_load_config(meo_storage_config_t *config) {
    return load_wifi(config) && load_broker(config) ? MEO_OK : MEO_ERR_NOT_FOUND;
}

meo_err_t meo_storage_erase_config(void) {
    esp_err_t err = nvs_flash_erase_partition(CONFIG_PARTITION);
    if (err == ESP_OK) {
        err = nvs_flash_erase_partition(WIFI_PARTITION);
    }
    return check(err, "Erasing the config");
}

meo_err_t meo_storage_load_hub(char *hub_id, size_t size) {
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(NAMESPACE, NVS_READONLY, &nvs);
    if (err == ESP_OK) {
        err = nvs_get_str(nvs, KEY_HUB_ID, hub_id, &size);
        nvs_close(nvs);
    }
    return err == ESP_ERR_NVS_NOT_FOUND ? MEO_ERR_NOT_FOUND : check(err, "Loading the hub");
}

meo_err_t meo_storage_save_hub(const char *hub_id) {
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(NAMESPACE, NVS_READWRITE, &nvs);
    if (err == ESP_OK) {
        err = nvs_set_str(nvs, KEY_HUB_ID, hub_id);
        if (err == ESP_OK) {
            err = nvs_commit(nvs);
        }
        nvs_close(nvs);
    }
    return check(err, "Saving the hub");
}

meo_err_t meo_storage_forget_hub(void) {
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(NAMESPACE, NVS_READWRITE, &nvs);
    if (err == ESP_OK) {
        err = nvs_erase_all(nvs);
        if (err == ESP_OK) {
            err = nvs_commit(nvs);
        }
        nvs_close(nvs);
    }
    return check(err, "Forgetting the hub");
}

meo_err_t meo_storage_erase_networks(void) {
    esp_err_t err = nvs_flash_erase();
    if (err == ESP_OK) {
        err = nvs_flash_init();
    }
    return check(err, "Erasing the networks");
}
