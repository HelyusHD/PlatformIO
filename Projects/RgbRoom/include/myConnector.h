#pragma once
#include "esp_http_server.h"
#include <Logger.h>
#include <espNowChannel/espNowDataStructure.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <memory>
#include <networkConfig.h>
#include <unordered_map>

class IEspNowChannel;
class IWsChannel;

// communication layer
class MyConnector {
private:
  static MyConnector global; // only existing instance of MyConnector
  MyConnector() {};
  httpd_handle_t webServer = nullptr; // the web connector instance (a pointer to it)

public:
  // properties
  QueueHandle_t rxQueue;   // the interrupt when reciving a ESP-NOW messages stores data here
  MacAddress macAddress{}; // the mac of this device
  bool pongReceived = false; // used for finding the wifi channel of a client

  ~MyConnector() {};
  static MyConnector &instance() { return global; }; // method to see private only existing global instance of MyConnector

  // network setup
  int begin();                                                                                                   // starts wifi
  int startAccessPoint(const char *ssid, const char *password, uint8_t channel = 1, uint8_t maxConnections = 4); // hosts own network
  int connectToNetwork(const char *ssid, const char *password); // connects to existing network
  void startMDNS(const char* hostname);
  int startWebServer();

  // ESP NOW
  int beginEspNow();                                                // starts esp-now
  int addClient(MacAddress, int channel);                           // adding peer for a reciving client and allow communication
  std::unordered_map<int,IEspNowChannel*> channels; // needed for package forwarding to channels
  void addEspNowChannel(IEspNowChannel* channel);
  esp_err_t sendEspNowPackage(MacAddress mac, EspNowHeader header, uint8_t *data, size_t dataLen);

  // websockets
  std::unordered_map<int, IWsChannel*> wsConnections;
  void addWsConnection(IWsChannel* channel);
  void forwardHttpToWsConnections(uint8_t *message, size_t len, int sockfd);
  esp_err_t sendBinaryWsToClient(int sockfd, const uint8_t *payload, size_t len); // sends a binary websocket message to a client
  int findServerWifiChannel(MacAddress mac);
  int beginEspNowCore();

  // other
  bool pingTarget(const char* ip);
  void sendHttpGetRequest(const char* url);
};
