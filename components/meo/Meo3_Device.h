#pragma once

#include "Meo3_Event.h"
#include "Meo3_Types.h"
#include <atomic>
#include <string>

#include "ble/Meo3_Ble.h"
#include "mqtt/Meo3_Mqtt.h"
#include "msg/Meo3_Msg.h"
#include "provision/Meo3_BleProvision.h"
#include "storage/Meo3_Storage.h"
#include "wifi/Meo3_Wifi.h"

// A MEO device. It runs in its own task, and every handler is called on that task, one at a time.
class MeoDevice {
  public:
    typedef void (*OnlineHandler)(bool online);

    // Model reported to the edge (default "MEO Device")
    MeoDevice &withModel(const char *model);

    // Firmware version reported to the edge (default "0.0.0")
    MeoDevice &withFwVersion(const char *version);

    // Declare a property before begin(); its index is its order among the properties. Either
    // handler may be null: a read without one answers the last value written or sent (0 after
    // boot), a write without one replies MEO_ERR_OP_NOT_SUPPORTED. A handler the type does not
    // allow rejects the property. Changing the declarations after provisioning requires
    // re-provisioning.
    MeoDevice &withProp(MeoProp type, MeoMsg::MeoWriteHandler onWrite = nullptr,
                        MeoMsg::MeoReadHandler onRead = nullptr);

    // Declare an action before begin(); its index is its order among the actions. onInvoke gets
    // the edge's argument, 0 when it sends none.
    MeoDevice &withAct(MeoAct type, MeoMsg::MeoInvokeHandler onInvoke);

    // Called with true once the edge can reach the device and with false when the link drops. No
    // write or action handler runs between a false and the next true.
    MeoDevice &withOnline(OnlineHandler onOnline);

    // Wi-Fi credentials that bypass BLE provisioning (development)
    MeoDevice &withWifi(const char *ssid, const char *pass);

    // MQTT broker that overrides the provisioned one (development)
    MeoDevice &withBroker(const char *host, uint16_t port = 1883);

    // Serialize the {"macAddr","model","fwVersion","props":[[type,access],...],"acts":[...]}
    // report served over the BLE device info characteristic into out. Returns length, or 0 if
    // out is too small.
    size_t buildInfoPayload(char *out, size_t size) const;

    // Publish the value of the property at this index. Values are int16; send decimals scaled
    // x100 (23.45 -> 2345). Returns false while offline or for an undeclared index.
    bool sendNotify(uint8_t idx, int16_t value);

    // Start storage, Wi-Fi, BLE provisioning and the device task. Returns without waiting for a
    // connection; false if one of them fails to start.
    bool begin();

    // Status; these and sendNotify are safe to call from any task
    bool isProvisioned() const { // has joined Wi-Fi since boot
        return _provisioned;
    }
    bool isWifiConnected() const {
        return _wifi.isConnected();
    }
    bool isMqttConnected() const {
        return _msg.isOnline();
    }

  private:
    static const uint32_t JOIN_TIMEOUT_MS = 15000;

    const char *_model = "MEO Device";
    const char *_fwVersion = "0.0.0";
    OnlineHandler _onOnline = nullptr;

    // Development overrides; normally loaded from storage
    const char *_wifiSsid = nullptr;
    const char *_wifiPass = nullptr;
    const char *_brokerHost = nullptr;
    uint16_t _brokerPort = 1883;

    std::string _deviceId; // Wi-Fi MAC — stable device identity

    MeoEventQueue _events;
    MeoStorage _storage;
    MeoWifi _wifi;
    MeoBle _ble;
    MeoBleProvision _prov;
    MeoMqtt _mqtt;
    MeoMsg _msg;

    std::atomic<bool> _provisioned{false};
    bool _joining = false; // waiting up to JOIN_TIMEOUT_MS for Wi-Fi
    TickType_t _joinStart = 0;

    void _run();
    void _handleEvent(const MeoEvent &event);
    void _joinStored();
    void _join(const std::string &ssid, const std::string &pass);
    void _joinFailed();
    void _startMsg();
    void _goOffline();
};
