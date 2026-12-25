#include "Meo3_Device.h"
#include <esp_log.h>
#include <esp_mac.h>

static const char *TAG = "DEVICE";

MeoDevice &MeoDevice::withModel(const char *model) {
    if (model && model[0])
        _model = model;
    return *this;
}

MeoDevice &MeoDevice::withFwVersion(const char *version) {
    if (version && version[0])
        _fwVersion = version;
    return *this;
}

MeoDevice &MeoDevice::withProp(MeoProp type, MeoMsg::MeoWriteHandler onWrite,
                               MeoMsg::MeoReadHandler onRead) {
    _msg.addProp(type, onWrite, onRead);
    return *this;
}

MeoDevice &MeoDevice::withAct(MeoAct type, MeoMsg::MeoInvokeHandler onInvoke) {
    _msg.addAct(type, onInvoke);
    return *this;
}

MeoDevice &MeoDevice::withOnline(OnlineHandler onOnline) {
    _onOnline = onOnline;
    return *this;
}

MeoDevice &MeoDevice::withWifi(const char *ssid, const char *pass) {
    _wifiSsid = ssid;
    _wifiPass = pass;
    return *this;
}

MeoDevice &MeoDevice::withBroker(const char *host, uint16_t port) {
    _brokerHost = host;
    _brokerPort = port;
    return *this;
}

size_t MeoDevice::buildInfoPayload(char *out, size_t size) const {
    if (!out || size == 0)
        return 0;

    JsonDocument doc;
    doc["macAddr"] = _deviceId.c_str();
    doc["model"] = _model;
    doc["fwVersion"] = _fwVersion;
    JsonArray props = doc["props"].to<JsonArray>();
    for (uint8_t i = 0; i < _msg.propCount(); ++i) {
        JsonArray prop = props.add<JsonArray>();
        prop.add(_msg.propType(i));
        prop.add(_msg.propAccess(i));
    }
    JsonArray acts = doc["acts"].to<JsonArray>();
    for (uint8_t i = 0; i < _msg.actCount(); ++i)
        acts.add(_msg.actType(i));

    if (doc.overflowed() || measureJson(doc) >= size)
        return 0;
    return serializeJson(doc, out, size);
}

bool MeoDevice::sendNotify(uint8_t idx, int16_t value) {
    return _msg.sendNotify(idx, value);
}

bool MeoDevice::begin() {
    if (!_events.begin() || !_storage.begin()) {
        ESP_LOGE(TAG, "Storage init failed");
        return false;
    }
    if (!_wifi.begin(&_events)) {
        ESP_LOGE(TAG, "Wi-Fi init failed");
        return false;
    }

    // Lowercase hex, no separators — used as the device id in MQTT topics
    uint8_t mac[6] = {};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char id[13];
    snprintf(id, sizeof(id), "%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4],
             mac[5]);
    _deviceId = id;

    // 512 B is the BLE attribute max; an oversized report is served empty, so the
    // edge cannot provision the device.
    char info[513];
    if (buildInfoPayload(info, sizeof(info)) == 0) {
        ESP_LOGE(TAG, "Device info report over 512 B; shorten the model name");
        info[0] = '\0';
    }

    std::string setupName = std::string("MEO-Setup-") + _model;
    if (!_ble.begin(setupName.c_str()) || !_prov.begin(&_ble, &_storage, &_events, info)) {
        ESP_LOGE(TAG, "BLE provisioning init failed");
        return false;
    }

    return xTaskCreate([](void *self) { static_cast<MeoDevice *>(self)->_run(); }, "meo", 6144,
                       this, 5, nullptr) == pdPASS;
}

void MeoDevice::_run() {
    if (_wifiSsid)
        _join(_wifiSsid, _wifiPass ? _wifiPass : "");
    else
        _joinStored();

    MeoEvent event;
    while (true) {
        TickType_t wait = portMAX_DELAY;
        if (_joining) {
            TickType_t elapsed = xTaskGetTickCount() - _joinStart;
            TickType_t timeout = pdMS_TO_TICKS(JOIN_TIMEOUT_MS);
            wait = elapsed < timeout ? timeout - elapsed : 0;
        }
        if (_events.wait(event, wait))
            _handleEvent(event);
        else
            _joinFailed();
    }
}

void MeoDevice::_handleEvent(const MeoEvent &event) {
    switch (event.type) {
    case MeoEventType::NetworkConfig:
        // Once provisioned, a new config is only stored; it takes effect on the next boot
        if (!_provisioned) {
            _prov.setState("connecting");
            _joinStored();
        }
        break;

    case MeoEventType::WifiUp:
        _joining = false;
        _prov.setState("connected");
        _ble.stopAdvertising();
        ESP_LOGI(TAG, "Wi-Fi connected [%s]", _deviceId.c_str());
        if (!_provisioned) {
            _provisioned = true;
            _startMsg();
        }
        break;

    case MeoEventType::WifiLost:
        // Reported well before the MQTT client would notice. Its connection may outlive a short
        // drop, so restart it to get an MqttUp again.
        if (_msg.isOnline()) {
            _goOffline();
            _mqtt.reconnect();
        }
        break;

    case MeoEventType::MqttUp:
        // Wi-Fi may have dropped since this event was posted
        if (_wifi.isConnected() && _msg.goOnline()) {
            if (_onOnline)
                _onOnline(true);
        } else {
            _mqtt.reconnect();
        }
        break;

    case MeoEventType::MqttDown:
        _goOffline();
        break;

    case MeoEventType::Request:
        // Dropped once offline: a late command must not run after the offline handler
        if (_msg.isOnline())
            _msg.handleRequest(event.payload, event.length);
        break;
    }
}

// Join the network saved by BLE provisioning, or advertise if there is none.
void MeoDevice::_joinStored() {
    std::string ssid, pass;
    if (!_storage.loadString("wifi_ssid", ssid) || ssid.empty()) {
        _ble.startAdvertising();
        ESP_LOGI(TAG, "Not provisioned; BLE advertising");
        return;
    }
    _storage.loadString("wifi_pass", pass);
    _join(ssid, pass);
}

void MeoDevice::_join(const std::string &ssid, const std::string &pass) {
    _joinStart = xTaskGetTickCount();
    _joining = true;
    if (!_wifi.connect(ssid, pass))
        _joinFailed();
}

// Open provisioning so the edge can send another network. Wi-Fi keeps retrying meanwhile, so the
// device also recovers when its network comes back.
void MeoDevice::_joinFailed() {
    _joining = false;
    _prov.setState("failed", "Wi-Fi connection failed");
    _ble.startAdvertising();
    ESP_LOGW(TAG, "Wi-Fi connection failed; BLE advertising");
}

// The broker comes from withBroker() or from storage. Without one messaging stays off, but the
// device still runs.
void MeoDevice::_startMsg() {
    std::string host;
    uint16_t port = _brokerPort;
    if (_brokerHost) {
        host = _brokerHost;
    } else if (_storage.loadString("mq_host", host) && !host.empty()) {
        int16_t storedPort = 0;
        port = _storage.loadShort("mq_port", storedPort) ? (uint16_t)storedPort : 1883;
    } else {
        ESP_LOGW(TAG, "No broker info stored; messaging disabled (re-provision or withBroker)");
        return;
    }

    _msg.begin(&_mqtt, _deviceId.c_str());
    if (_mqtt.begin(&_events, host.c_str(), port, _deviceId.c_str()))
        ESP_LOGI(TAG, "Messaging starting (broker %s:%u)", host.c_str(), port);
    else
        ESP_LOGE(TAG, "Messaging init failed");
}

void MeoDevice::_goOffline() {
    if (!_msg.isOnline())
        return;
    _msg.goOffline();
    ESP_LOGW(TAG, "Offline");
    if (_onOnline)
        _onOnline(false);
}
