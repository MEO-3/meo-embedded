#pragma once

#include "meo_err.h"
#include "meo_radioproxy.h"
#include <stdbool.h>

meo_err_t radioproxy_load_config(void);
bool radioproxy_has_config(void);
meo_err_t radioproxy_erase_config(void);

meo_err_t radioproxy_erase_zigbee_if_hub_changed(void);

meo_err_t radioproxy_connect_wifi(void);
meo_err_t radioproxy_start_zigbee(void);
meo_err_t radioproxy_connect_mqtt(const meo_radioproxy_config_t *config, void (*on_connection)(bool connected));

void radioproxy_publish(const char *subtopic, const char *payload);
