#pragma once
#include <myConnector.h>
#include <vector>
#include <wsChannel/websocketDataStructure.h>

// always sends a specific struct as a uint8_t* bite-stream
class IWsChannel {
private:
  MyConnector *connector;
  std::vector<int> wsClients; // list of all connected clients

public:
  int id;
  explicit IWsChannel(int id_) : id(id_) {};
  virtual ~IWsChannel() = default;
  virtual void acceptPayload(uint8_t *payload, size_t len) = 0; // safes payload comming from connector (from a different device)
  void setServer(MyConnector *server_) { connector = server_; }

  void addWsClient(int sockfd) {
    auto it = std::find(wsClients.begin(), wsClients.end(), sockfd);
    if (it == wsClients.end()) {
      Logger::verbose("ws channel: " + String(id) + " adding sockfd: " + String(sockfd));
      onClientConnected(sockfd);
      wsClients.push_back(sockfd);
    } else {
      Logger::verbose("ws channel: " + String(id) + " sockfd: " + String(sockfd) + " already in client list");
    }
  }

  void removeWsClient(int sockfd) { wsClients.erase(std::remove(wsClients.begin(), wsClients.end(), sockfd), wsClients.end()); }

  void sendBinaryToAllWsClients(const uint8_t *payload, size_t len, uint8_t elementId = 0) {
    Logger::verbose("sending message to ws clients of channel with ID: " + String(id));
    if (connector == nullptr) {
      Logger::fatal("EspNowChannel has no connector reference");
      return;
    }

    for (auto it = wsClients.begin(); it != wsClients.end();) {
      int sockfd = *it;
      WsHeader header{(uint8_t)id, elementId};
      uint8_t stream[sizeof(WsHeader) + len];
      memcpy(stream, &header, sizeof(WsHeader));
      memcpy(stream + sizeof(WsHeader), payload, len);
      esp_err_t result = connector->sendBinaryWsToClient(sockfd, stream, sizeof(WsHeader) + len);

      if (result != ESP_OK) {
        Logger::notice("Removing not responding WS client from channel :" + String(id));
        it = wsClients.erase(it);
      } else {
        ++it;
      }
    }
  }

  void sendBinaryWsToClient(int sockfd, const uint8_t *payload, size_t len, uint8_t elementId = 0) {
    Logger::verbose("sending message to ws client " + String(sockfd) + " over channel with ID: " + String(id));
    if (connector == nullptr) {
      Logger::fatal("EspNowChannel has no connector reference");
      return;
    }
    uint8_t stream[sizeof(WsHeader) + len];
    WsHeader header{(uint8_t)id, elementId};
    memcpy(stream, &header, sizeof(WsHeader));
    memcpy(stream + sizeof(WsHeader), payload, len);
    esp_err_t result = connector->sendBinaryWsToClient(sockfd, stream, sizeof(WsHeader) + len);
    if (result != ESP_OK) {
      Logger::notice("Removing not responding WS client from channel :" + String(id));
    }
  }

  // may be overwritten by a derived class to handle client connection events
  virtual void onClientConnected(int sockfd) {}
};