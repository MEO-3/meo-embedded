#pragma once

#include "meo.h"
#include <stddef.h>

// The properties and actions the app adds. The edge knows each by its index: its place among the
// properties, or among the actions.

#define MEO_DECLARATION_REPORT_MAX 512 // the longest value a BLE attribute can hold

typedef struct {
    meo_prop_type_t type;
    meo_write_fn on_write;
    uint8_t channel;
} meo_prop_t;

typedef struct {
    meo_act_type_t type;
    meo_action_fn on_invoke;
} meo_act_t;

// Refuse further additions. Returns false if any so far was not allowed.
bool meo_declaration_close(void);

// Both return NULL if there is none at this index
const meo_prop_t *meo_declaration_prop(uint8_t idx);
const meo_act_t *meo_declaration_act(uint8_t idx);

// The access the device declares for this property: its type's, without write if it has no handler
uint8_t meo_declaration_access(const meo_prop_t *prop);

// Writes the {"macAddr","model","fwVersion","props":[[type,access],...],"acts":[...]} report the
// edge reads during provisioning. Returns false if it does not fit. cJSON wants a few bytes more
// than MEO_DECLARATION_REPORT_MAX in out.
bool meo_declaration_report(const char *model, const char *fw_version, char *out, size_t size);
