#pragma once
#include <espNowChannel/I_espNowChannel.h>

template <typename T> class EspNowChannel : public IEspNowChannel {
private:
  QueueHandle_t rxQueue; // the interrupt when reciving a ESP-NOW messages stores data here
  int maxBufferSize;
public:
  explicit EspNowChannel(int id_, int maxBufferSize_) : IEspNowChannel(id_), maxBufferSize(maxBufferSize_) { rxQueue = xQueueCreate(maxBufferSize_, sizeof(T)); }
  ~EspNowChannel() override {
    if (rxQueue != nullptr) {
      vQueueDelete(rxQueue);8
      rxQueue = nullptr;
    }
  }

  void acceptPayload(const uint8_t *payload, size_t len) override {
    if (len != sizeof(T)) {
      Logger::error("Received payload size does not match expected size for EspNowChannel");
      Logger::error("Expected size: " + String(sizeof(T)) + ", Received size: " + String(len));
      return;
    }
    T data{};
    memcpy(&data, payload, sizeof(T));
    xQueueSend(rxQueue, &data, 0);
  }

  std::optional<T> getData() {
    T data{};
    if (xQueueReceive(rxQueue, &data, 0) == pdTRUE) {
      return data;
    } else {
      return std::nullopt;
    }
  };
};