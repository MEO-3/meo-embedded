#include "Meo3_Ble.h"

bool MeoBle::begin(const char *deviceName) {
    if (!NimBLEDevice::init(deviceName))
        return false;
    _server = NimBLEDevice::createServer();

    // The 128-bit service UUID fills the advertisement, so the name goes in the scan response
    NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
    adv->enableScanResponse(true);
    adv->setName(deviceName);
    return _server != nullptr;
}

void MeoBle::startAdvertising() {
    _server->advertiseOnDisconnect(true);
    NimBLEDevice::startAdvertising();
}

void MeoBle::stopAdvertising() {
    _server->advertiseOnDisconnect(false);
    NimBLEDevice::stopAdvertising();
}

NimBLEService *MeoBle::createService(const char *serviceUuid) {
    NimBLEService *svc = _server->createService(serviceUuid);
    if (svc)
        NimBLEDevice::getAdvertising()->addServiceUUID(svc->getUUID());
    return svc;
}

void MeoBle::setCharWriteHandler(NimBLECharacteristic *ch, OnWriteFn onWrite, void *userCtx) {
    ch->setCallbacks(new Callbacks(onWrite, userCtx)); // lives as long as the characteristic
}
