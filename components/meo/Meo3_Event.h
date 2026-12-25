#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <stddef.h>
#include <stdint.h>

enum class MeoEventType : uint8_t {
    NetworkConfig, // the edge wrote new Wi-Fi and broker settings over BLE; they are in storage
    WifiUp,
    WifiLost,
    MqttUp,
    MqttDown,
    Request, // a message from the edge, in payload
};

struct MeoEvent {
    MeoEventType type;
    uint16_t length;
    char payload[256];
};

// Carries events from the Wi-Fi, MQTT and BLE tasks to the device task, in the order they happened.
class MeoEventQueue {
  public:
    bool begin();

    // Both never block. An MQTT callback holds the client lock, which the device task needs to
    // publish, so waiting here for the device task to make room could deadlock.
    void post(MeoEventType type);
    void postRequest(const char *payload, size_t length);

    // Returns false if no event arrives in time
    bool wait(MeoEvent &event, TickType_t ticks);

  private:
    static const UBaseType_t LENGTH = 12;
    // Slots requests may not use, so a burst of them cannot push out a connection event
    static const UBaseType_t RESERVED = 6;

    QueueHandle_t _queue = nullptr;
};
