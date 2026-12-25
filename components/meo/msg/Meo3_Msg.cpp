#include "Meo3_Msg.h"
#include "Meo3_MsgErr.h"
#include <esp_log.h>

static const char *TAG = "MSG";

void MeoMsg::addProp(MeoProp type, MeoWriteHandler onWrite, MeoReadHandler onRead) {
    if (_propCount + _actCount >= MEO_MAX_DECLS) {
        ESP_LOGE(TAG, "Declaration table full (%u); ignoring prop type %u", MEO_MAX_DECLS,
                 (uint8_t)type);
        return;
    }
    uint8_t access = meoPropMaxAccess(type);
    if ((onWrite && !(access & MEO_ACCESS_WRITE)) || (onRead && !(access & MEO_ACCESS_READ))) {
        ESP_LOGE(TAG, "Prop type %u does not allow this handler; ignoring", (uint8_t)type);
        return;
    }
    // Without a write handler the property is read-only
    if (!onWrite)
        access &= ~MEO_ACCESS_WRITE;
    _props[_propCount++] = {(uint8_t)type, access, onWrite, onRead};
}

void MeoMsg::addAct(MeoAct type, MeoInvokeHandler onInvoke) {
    if (_propCount + _actCount >= MEO_MAX_DECLS) {
        ESP_LOGE(TAG, "Declaration table full (%u); ignoring act type %u", MEO_MAX_DECLS,
                 (uint8_t)type);
        return;
    }
    if (!onInvoke) {
        ESP_LOGE(TAG, "Act type %u has no invoke handler; ignoring", (uint8_t)type);
        return;
    }
    _acts[_actCount++] = {(uint8_t)type, onInvoke};
}

void MeoMsg::begin(MeoMqtt *mqtt, const char *deviceId) {
    _mqtt = mqtt;
    snprintf(_topicReq, sizeof(_topicReq), "meo/v1/device/%s/req", deviceId);
    snprintf(_topicRes, sizeof(_topicRes), "meo/v1/device/%s/res", deviceId);
    snprintf(_topicNotify, sizeof(_topicNotify), "meo/v1/device/%s/notify", deviceId);
}

bool MeoMsg::goOnline() {
    // Clean session on every connect, so subscribe each time
    _online = _mqtt->subscribe(_topicReq, 1);
    if (_online)
        ESP_LOGI(TAG, "Messaging online (%s)", _topicReq);
    return _online;
}

void MeoMsg::goOffline() {
    _online = false;
}

bool MeoMsg::sendNotify(uint8_t idx, int16_t value) {
    if (idx >= _propCount) {
        ESP_LOGW(TAG, "sendNotify: no prop at index %u", idx);
        return false;
    }
    // Only a readable property holds a value; a notify-only one is an event
    if (_props[idx].access & MEO_ACCESS_READ)
        _last[idx] = value;
    if (!_online)
        return false;
    JsonDocument doc;
    doc["prop"] = idx;
    doc["value"] = value;
    return _publish(_topicNotify, doc);
}

void MeoMsg::handleRequest(const char *payload, size_t length) {
    JsonDocument doc;
    if (deserializeJson(doc, payload, length) || !doc["seq"].is<uint32_t>()) {
        ESP_LOGW(TAG, "Dropped message without valid seq");
        return;
    }
    uint32_t seq = doc["seq"];
    int op = doc["op"] | 0;
    const char *key = op == OP_INVOKE ? "act" : "prop";
    // Write needs a value; for invoke it is optional, and read ignores it
    bool valueOk = op == OP_WRITE ? doc["value"].is<int16_t>()
                                  : doc["value"].isNull() || doc["value"].is<int16_t>();
    if (op < OP_READ || op > OP_INVOKE || !doc[key].is<uint8_t>() || !valueOk) {
        ESP_LOGW(TAG, "Bad request seq=%u", (unsigned)seq);
        _replyErr(seq, MEO_ERR_BAD_REQUEST);
        return;
    }

    uint8_t idx = doc[key];
    int16_t value = doc["value"] | 0;
    if (op == OP_INVOKE)
        _handleAct(seq, idx, value);
    else
        _handleProp(seq, op, idx, value);
}

void MeoMsg::_handleProp(uint32_t seq, int op, uint8_t idx, int16_t value) {
    if (idx >= _propCount) {
        ESP_LOGW(TAG, "Unknown prop idx %u", idx);
        _replyErr(seq, MEO_ERR_UNKNOWN_INDEX);
        return;
    }

    const Prop &prop = _props[idx];
    uint8_t needed = op == OP_READ ? MEO_ACCESS_READ : MEO_ACCESS_WRITE;
    if (!(prop.access & needed)) {
        _replyErr(seq, MEO_ERR_OP_NOT_SUPPORTED);
        return;
    }

    if (op == OP_READ) {
        if (prop.onRead)
            _last[idx] = prop.onRead();
        _replyOk(seq, _last[idx]);
        return;
    }

    if (!prop.onWrite(value)) {
        _replyErr(seq, MEO_ERR_HANDLE_FAILED);
        return;
    }
    _last[idx] = value;
    _replyOk(seq, value);
}

void MeoMsg::_handleAct(uint32_t seq, uint8_t idx, int16_t value) {
    if (idx >= _actCount) {
        ESP_LOGW(TAG, "Unknown act idx %u", idx);
        _replyErr(seq, MEO_ERR_UNKNOWN_INDEX);
        return;
    }
    if (!_acts[idx].onInvoke(value)) {
        _replyErr(seq, MEO_ERR_HANDLE_FAILED);
        return;
    }
    _replyOk(seq);
}

bool MeoMsg::_replyOk(uint32_t seq) {
    JsonDocument doc;
    doc["seq"] = seq;
    doc["ok"] = true;
    return _publish(_topicRes, doc);
}

bool MeoMsg::_replyOk(uint32_t seq, int16_t value) {
    JsonDocument doc;
    doc["seq"] = seq;
    doc["ok"] = true;
    doc["value"] = value;
    return _publish(_topicRes, doc);
}

bool MeoMsg::_replyErr(uint32_t seq, uint8_t code) {
    JsonDocument doc;
    doc["seq"] = seq;
    doc["ok"] = false;
    doc["error"] = code;
    return _publish(_topicRes, doc);
}

bool MeoMsg::_publish(const char *topic, const JsonDocument &doc) {
    char buf[96];
    size_t n = serializeJson(doc, buf, sizeof(buf));
    return n > 0 && n < sizeof(buf) && _mqtt->publish(topic, buf);
}
