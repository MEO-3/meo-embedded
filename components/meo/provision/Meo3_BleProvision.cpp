#include "Meo3_BleProvision.h"
#include <ArduinoJson.h>
#include <esp_log.h>
#include <esp_mac.h>
#include <string>

static const char *TAG = "PROV";

bool MeoBleProvision::begin(MeoBle *ble, MeoStorage *storage, MeoEventQueue *events,
                            const char *deviceInfo) {
    _storage = storage;
    _events = events;

    NimBLEService *svc = ble->createService(MEO_BLE_PROV_SERV_UUID);
    if (!svc)
        return false;
    NimBLECharacteristic *mac =
        svc->createCharacteristic(CH_UUID_DEVICE_MAC, NIMBLE_PROPERTY::READ);
    NimBLECharacteristic *config =
        svc->createCharacteristic(CH_UUID_NETWORK_CONFIG, NIMBLE_PROPERTY::WRITE);
    NimBLECharacteristic *info =
        svc->createCharacteristic(CH_UUID_DEVICE_INFO, NIMBLE_PROPERTY::READ);
    _chStatus = svc->createCharacteristic(CH_UUID_PROVISION_STATUS,
                                          NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    if (!mac || !config || !info || !_chStatus)
        return false;

    uint8_t addr[6] = {};
    esp_read_mac(addr, ESP_MAC_WIFI_STA);
    char macText[18];
    snprintf(macText, sizeof(macText), "%02X:%02X:%02X:%02X:%02X:%02X", addr[0], addr[1], addr[2],
             addr[3], addr[4], addr[5]);
    mac->setValue(std::string(macText));
    info->setValue(std::string(deviceInfo));
    ble->setCharWriteHandler(config, &MeoBleProvision::_onWriteStatic, this);
    setState("received");
    return true;
}

void MeoBleProvision::setState(const char *state, const char *message) {
    JsonDocument doc;
    doc["state"] = state;
    if (message)
        doc["message"] = message;
    std::string payload;
    serializeJson(doc, payload);
    _chStatus->setValue(payload);
    _chStatus->notify();
}

void MeoBleProvision::_onWriteStatic(NimBLECharacteristic *ch, void *ctx) {
    static_cast<MeoBleProvision *>(ctx)->_onWrite(ch);
}

void MeoBleProvision::_onWrite(NimBLECharacteristic *ch) {
    std::string payload = ch->getValue();
    JsonDocument doc;
    if (deserializeJson(doc, payload)) {
        _fail("Invalid network config JSON");
        return;
    }

    const char *ssid = doc["ssid"] | "";
    const char *password = doc["password"] | "";
    const char *brokerHost = doc["brokerHost"] | "";
    uint16_t brokerPort = doc["brokerPort"] | 1883;
    if (!ssid[0]) {
        _fail("Wi-Fi SSID is required");
        return;
    }
    if (!brokerHost[0]) {
        _fail("broker host is required");
        return;
    }

    if (!_storage->saveString("wifi_ssid", ssid) || !_storage->saveString("wifi_pass", password) ||
        !_storage->saveString("mq_host", brokerHost) ||
        !_storage->saveShort("mq_port", (int16_t)brokerPort)) {
        _fail("Could not save network config");
        return;
    }

    ESP_LOGI(TAG, "Network config received (broker %s:%u)", brokerHost, brokerPort);
    // Before the event, so it cannot overwrite the state the device task sets next
    setState("received");
    _events->post(MeoEventType::NetworkConfig);
}

void MeoBleProvision::_fail(const char *message) {
    ESP_LOGE(TAG, "%s", message);
    setState("failed", message);
}
