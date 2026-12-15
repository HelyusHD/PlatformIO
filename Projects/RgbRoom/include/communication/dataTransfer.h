#pragma once
#include <cstdint>
#include <vector>

constexpr size_t MAX_PACKET_SIZE = 1470;

// network packet
struct RxPacket {
    size_t len;
    uint8_t data[MAX_PACKET_SIZE];
};



// the transferType enum is used to identify the type of transfer, it is part of the transferHeader struct
enum class transferType : uint8_t {
  joinRequest = 0,
  leaveRequest = 1,
  newData = 2,
  clientJoined = 3,
  clientLeft = 4,
  clientList = 5,
  unreachable = 255,
};
// always in front of data, sometimes the data is empty, but the header is always present, this is used to identify the type of transfer that is being sent
template <typename ConnectionHandle> struct transferHeader {
  ConnectionHandle handleContext; // if data is send, this is the senders handle. in case of a joinRequest or leaveRequest, this is the handle of the client that wants to join or leave. in case of a
                                  // clientJoined or clientLeft, this is the handle of the client that joined or left
  transferType type;              // the type of transfer that is being sent
};
// a telegram is a message that is sent over the communication protocol layer if there is data to send, it contains the header and the data which is used to communicate the value of an channel, but also to send client lists
template <typename Data, typename ConnectionHandle> struct transferTelegram {
  transferHeader<ConnectionHandle> header;
  Data data;
};
// manages a list of clients and the data transfere layer between them, it is used by the Master and Client classes to manage the list of clients and the data transfer between them
template <typename ConnectionHandle> class ClientList {
protected:
  std::vector<ConnectionHandle> clients;                                                     // list of all connected clients
  bool addClient(ConnectionHandle handle);                                                   // adds handle to list
  bool removeClient(ConnectionHandle handle);                                                // removes handle from list
  virtual void sendBitStream(ConnectionHandle handle, const uint8_t *data, size_t size) = 0; // sends a bitstream to handle
  virtual ConnectionHandle masterHandle() = 0;                                               // returns the handle of the master device
public:
  ClientList() = default;
  virtual ~ClientList() = default;
  const std::vector<ConnectionHandle> &getClients() const { return clients; } // returns a copy of the client list
};

// interface to write new values to Data and to receive new values of Data
template <typename ConnectionHandle, typename Data> class Client : public ClientList<ConnectionHandle> {
private:
  ConnectionHandle selfHandle; // the handle of the device this is running on
  Data data;                   // the value of the data that is being transferred between the clients
  QueueHandle_t receivedData;  // stores the data that was received and hasnt been processed yet

public:
  Client(ConnectionHandle selfHandle_, int queueLength) : selfHandle(selfHandle_), receivedData(xQueueCreate(queueLength, sizeof(transferTelegram<Data, ConnectionHandle>))) {}
  ~Client() {
    if (receivedData != nullptr) {
      vQueueDelete(receivedData);
      receivedData = nullptr;
    }
  }
  void registerOnMaster(); // sends a joinRequest to the master device, the master will respond with a clientJoined telegram and the client list
  void setData(const Data &data_);
  Data getData() { return data; }
  void acceptTelegram(const transferTelegram<Data, ConnectionHandle> &telegram); // accepts a telegram and stores it in thred safe queue
  void handleQueue(); // handles next telegram stored in queue, if it is a newData telegram, it updates the data value, if it is a clientJoined or clientLeft telegram, it updates the client list
};

template <typename ConnectionHandle> class Master : public ClientList<ConnectionHandle> {
private:
  QueueHandle_t receivedData; // stores the data that was received and hasnt been processed yet
public:
  Master(int queueLength) : receivedData(xQueueCreate(queueLength, sizeof(transferHeader<ConnectionHandle>))) {}
  ~Master() {
    if (receivedData != nullptr) {
      vQueueDelete(receivedData);
      receivedData = nullptr;
    }
  }
  void acceptTelegram(const transferTelegram<std::vector<ConnectionHandle>, ConnectionHandle> &telegram); // accepts a telegram and stores it in thred safe queue
  void handleQueue(); // handles next joinRequest or leaveRequest telegram in queue, updates the client list and sends clientJoined and clientLeft telegrams to all clients
};

template <typename ConnectionHandle, typename Data> void Client<ConnectionHandle, Data>::registerOnMaster() {
  {
    this->sendBitStream(this->masterHandle(), reinterpret_cast<const uint8_t *>(&transferHeader<ConnectionHandle>{this->selfHandle, transferType::joinRequest}),
                        sizeof(transferHeader<ConnectionHandle>));
  }
}
template <typename ConnectionHandle, typename Data> void Client<ConnectionHandle, Data>::setData(const Data &data_) {
  this->data = data_;
  for (auto it = this->getClients().begin(); it != this->getClients().end(); ++it) {
    transferHeader<ConnectionHandle> header{this->selfHandle, transferType::newData};
    transferTelegram<Data, ConnectionHandle> telegram{header, this->data};
    this->sendBitStream(*it, reinterpret_cast<const uint8_t *>(&telegram), sizeof(telegram));
  }
}

template <typename ConnectionHandle, typename Data> void Client<ConnectionHandle, Data>::handleQueue() {
  transferTelegram<Data, ConnectionHandle> telegram;
  if (xQueueReceive(this->receivedData, &telegram, 0) != pdPASS) {
    return;
  }
  if (telegram.header.type == transferType::newData) {
    this->data = telegram.data;
  } else if (telegram.header.type == transferType::clientJoined) {
    this->addClient(telegram.header.handleContext);
  } else if (telegram.header.type == transferType::clientLeft) {
    this->removeClient(telegram.header.handleContext);
  }
}

template <typename ConnectionHandle> bool ClientList<ConnectionHandle>::addClient(ConnectionHandle handle) {

  auto it = std::find(this->clients.begin(), this->clients.end(), handle);
  if (it == this->clients.end()) {
    this->clients.push_back(handle);
    return true;
  }
  return false;
}
template <typename ConnectionHandle> bool ClientList<ConnectionHandle>::removeClient(ConnectionHandle handle) {
  auto it = std::find(this->clients.begin(), this->clients.end(), handle);
  if (it != this->clients.end()) {
    this->clients.erase(it);
    return true;
  }
  return false;
}

template <typename ConnectionHandle> void Master<ConnectionHandle>::acceptTelegram(const transferTelegram<std::vector<ConnectionHandle>, ConnectionHandle> &telegram) {
  if (xQueueSend(this->receivedData, &telegram, 0) != pdPASS) {
  }
}
template <typename ConnectionHandle> void Master<ConnectionHandle>::handleQueue() {
  transferHeader<ConnectionHandle> header;
  if (xQueueReceive(this->receivedData, &header, 0) != pdPASS) {
    return;
  }
  if (header.type == transferType::joinRequest) {
    if (this->addClient(header.handleContext)) {

      size_t size = sizeof(transferHeader<ConnectionHandle>) + sizeof(uint8_t) + clients.size() * sizeof(ConnectionHandle); // buffer size for message we assemble

      uint8_t *buffer = new uint8_t[size]; // buffer for message we assemble

      auto *header = reinterpret_cast<transferHeader<ConnectionHandle> *>(buffer); // adding transferHeader
      header->type = transferType::clientList;
      header->handleContext = this->masterHandle();

      memcpy(buffer, clients.size(), sizeof(uint8_t));                                                                                        // adding ConnectionHandle count
      memcpy(buffer + sizeof(uint8_t) + sizeof(transferHeader<ConnectionHandle>), clients.data(), clients.size() * sizeof(ConnectionHandle)); // adding ConnectionHandles

      this->sendBitStream(header.handleContext, buffer, size);

      delete[] buffer;

      for (auto it = this->clients.begin(); it != this->clients.end(); ++it) {
        if (*it != header.handleContext) {
          this->sendBitStream(*it, reinterpret_cast<const uint8_t *>(&transferHeader<ConnectionHandle>{header.handleContext, transferType::clientJoined}), sizeof(transferHeader<ConnectionHandle>));
        }
      }
    }
  } else if (header.type == transferType::leaveRequest) {
    if (this->removeClient(header.handleContext)) {
      for (auto it = this->clients.begin(); it != this->clients.end(); ++it) {
        if (*it != header.handleContext) {
          this->sendBitStream(*it, reinterpret_cast<const uint8_t *>(&transferHeader<ConnectionHandle>{header.handleContext, transferType::clientLeft}), sizeof(transferHeader<ConnectionHandle>));
        }
      }
    }
  }
}
