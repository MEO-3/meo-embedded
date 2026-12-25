#pragma once

#include <NimBLEDevice.h>

// Thin wrapper around NimBLE: the server, one advertised service and write handlers as plain
// function pointers.
class MeoBle {
  public:
    typedef void (*OnWriteFn)(NimBLECharacteristic *ch, void *userCtx);

    // Start the BLE stack with this advertised name
    bool begin(const char *deviceName);

    // While advertising is on it resumes after a client disconnects
    void startAdvertising();
    void stopAdvertising();

    // Create a service and add it to the advertisement
    NimBLEService *createService(const char *serviceUuid);

    // onWrite runs on the BLE task
    void setCharWriteHandler(NimBLECharacteristic *ch, OnWriteFn onWrite, void *userCtx);

  private:
    NimBLEServer *_server = nullptr;

    class Callbacks : public NimBLECharacteristicCallbacks {
      public:
        Callbacks(OnWriteFn fn, void *ctx) : _fn(fn), _ctx(ctx) {}
        void onWrite(NimBLECharacteristic *ch, NimBLEConnInfo &) override {
            _fn(ch, _ctx);
        }

      private:
        OnWriteFn _fn;
        void *_ctx;
    };
};
