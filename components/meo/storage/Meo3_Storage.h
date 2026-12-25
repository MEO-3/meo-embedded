#pragma once

#include <nvs.h>
#include <stdint.h>
#include <string>

// Settings kept in NVS. Loads return false if the key is not stored.
class MeoStorage {
  public:
    bool begin();

    bool loadString(const char *key, std::string &valueOut);
    bool saveString(const char *key, const std::string &value);

    bool loadShort(const char *key, int16_t &valueOut);
    bool saveShort(const char *key, int16_t value);

  private:
    nvs_handle_t _nvs = 0;
};
