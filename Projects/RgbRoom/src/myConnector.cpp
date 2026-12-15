#include <espNowChannel/I_espNowChannel.h>
#include <myConnector.h>

#include "mdns.h"
#include <SPIFFS.h>
#include <wsChannel/I_websocketChannel.h>
#include <wsChannel/websocketDataStructure.h>
#include <ESP32Ping.h>
#include <esp_http_client.h>

MyConnector MyConnector::global;

// stores recived data in a queue
void onReceive(const uint8_t *mac, const uint8_t *incomingData, int len) {
  if (!mac || !incomingData || len <= 0)
    return;

  EspNowHeader header;
  memcpy(&header, incomingData, sizeof(EspNowHeader));

  if (header.channelId == 255) {
    Logger::verbose("received wifi channel ping from " + macToString(*(MacAddress *)(mac)));
    PingPacket pkt{};
    memcpy(&pkt, incomingData + sizeof(EspNowHeader), sizeof(PingPacket));

    if (pkt.type == 2) {
      Logger::verbose("Received pong response from " + macToString(*(MacAddress *)(mac)) + " - ignoring because this is a ping channel");
      MyConnector::instance().pongReceived = true;
      return;
    } else {
      pkt.type = 2; // pong response
      esp_err_t err = MyConnector::instance().sendEspNowPackage(*(MacAddress *)(mac), EspNowHeader{.channelId = 255}, (uint8_t *)&pkt, sizeof(pkt));
      if (err != ESP_OK) {
        Logger::error("Failed to send ESP-NOW pong response: " + String(err));
      } else {
        Logger::verbose("Sent ESP-NOW pong response to " + macToString(*(MacAddress *)(mac)));
      }
    }
    return;
  }

  auto it = MyConnector::instance().channels.find(header.channelId);
  if (it == MyConnector::instance().channels.end()) {
    Logger::fatal("couldnt find esp now channel with id: " + String(header.channelId));
    return;
  }

  it->second->acceptPayload(incomingData + sizeof(EspNowHeader), len - sizeof(EspNowHeader));
}

// just for debugging
void onSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
  Logger::verbose("ESP-NOW to " + macToString(*(MacAddress *)(mac_addr)) + " status: " + String(status == ESP_NOW_SEND_SUCCESS ? "Success" : "Fail"));
}

static esp_err_t fileHandler(httpd_req_t *req) {
  char path[128];

  if (strcmp(req->uri, "/") == 0) {
    strcpy(path, "/webside/index.html");
  } else {
    snprintf(path, sizeof(path), "/webside%s", req->uri);
  }

  File file = SPIFFS.open(path, "r");
  if (!file || file.isDirectory()) {
    httpd_resp_send_404(req);
    return ESP_FAIL;
  }

  if (strstr(path, ".html")) {
    httpd_resp_set_type(req, "text/html");
  } else if (strstr(path, ".css")) {
    httpd_resp_set_type(req, "text/css");
  } else if (strstr(path, ".js")) {
    httpd_resp_set_type(req, "application/javascript");
  } else {
    httpd_resp_set_type(req, "text/plain");
  }

  char buffer[1024];
  size_t n;
  while ((n = file.readBytes(buffer, sizeof(buffer))) > 0) {
    if (httpd_resp_send_chunk(req, buffer, n) != ESP_OK) {
      file.close();
      httpd_resp_sendstr_chunk(req, NULL);
      return ESP_FAIL;
    }
  }

  file.close();
  httpd_resp_send_chunk(req, NULL, 0);
  return ESP_OK;
}

static esp_err_t websocketHandler(httpd_req_t *req) {

  MyConnector *connector = static_cast<MyConnector *>(req->user_ctx);
  if (connector == nullptr) {
    Logger::fatal("WebSocket handler has no MyConnector context");
    return ESP_FAIL;
  }

  // For the initial HTTP -> WebSocket upgrade request, there may be no payload
  // yet.
  if (req->method == HTTP_GET) {
    Logger::notice("WebSocket client connected");
    return ESP_OK;
  }

  httpd_ws_frame_t frame = {};
  frame.type = HTTPD_WS_TYPE_TEXT;

  // First call: get frame metadata and payload length
  esp_err_t result = httpd_ws_recv_frame(req, &frame, 0);
  if (result != ESP_OK) {
    Logger::fatal("Failed to get WebSocket frame metadata");
    return result;
  }

  if (frame.len > 0) {
    std::vector<uint8_t> buffer(frame.len + 1, 0);
    frame.payload = buffer.data();

    // Second call: actually read the payload
    result = httpd_ws_recv_frame(req, &frame, frame.len);
    if (result != ESP_OK) {
      Logger::fatal("Failed to read WebSocket frame payload");
      return result;
    }

    buffer[frame.len] = '\0';
    int sockfd = httpd_req_to_sockfd(req);

    switch (frame.type) {
    case HTTPD_WS_TYPE_TEXT: {
      const char *msg = reinterpret_cast<const char *>(frame.payload);
      Logger::notice(String("WebSocket text received: ") + msg);

      // Optional echo response
      httpd_ws_frame_t response = {};
      response.type = HTTPD_WS_TYPE_TEXT;
      response.payload = frame.payload;
      response.len = frame.len;

      result = httpd_ws_send_frame(req, &response);
      if (result != ESP_OK) {
        Logger::fatal("Failed to send WebSocket response");
        return result;
      }
      break;
    }
    case HTTPD_WS_TYPE_BINARY:
      Logger::verbose("WebSocket binary frame received");
      connector->forwardHttpToWsConnections(frame.payload, frame.len, sockfd);
      break;

    case HTTPD_WS_TYPE_CLOSE:
      Logger::notice("WebSocket client disconnected");
      break;

    case HTTPD_WS_TYPE_PING:
      Logger::notice("WebSocket ping received");
      break;

    case HTTPD_WS_TYPE_PONG:
      Logger::notice("WebSocket pong received");
      break;

    default:
      Logger::fatal("Unknown WebSocket frame type received");
      break;
    }
  }

  return ESP_OK;
}

void MyConnector::forwardHttpToWsConnections(uint8_t *payload, size_t len, int sockfd) {
  if (len < sizeof(WsHeader)) {
    return;
  }

  WsHeader header{};
  memcpy(&header, payload, sizeof(header));

  size_t payloadLen = len - sizeof(WsHeader); // lenght of data after header
  // channelId 0 is reserved for webpage registration, it will contain a list of channel ids that the webpage wants to receive data from
  if (header.channelId == 0) {
    uint8_t *data = payload + sizeof(WsHeader);
    for (size_t i = 0; i < payloadLen; i++) {
      uint8_t webpageChannelId = data[i];
      auto it = wsConnections.find(webpageChannelId);
      if (it != wsConnections.end()) {
        it->second->addWsClient(sockfd);
        Logger::notice("registered webpage for channel ID: " + String(webpageChannelId));
      } else {
        Logger::error("trying to connect webpage to unknown channel ID: " + String(webpageChannelId));
        Logger::error("consider adding a channel with this ID to connector or check if the webpage is sending the correct ID");
      }
    }
  }

  auto it = wsConnections.find(header.channelId);
  if (it != wsConnections.end()) {
    Logger::verbose("forwarding websocket message to channel with ID: " + String(header.channelId));
    it->second->acceptPayload(payload + sizeof(WsHeader), payloadLen);
  }
}

struct AsyncWsSendCtx {
  uint8_t *data;
  size_t len;
};

static void ws_send_done(esp_err_t err, int socket, void *arg) {
  AsyncWsSendCtx *ctx = static_cast<AsyncWsSendCtx *>(arg);
  if (ctx) {
    free(ctx->data);
    delete ctx;
  }
}

esp_err_t MyConnector::sendBinaryWsToClient(int sockfd, const uint8_t *payload, size_t len) {

  if (webServer == nullptr) {
    Logger::fatal("trying to send a ws message without having a webserver");
    return ESP_FAIL;
  }

  if (payload == nullptr || len == 0) {
    return ESP_ERR_INVALID_ARG;
  }

  if (httpd_ws_get_fd_info(webServer, sockfd) != HTTPD_WS_CLIENT_WEBSOCKET) {
    Logger::notice("sockfd is not an active websocket client: " + String(sockfd));
    return ESP_FAIL;
  }

  AsyncWsSendCtx *ctx = new AsyncWsSendCtx();
  if (!ctx) {
    return ESP_ERR_NO_MEM;
  }

  ctx->data = static_cast<uint8_t *>(malloc(len));
  if (!ctx->data) {
    delete ctx;
    return ESP_ERR_NO_MEM;
  }

  memcpy(ctx->data, payload, len);
  ctx->len = len;

  httpd_ws_frame_t frame = {};
  frame.type = HTTPD_WS_TYPE_BINARY;
  frame.payload = ctx->data;
  frame.len = ctx->len;

  Logger::verbose("sending ws message to sockfd: " + String(sockfd));
  esp_err_t err = httpd_ws_send_data_async(webServer, sockfd, &frame, ws_send_done, ctx);

  if (err != ESP_OK) {
    free(ctx->data);
    delete ctx;
  }

  return err;
}

void MyConnector::addWsConnection(IWsChannel *connection) {
  connection->setServer(this);
  wsConnections[connection->id] = connection;
}

int MyConnector::begin() {
  esp_err_t err;

  err = esp_netif_init();
  if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
    Logger::fatal("esp_netif_init failed");
    return 1;
  }

  err = esp_event_loop_create_default();
  if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
    Logger::fatal("esp_event_loop_create_default failed");
    return 1;
  }

  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  err = esp_wifi_init(&cfg);
  if (err != ESP_OK) {
    Logger::fatal("esp_wifi_init failed");
    return 1;
  }

  Logger::notice("WiFi core initialized");
  return 0;
}

int MyConnector::addClient(MacAddress mac, int channel) {

  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, mac.data(), 6);
  peerInfo.channel = channel;
  peerInfo.encrypt = false;
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Logger::fatal("Failed to add peer");
    return 1;
  }
  Logger::verbose("added client: " + macToString(mac));
  return 0;
}

void MyConnector::addEspNowChannel(IEspNowChannel *channel) {
  channel->setServer(this);
  channels[channel->id] = channel;
}

int MyConnector::startAccessPoint(const char *ssid, const char *password, uint8_t channel, uint8_t maxConnections) {
  esp_netif_create_default_wifi_ap();

  wifi_config_t apConfig = {};
  strncpy(reinterpret_cast<char *>(apConfig.ap.ssid), ssid, sizeof(apConfig.ap.ssid) - 1);
  apConfig.ap.ssid_len = strlen(ssid);

  strncpy(reinterpret_cast<char *>(apConfig.ap.password), password, sizeof(apConfig.ap.password) - 1);

  apConfig.ap.channel = channel;
  apConfig.ap.max_connection = maxConnections;
  apConfig.ap.authmode = (strlen(password) == 0) ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;

  esp_err_t err = esp_wifi_set_mode(WIFI_MODE_APSTA);
  if (err != ESP_OK) {
    Logger::fatal("Failed to set APSTA mode");
    return 1;
  }

  err = esp_wifi_set_config(WIFI_IF_AP, &apConfig);
  if (err != ESP_OK) {
    Logger::fatal("Failed to configure AP");
    return 1;
  }

  err = esp_wifi_start();
  if (err != ESP_OK && err != ESP_ERR_WIFI_CONN) {
    Logger::fatal("Failed to start AP");
    return 1;
  }

  delay(100);
  MacAddress apMac{};
  esp_read_mac(apMac.data(), ESP_MAC_WIFI_SOFTAP);

  Logger::notice("AP started");
  Logger::notice("SSID: " + String(ssid));
  Logger::notice("AP MAC: " + macToString(apMac));

  return 0;
}

int MyConnector::connectToNetwork(const char *ssid, const char *password) {
  // esp_netif_create_default_wifi_sta();

  wifi_config_t staConfig = {};
  strncpy(reinterpret_cast<char *>(staConfig.sta.ssid), ssid, sizeof(staConfig.sta.ssid) - 1);
  strncpy(reinterpret_cast<char *>(staConfig.sta.password), password, sizeof(staConfig.sta.password) - 1);

  staConfig.sta.threshold.authmode = (strlen(password) == 0) ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;

  staConfig.sta.pmf_cfg.capable = true;
  staConfig.sta.pmf_cfg.required = false;

  esp_err_t err = esp_wifi_set_mode(WIFI_MODE_STA);
  if (err != ESP_OK) {
    Logger::fatal("Failed to set STA mode");
    return 1;
  }

  err = esp_wifi_set_config(WIFI_IF_STA, &staConfig);
  if (err != ESP_OK) {
    Logger::fatal("Failed to configure STA");
    return 1;
  }

  err = esp_wifi_start();
  if (err != ESP_OK && err != ESP_ERR_WIFI_CONN) {
    Logger::fatal("Failed to start WiFi");
    return 1;
  }

  err = esp_wifi_connect();
  if (err != ESP_OK) {
    Logger::fatal("Failed to start WiFi connection");
    return 1;
  }

  Logger::notice("Connecting to network: " + String(ssid));

  wifi_ap_record_t apInfo;
  const int maxRetries = 30; // ~15 seconds (30 * 500ms)
  int retry = 0;

  while (retry < maxRetries) {
    if (esp_wifi_sta_get_ap_info(&apInfo) == ESP_OK) {
      Logger::notice("Connected to AP");
      Logger::notice("RSSI: " + String(apInfo.rssi));
      Logger::notice("Channel: " + String(apInfo.primary));
      return 0;
    }

    delay(500);
    retry++;
    Logger::verbose("Waiting for connection...");
    Logger::verbose("Retry " + String(retry) + "/" + String(maxRetries));
  }

  Logger::fatal("WiFi connection timeout");
  return 1;
}

void MyConnector::startMDNS(const char *hostname) {
  esp_err_t err = mdns_init();
  if (err != ESP_OK) {
    Logger::fatal("mDNS init failed");
    return;
  }

  err = mdns_hostname_set(hostname);
  if (err != ESP_OK) {
    Logger::fatal("mDNS hostname set failed");
    return;
  }

  err = mdns_instance_name_set("ESP32 Device");
  if (err != ESP_OK) {
    Logger::fatal("mDNS instance name set failed");
    return;
  }

  // Optional: advertise HTTP service
  mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0);

  Logger::notice("mDNS started: http://" + String(hostname) + ".local");
}

int MyConnector::startWebServer() {
  if (!SPIFFS.begin(true)) {
    Logger::fatal("SPIFFS mount failed");
    return 1;
  }

  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.uri_match_fn = httpd_uri_match_wildcard;

  if (httpd_start(&webServer, &config) != ESP_OK) {
    Logger::fatal("HTTP connector start failed");
    return 1;
  }

  httpd_uri_t websocketRouting = {}; // a rule for connector routing
  websocketRouting.uri = "/ws";
  websocketRouting.method = HTTP_GET;
  websocketRouting.handler = websocketHandler;
  websocketRouting.user_ctx = this; // handing the MyConnector instance to the handler function
  websocketRouting.is_websocket = true;

  if (httpd_register_uri_handler(webServer, &websocketRouting) != ESP_OK) {
    Logger::fatal("URI handler registration for websockets failed");
    return 1;
  }
  httpd_uri_t defaultFiles = {}; // a rule for connector routing
  defaultFiles.uri = "/*";
  defaultFiles.method = HTTP_GET;
  defaultFiles.handler = fileHandler;
  defaultFiles.user_ctx = NULL;

  if (httpd_register_uri_handler(webServer, &defaultFiles) != ESP_OK) {
    Logger::fatal("URI handler registration for default files failed");
    return 1;
  }
  Logger::notice("Webserver started");
  Logger::notice("Open http://192.168.4.1");
  return 0;
}

int MyConnector::beginEspNow() {
  esp_err_t err;

  esp_netif_create_default_wifi_sta();

  err = esp_wifi_set_mode(WIFI_MODE_STA);
  if (err != ESP_OK) {
    Logger::fatal("Failed to set STA mode");
    return 1;
  }

  err = esp_wifi_start();
  if (err != ESP_OK && err != ESP_ERR_WIFI_CONN) {
    Logger::fatal("Failed to start WiFi for ESP-NOW");
    return 1;
  }

  err = esp_wifi_set_ps(WIFI_PS_NONE);
  if (err != ESP_OK) {
    Logger::fatal("Failed to disable WiFi power save");
    return 1;
  }

  // err = esp_wifi_set_channel(0, WIFI_SECOND_CHAN_NONE);
  // if (err != ESP_OK) {
  //   Logger::fatal("Failed to set WiFi channel");
  //   return 1;
  // }

  uint8_t primary;
  wifi_second_chan_t secondary;
  esp_wifi_get_channel(&primary, &secondary);
  Logger::notice("WiFi channel: " + String(primary));

  delay(100);

  esp_read_mac(macAddress.data(), ESP_MAC_WIFI_STA);
  Logger::notice("STA MAC: " + macToString(macAddress));

  rxQueue = xQueueCreate(10, sizeof(EspNowStreamEvent));
  if (rxQueue == nullptr) {
    Logger::fatal("Failed to create rxQueue");
    return 1;
  }

  err = esp_now_init();
  if (err != ESP_OK) {
    Logger::fatal("ESP-NOW init failed: " + String(err));
    return 1;
  }

  uint32_t version;
  esp_now_get_version(&version);
  Logger::verbose("ESP-NOW version: " + String(version));

  esp_now_register_send_cb(onSent);
  esp_now_register_recv_cb(onReceive);

  Logger::notice("ESP-NOW initialized");
  return 0;
}

int MyConnector::beginEspNowCore() {
  esp_err_t err;

  err = esp_wifi_set_mode(WIFI_MODE_STA);
  if (err != ESP_OK)
    return 1;

  err = esp_wifi_start();
  if (err != ESP_OK)
    return 1;

  err = esp_wifi_set_ps(WIFI_PS_NONE);
  if (err != ESP_OK)
    return 1;

  err = esp_now_init();
  if (err != ESP_OK) {
    Logger::fatal("ESP-NOW init failed: " + String(err));
    return 1;
  }

  esp_now_register_send_cb(onSent);
  esp_now_register_recv_cb(onReceive);

  return 0;
}

int MyConnector::findServerWifiChannel(MacAddress mac) {
  for (uint8_t ch = 1; ch <= 13; ch++) {

    esp_err_t err = esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
    if (err != ESP_OK) {
      Logger::error("esp_wifi_set_channel failed: " + String(err));
      continue;
    }
    PingPacket pkt;
    pkt.type = 1;
    esp_err_t error;
    error = sendEspNowPackage(mac, EspNowHeader{.channelId = 255}, (uint8_t *)&pkt, sizeof(pkt));
    if (error != ESP_OK) {
      Logger::error("Failed to send ESP-NOW ping on channel " + String(ch) + ": " + String(error));
      continue;
    }
    delay(100);
    if (pongReceived) {
      Logger::notice("Found master " + macToString(mac) + " on channel: " + String(ch));
      pongReceived = false;
      return 0;
    }
  }
  return 1;
}

bool MyConnector::pingTarget(const char* ip) {
    return Ping.ping(ip, 1);
}

esp_err_t MyConnector::sendEspNowPackage(MacAddress mac, EspNowHeader header, uint8_t *data, size_t dataLen) {
  if (dataLen > (250 - sizeof(EspNowHeader))) {
    Logger::error("Data length exceeds maximum ESP-NOW payload size. len: " + String(dataLen));
    return ESP_ERR_INVALID_SIZE;
  }
  uint8_t packet[sizeof(EspNowHeader) + 250] = {};
  memcpy(packet, &header, sizeof(EspNowHeader));
  memcpy(packet + sizeof(EspNowHeader), data, dataLen);

  return esp_now_send(mac.data(), reinterpret_cast<const uint8_t *>(&packet), sizeof(EspNowHeader) + dataLen);
}

void MyConnector::sendHttpGetRequest(const char* url) {
  esp_http_client_config_t config = {};
  config.url = url;
  config.method = HTTP_METHOD_GET;
  config.timeout_ms = 3000;   // wichtig: verhindert Hängen
  config.buffer_size = 512;   // optional

  esp_http_client_handle_t client = esp_http_client_init(&config);
  if (!client) {
    Logger::error("Failed to create HTTP client");
    return;
  }

  esp_err_t err = esp_http_client_perform(client);
  if (err != ESP_OK) {
    Logger::error("HTTP request failed: " + String(esp_err_to_name(err)));
    esp_http_client_cleanup(client);
    return;
  }

  int status_code = esp_http_client_get_status_code(client);
  int content_length = esp_http_client_get_content_length(client);

  Logger::verbose("Status: " + String(status_code));
  Logger::verbose("Length: " + String(content_length));

  // --- Response lesen (optional aber empfohlen) ---
  char buffer[256];
  int read_len = esp_http_client_read_response(client, buffer, sizeof(buffer) - 1);

  if (read_len > 0) {
    buffer[read_len] = '\0';
    Logger::verbose("Response: " + String(buffer));
  }

  esp_http_client_cleanup(client);
}