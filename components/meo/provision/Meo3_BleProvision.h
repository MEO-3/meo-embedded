#pragma once

#include "../Meo3_Event.h"
#include "../ble/Meo3_Ble.h"
#include "../storage/Meo3_Storage.h"

// MEO Edge provisioning contract; mirrors hub-integration/meo/src/provision/ble.rs in meo-edge.
#define MEO_BLE_PROV_SERV_UUID "7f5a0000-0f23-4b6a-9f5e-3c2a9f7e0100"
#define CH_UUID_DEVICE_MAC "7f5a0001-0f23-4b6a-9f5e-3c2a9f7e0100"
#define CH_UUID_NETWORK_CONFIG "7f5a0002-0f23-4b6a-9f5e-3c2a9f7e0100"
#define CH_UUID_PROVISION_STATUS "7f5a0003-0f23-4b6a-9f5e-3c2a9f7e0100"
#define CH_UUID_DEVICE_INFO "7f5a0004-0f23-4b6a-9f5e-3c2a9f7e0100"

// The BLE provisioning service. Saves the network config the edge writes and posts NetworkConfig.
class MeoBleProvision {
  public:
    // deviceInfo is the report served over the device info characteristic
    bool begin(MeoBle *ble, MeoStorage *storage, MeoEventQueue *events, const char *deviceInfo);

    // Report the provisioning state to the edge: received, connecting, connected or failed
    void setState(const char *state, const char *message = nullptr);

  private:
    MeoStorage *_storage = nullptr;
    MeoEventQueue *_events = nullptr;
    NimBLECharacteristic *_chStatus = nullptr;

    static void _onWriteStatic(NimBLECharacteristic *ch, void *ctx);
    void _onWrite(NimBLECharacteristic *ch);
    void _fail(const char *message);
};
