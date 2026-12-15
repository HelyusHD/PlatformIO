#pragma once
#include <communication/I_channel.h>

// a channel that sends and receives data over websockets
// it inherits from IChannel and only implements the sendData method to send data over websockets
template <typename Data> class espNow_channel : public IChannel<Data, int> {
protected:
  void requestData() override {
    Logger::verbose("espNow_channel: requesting data");
}
  bool sendData(int sockfd, const Data &data) override {
    if (this->connector == nullptr) {
      Logger::fatal("espNow_channel has no connector reference");
      return false;
    }
    return true;
  }
public:
  using IChannel<Data, int>::IChannel;

};