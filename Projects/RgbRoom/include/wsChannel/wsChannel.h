#pragma once
#include <wsChannel/I_websocketChannel.h>

template <typename T> class WsChannel : public IWsChannel {
private:
  std::vector<T> receivedData; // store received data
  int maxBufferSize;           // maximum number of data items to store in the buffer

public:
  explicit WsChannel(int id_, int maxBufferSize_) : IWsChannel(id_), maxBufferSize(maxBufferSize_) { Logger::verbose("constructed websocket connection"); }
  T lastData;
  void acceptPayload(uint8_t *payload, size_t len) override {
    if (len != sizeof(T)) {
      Logger::error("Received payload size does not match expected size for TestWsChannel");
      Logger::error("Expected size: " + String(sizeof(T)) + ", Received size: " + String(len));
      return;
    }
    if (receivedData.size() >= maxBufferSize) {
      Logger::warning("Received data buffer is full, discarding new data");
      return;
    }
    T data{};
    memcpy(&data, payload, sizeof(T));
    lastData = data;
    receivedData.push_back(data);
  }

  std::optional<T> getData() {
    if (receivedData.empty()) {
      return std::nullopt;
    }

    T data = receivedData.front();
    receivedData.erase(receivedData.begin());
    return data;
  };
};

// if a new client connects to the WsChannel, send the last data to update it
// this special class overwrites the onClientConnected method of the IWsChannel class
template <typename T> class WsChannelInitialClientUpdate : public WsChannel<T> {
public:
  using WsChannel<T>::WsChannel;

  void onClientConnected(int sockfd) override { this->sendBinaryWsToClient(sockfd, reinterpret_cast<uint8_t *>(&this->lastData), sizeof(this->lastData)); }
};