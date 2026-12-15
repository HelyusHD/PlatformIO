#pragma once
#include <espNowChannel/espNowDataStructure.h>
#include <myConnector.h>
#include <vector>

// used to send custom defined data structs between 2 devices
// can be thought of as an p2p port
// channels with the same channel id on 2 different devices talk over that
// channel
class IEspNowChannel {
private:
  MyConnector *connector = nullptr;
public:
  int id;
  QueueHandle_t rxQueue = nullptr; // the interrupt when reciving a ESP-NOW messages stores data here
  explicit IEspNowChannel(int id_) : id(id_) {}
  virtual ~IEspNowChannel() = default;
  // methods
  void setServer(MyConnector *server_) { connector = server_; }
  void sendData(MacAddress mac, uint8_t *payload, size_t len) {
    if (connector == nullptr) {
      Logger::fatal("EspNowChannel has no connector reference");
      return;
    }
    EspNowHeader header{id};
    esp_err_t result = connector->sendEspNowPackage(mac, header, payload, len);
    if (result != ESP_OK) {
      Logger::error("Failed to send ESP-NOW package: " + String(result));
    }
  }
  //template <typename T> esp_err_t sendEspNowPackage(MacAddress mac, EspNowHeader header, T data) { return connector->sendEspNowPackage(mac, header, data); }
  virtual void acceptPayload(const uint8_t *payload, size_t len) = 0; // writes recieved data into rxQueue
};