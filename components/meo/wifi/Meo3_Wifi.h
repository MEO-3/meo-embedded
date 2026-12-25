#pragma once

#include "../Meo3_Event.h"
#include <atomic>
#include <esp_event.h>
#include <esp_timer.h>
#include <string>

// Wi-Fi station. Posts WifiUp once it has an IP address and WifiLost when the link drops.
class MeoWifi {
  public:
    bool begin(MeoEventQueue *events);

    // Join this network, and keep retrying until it succeeds or another one is given
    bool connect(const std::string &ssid, const std::string &pass);

    bool isConnected() const {
        return _connected;
    }

  private:
    static const uint64_t RETRY_INTERVAL_US = 2000000;

    MeoEventQueue *_events = nullptr;
    esp_timer_handle_t _retryTimer = nullptr;
    std::atomic<bool> _connected{false};

    static void _onEvent(void *ctx, esp_event_base_t base, int32_t id, void *data);
};
