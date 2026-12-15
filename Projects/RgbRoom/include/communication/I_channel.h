#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <queue>
#include <vector>

#include <myConnector.h>

// applications can use this interface to send and receive data over a channel
// Data is the type of data that is sent over the channel, ConnectionHandle is the type of handle that is used to identify a connection (e.g. a socket fd, or a mac address)
template <typename Data, typename ConnectionHandle> class IChannel {
protected:
  Data lastData{};                       // stores the last data that was pushed into the channel and processed by an application
  std::vector<ConnectionHandle> clients; // list of all connected clients
  MyConnector *connector = nullptr;      // connector reference used to handle data sending and receiving
  QueueHandle_t receivedData;            // stores the data that was received and hasnt been processed yet
  const ConnectionHandle selfHandle;

  virtual void onClientConnected(ConnectionHandle) {}
  virtual void onClientDisconnected(ConnectionHandle) {}
  virtual void requestData() = 0;

  // a header that is added in front of the data that is sent over a channel,
  struct ChannelHeader {
    uint8_t channelId; // the id of the channel that the data is sent over
    uint8_t contentType = 1; // 0 = registration, 1 = data
    ConnectionHandle sender; // the handle of the sender of the data, used to identify the sender on the recieving end
  };

  // a telegram is a message that is sent over the communication protocol layer, it contains the header and the data
  struct Telegram {
    ChannelHeader header;
    Data data;
  };

public:
  const int channelId;

  explicit IChannel(MyConnector *server_, int channelId_, const ConnectionHandle &selfHandle, int maxBufferSize = 10);
  virtual ~IChannel();

  void broadcast(const Data &data);
  void pull();

  void addClient(ConnectionHandle handle);
  void removeClient(ConnectionHandle handle);

  void registerOn(ConnectionHandle handle);

  void acceptTelegram(const Telegram &telegram);
  std::optional<Data> getData();

  virtual bool sendData(ConnectionHandle handle, const Data &data, const ChannelHeader &header = {}) = 0;
};

template <typename Data, typename ConnectionHandle>
IChannel<Data, ConnectionHandle>::IChannel(MyConnector *server_, int channelId_, const ConnectionHandle &selfHandle, int maxBufferSize)
    : connector(server_), channelId(channelId_), selfHandle(selfHandle), receivedData(xQueueCreate(maxBufferSize, sizeof(Data))) {}

template <typename Data, typename ConnectionHandle> IChannel<Data, ConnectionHandle>::~IChannel() {
  if (receivedData != nullptr) {
    vQueueDelete(receivedData);
    receivedData = nullptr;
  }
}

template <typename Data, typename ConnectionHandle> void IChannel<Data, ConnectionHandle>::broadcast(const Data &data) {
  lastData = data;
  ChannelHeader header;
  header.channelId = this->channelId;
  header.contentType = 1; // this makes this a data message
  header.sender = selfHandle;

  for (auto it = clients.begin(); it != clients.end();) {
    if (!sendData(*it, data, header))
      it = clients.erase(it);
    else
      ++it;
  }
}

template <typename Data, typename ConnectionHandle> void IChannel<Data, ConnectionHandle>::pull() { requestData(); }

template <typename Data, typename ConnectionHandle> void IChannel<Data, ConnectionHandle>::addClient(ConnectionHandle handle) {
  auto it = std::find(clients.begin(), clients.end(), handle);

  if (it == clients.end()) {
    Logger::verbose("channel: " + String(channelId) + " adding handle: " + String(handle));

    clients.push_back(handle);
    onClientConnected(handle);
  } else {
    Logger::verbose("channel: " + String(channelId) + " handle: " + String(handle) + " already in client list");
  }
}

template <typename Data, typename ConnectionHandle> void IChannel<Data, ConnectionHandle>::removeClient(ConnectionHandle handle) {
  Logger::verbose("channel: " + String(channelId) + " removing handle: " + String(handle));

  onClientDisconnected(handle);

  clients.erase(std::remove(clients.begin(), clients.end(), handle), clients.end());
}

template <typename Data, typename ConnectionHandle> void IChannel<Data, ConnectionHandle>::registerOn(ConnectionHandle handle) {
  Logger::verbose("channel: " + String(channelId) + " registering handle: " + String(handle));
  ChannelHeader header{};
  header.contentType = 0; // this makes this a registration message
  header.channelId = this->channelId;
  header.sender = selfHandle;
  this->sendData(handle, Data{}, header);
}

template <typename Data, typename ConnectionHandle> void IChannel<Data, ConnectionHandle>::acceptTelegram(const Telegram &telegram) {
  const ChannelHeader &header = telegram.header;
  const Data &data = telegram.data;
  uint8_t channelId = header.channelId;
  uint8_t contentType = header.contentType;
  if (contentType == 0) {
    Logger::verbose("Channel " + String(channelId) + ": received registration data");
    this->addClient(header.sender);
    return;
  }
  if (xQueueSend(receivedData, &data, 0) != pdPASS) {
    Logger::warning("Channel " + String(channelId) + ": receive queue overflow");
  }
}

template <typename Data, typename ConnectionHandle> std::optional<Data> IChannel<Data, ConnectionHandle>::getData() {
  Data data;
  if (xQueueReceive(receivedData, &data, 0) == pdTRUE) {
    lastData = data;
    return data;
  } else {
    return std::nullopt;
  }
}