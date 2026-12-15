#pragma once
#include <communication/I_channel.h>

// a channel that sends and receives data over websockets
// it inherits from IChannel and only implements the sendData method to send data over websockets
template <typename Data> class ws_channel : public IChannel<Data, int> {
protected:
  void requestData() override { Logger::verbose("ws_channel: not supposed to request data from connector, this is a ws channel"); }
  bool sendData(int sockfd, const Data &data, const ChannelHeader &header) override {
    if (this->connector == nullptr) {
      Logger::fatal("ws_channel has no connector reference");
      return false;
    }
    size_t len = sizeof(Data);
    header.channelId = this->channelId;
    uint8_t stream[sizeof(ChannelHeader) + len];
    memcpy(stream, &header, sizeof(ChannelHeader));
    memcpy(stream + sizeof(ChannelHeader), &data, len);
    esp_err_t result = this->connector->sendBinaryWsToClient(sockfd, stream, sizeof(ChannelHeader) + len);
    if (result != ESP_OK) {
      return false;
    }
    return true;
  }
public:
  using IChannel<Data, int>::IChannel;

};