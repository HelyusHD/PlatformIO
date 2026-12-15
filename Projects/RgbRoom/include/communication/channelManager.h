#pragma once
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

constexpr size_t MAX_PACKET_SIZE = 1470;
const uuid MASTER_UUID = 0;
const uint8_t MAX_CHANNELS_ON_DEVICE = 30;

using uuid = uint32_t;

// network packet
struct RxPacket {
  size_t len;
  uint8_t data[MAX_PACKET_SIZE];
};

struct MessageHeader {
  uuid senderId;    // who ever wrote the message into dataWrite
  uuid channelId;   // identifies the channel
  uint64_t counter; // makes sure updates follow a determenistic order
};

template <typename Data> struct Message {
  MessageHeader header;
  Data body;
};
// communicates uuids of channels present on a ConnectionHandle
// this is the only Data type of the Masters Channels, which are used to sync a uuid list
template <typename ConnectionHandle> struct DeviceChannels {
  ConnectionHandle device;            // where do those channels exist?
  uint8_t count;                      // how many channels are in uuids ?
  uuid[MAX_CHANNELS_ON_DEVICE] uuids; // the uuids of the channels
};

// interface class so we can address channels with different Data the same way
class IChannel {
public:
  virtual ~IChannel() = default;
};

template <typename Data> class Channel;
template <typename Data> class Handle {
  Channel<Data> *ptr;

public:
  Handle(Channel<Data> *ptr) : ptr(ptr) {}
  void write(const Data &data, uuid senderId); // todo: move senderId into handle
  Data *read(uint32_t n);                      // returns n-th data element todo: return value could be std::span
};

//
template <typename Data> class Channel : public IChannel {
  friend class Handle<Data>;
  uuid id;                              // identifies the channel across devices
  std::vector<Message<Data>> dataRead;  // readable by apps, contains by counter ordered Data
  std::vector<Message<Data>> dataWrite; // broadcasting/syncing
  uint64_t counter;                     // makes sure updates follow a determenistic order
  bool waitingForMaster = true;         // is this channel still waiting for an initial master respond?
public:
  explicit Channel(uuid id) : IChannel(), id(id), counter(0) {}
};

// this is where all channels live
template <typename ConnectionHandle> class ChannelManager {
  std::unordered_map<uuid, std::unique_ptr<IChannel>> channels;
  std::unordered_map<uuid, std::vector<ConnectionHandle>> connections; // stores what channels live on which connection
  void sendRxPacket(ConnectionHandle, RxPacket *out);                  // sends data to another device, forwards RxPacket to network layer
  ConnectionHandle getMasterHandle();                                  // return ConnectionHandle of the master, which updates connections when ConnectionHandle with channels join or leave the network
  QueueHandle_t receivedData;                                          // thread safe queue to buffer incomming data

public:
  ChannelManager(int queueLenght) : receivedData(xQueueCreate(queueLenght, sizeof(RxPacket))) {};
  ~ChannelManager() {};
  void acceptRxPacket(RxPacket *in);                        // gets called by the network layer through an interrupt event when reciving data
  void update();                                            // needs to get ticked in series to all apps using handles
  template <typename Data> Handle<Data> getHandle(uuid id); // retrieving an channel, creating it if not existing yet
};

template <typename ConnectionHandle> class Master : public ChannelManager {
  void updateUuid(ConnectionHandle target, uuid effectedChannel, bool add);

public:
};

template <typename ConnectionHandle> template <typename Data> Handle<Data> ChannelManager<ConnectionHandle>::getHandle(uuid id) {
  auto it = channels.find(id);

  if (it == channels.end()) {
    auto [newIt, _] = channels.emplace(id, std::make_unique<Channel<Data>>(id));

    it = newIt;
  }

  auto *channel = static_cast<Channel<Data> *>(it->second.get());

  return Handle<Data>(channel);
}
template <typename ConnectionHandle> void ChannelManager<ConnectionHandle>::update() {
  // do for each channel n
  // if channels[n].waitingForMaster {
  // send message to Master containing sender ConnectionHandle and channel uuid
  // Master will send all ConnectionHandles that also have this channels uuid back
  // } else {
  // clear channels[n]..dataRead
  // read incomming data from buffer into channels[n].dataRead
  // send channels[n].dataWrite()
  // write channels[n].dataWrite into channels[n].dataRead
  // sort each channels[n].dataRead from lowest counter to highest and set channels[n].counter to highest found
  // clear channels[n].dataWrite
  // }
}
template <typename ConnectionHandle> void ChannelManager<ConnectionHandle>::acceptRxPacket(RxPacket *in) {
  if (xQueueSend(this->receivedData, &RxPacket, 0) != pdPASS) {
  }
}

template <typename Data> void Handle<Data>::write(const Data &data, uuid senderId) {
  ptr->dataWrite.push_back({{.senderId = senderId, .channelId = ptr->id, .counter = ptr->counter}, data});
} // todo: not sure where to increase counter, I suspect I shouldnt change .counter here.