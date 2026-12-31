// Adapted from claude-desktop-buddy, Copyright 2026 Anthropic, PBC (MIT; see
// LICENSE-claude-desktop-buddy).
#include "ble_bridge.h"

#include <Arduino.h>
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLESecurity.h>
#include <BLEServer.h>
#include <freertos/stream_buffer.h>

#define NUS_SERVICE_UUID "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define NUS_RX_UUID      "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define NUS_TX_UUID      "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

// Written by the BLE task, read by loop(). Holds two of the largest (4 KB)
// messages the desktop sends.
static StreamBufferHandle_t rx = nullptr;

static BLEServer*         server = nullptr;
static BLECharacteristic* txChar = nullptr;
static volatile bool      connected = false;
static volatile bool      secure = false;
static volatile int32_t   passkey = -1;
static volatile uint16_t  mtu = 23;

class RxCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    std::string v = c->getValue();
    if (!v.empty()) xStreamBufferSend(rx, v.data(), v.size(), 0);
  }
};

class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer*) override {
    connected = true;
    Serial.println("[ble] connected");
  }
  void onDisconnect(BLEServer*) override {
    connected = false;
    secure = false;
    passkey = -1;
    mtu = 23;
    // End any half-received line so it can't run into the next connection's.
    xStreamBufferSend(rx, "\n", 1, 0);
    Serial.println("[ble] disconnected");
    BLEDevice::startAdvertising();
  }
  void onMtuChanged(BLEServer*, esp_ble_gatts_cb_param_t* param) override {
    mtu = param->mtu.mtu;
  }
};

// We are DisplayOnly: the stack picks a passkey, we show it, and the user
// types it on the desktop.
class SecCallbacks : public BLESecurityCallbacks {
  uint32_t onPassKeyRequest() override { return 0; }
  bool onConfirmPIN(uint32_t) override { return false; }
  bool onSecurityRequest() override { return true; }
  void onPassKeyNotify(uint32_t pk) override { passkey = (int32_t)pk; }
  void onAuthenticationComplete(esp_ble_auth_cmpl_t cmpl) override {
    passkey = -1;
    secure = cmpl.success;
    Serial.printf("[ble] pairing %s\n", cmpl.success ? "ok" : "failed");
    if (!cmpl.success && server) server->disconnect(server->getConnId());
  }
};

void bleInit(const char* deviceName) {
  rx = xStreamBufferCreate(8192, 1);

  BLEDevice::init(deviceName);
  BLEDevice::setMTU(517);
  BLEDevice::setEncryptionLevel(ESP_BLE_SEC_ENCRYPT_MITM);
  BLEDevice::setSecurityCallbacks(new SecCallbacks());

  server = BLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());
  BLEService* svc = server->createService(NUS_SERVICE_UUID);

  txChar = svc->createCharacteristic(NUS_TX_UUID, BLECharacteristic::PROPERTY_NOTIFY);
  txChar->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
  BLE2902* cccd = new BLE2902();
  cccd->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED | ESP_GATT_PERM_WRITE_ENCRYPTED);
  txChar->addDescriptor(cccd);

  BLECharacteristic* rxChar = svc->createCharacteristic(
      NUS_RX_UUID, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  rxChar->setAccessPermissions(ESP_GATT_PERM_WRITE_ENCRYPTED);
  rxChar->setCallbacks(new RxCallbacks());

  svc->start();

  BLESecurity sec;
  sec.setAuthenticationMode(ESP_LE_AUTH_REQ_SC_MITM_BOND);
  sec.setCapability(ESP_IO_CAP_OUT);
  sec.setKeySize(16);
  sec.setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  sec.setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);

  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(NUS_SERVICE_UUID);
  adv->setScanResponse(true);
  BLEDevice::startAdvertising();
  Serial.printf("[ble] advertising as %s\n", deviceName);
}

bool bleConnected() { return connected; }
bool bleSecure() { return secure; }
int32_t blePasskey() { return passkey; }

void bleClearBonds() {
  int n = esp_ble_get_bond_device_num();
  if (n <= 0) return;
  std::vector<esp_ble_bond_dev_t> bonds(n);
  esp_ble_get_bond_device_list(&n, bonds.data());
  for (int i = 0; i < n; i++) esp_ble_remove_bond_device(bonds[i].bd_addr);
}

int bleRead() {
  uint8_t b;
  return xStreamBufferReceive(rx, &b, 1, 0) == 1 ? b : -1;
}

bool bleWrite(const char* data, size_t len) {
  if (!connected) return false;
  // A notification carries at most MTU - 3 bytes.
  const size_t chunk = min<size_t>(mtu - 3, 180);
  for (size_t sent = 0; sent < len;) {
    size_t n = min(len - sent, chunk);
    txChar->setValue((uint8_t*)data + sent, n);
    txChar->notify();
    sent += n;
    delay(4);  // let the BLE stack flush
  }
  return connected;
}
