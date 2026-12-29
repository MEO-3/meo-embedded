#pragma once

#include "meo_err.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *model;
    const char *fw_version;
} meo_radioproxy_config_t;

meo_err_t meo_radioproxy_init(const meo_radioproxy_config_t *config);
meo_err_t meo_radioproxy_start(void);

#ifdef __cplusplus
}
#endif
