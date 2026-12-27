#pragma once

#include <cJSON.h>
#include <stdbool.h>
#include <stdint.h>

// Reads an integer field. Returns false if it is missing, not a whole number or out of range.
bool meo_json_get_int(const cJSON *doc, const char *key, int64_t min, int64_t max, int64_t *out);
