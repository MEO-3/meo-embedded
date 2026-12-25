#pragma once

#include "../Meo3_Types.h"
#include "../mqtt/Meo3_Mqtt.h"
#include <ArduinoJson.h>
#include <atomic>

class MeoMsg {
  public:
    typedef bool (*MeoWriteHandler)(int16_t value);
    typedef int16_t (*MeoReadHandler)();
    typedef bool (*MeoInvokeHandler)(int16_t value);

    // Properties and actions together
    static const uint8_t MEO_MAX_DECLS = 16;

    void addProp(MeoProp type, MeoWriteHandler onWrite, MeoReadHandler onRead);
    void addAct(MeoAct type, MeoInvokeHandler onInvoke);

    uint8_t propCount() const {
        return _propCount;
    }
    uint8_t propType(uint8_t idx) const {
        return idx < _propCount ? _props[idx].type : 0;
    }
    uint8_t propAccess(uint8_t idx) const {
        return idx < _propCount ? _props[idx].access : 0;
    }
    uint8_t actCount() const {
        return _actCount;
    }
    uint8_t actType(uint8_t idx) const {
        return idx < _actCount ? _acts[idx].type : 0;
    }

    void begin(MeoMqtt *mqtt, const char *deviceId);

    // Follow the broker connection. goOnline returns false if it cannot subscribe to requests.
    bool goOnline();
    void goOffline();
    bool isOnline() const {
        return _online;
    }

    // Run a request from the edge and reply to it
    void handleRequest(const char *payload, size_t length);

    // Safe to call from any task
    bool sendNotify(uint8_t idx, int16_t value);

  private:
    // Request ops; see specs__device_mqtt.md in the meo repo
    static const int OP_READ = 1;
    static const int OP_WRITE = 2;
    static const int OP_INVOKE = 3;

    struct Prop {
        uint8_t type;
        uint8_t access;
        MeoWriteHandler onWrite;
        MeoReadHandler onRead;
    };

    struct Act {
        uint8_t type;
        MeoInvokeHandler onInvoke;
    };

    MeoMqtt *_mqtt = nullptr;

    char _topicReq[40] = {0};
    char _topicRes[40] = {0};
    char _topicNotify[40] = {0};

    Prop _props[MEO_MAX_DECLS];
    // Last value of each property; the app's task and the device task both use it
    std::atomic<int16_t> _last[MEO_MAX_DECLS] = {};
    uint8_t _propCount = 0;
    Act _acts[MEO_MAX_DECLS];
    uint8_t _actCount = 0;

    std::atomic<bool> _online{false};

    void _handleProp(uint32_t seq, int op, uint8_t idx, int16_t value);
    void _handleAct(uint32_t seq, uint8_t idx, int16_t value);
    bool _replyOk(uint32_t seq);
    bool _replyOk(uint32_t seq, int16_t value);
    bool _replyErr(uint32_t seq, uint8_t code);
    bool _publish(const char *topic, const JsonDocument &doc);
};
