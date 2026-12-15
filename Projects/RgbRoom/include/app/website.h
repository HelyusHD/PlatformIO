#pragma once
#include <Logger.h>
#include <app/ledController.h>
#include <espNowChannel/espNowChannel.h>
#include <wsChannel/wsChannel.h>

struct __attribute__((packed)) ButtonData {
  uint8_t buttonId;
};

class Website {
private:
  // creating different channels to send data over. Each one has its own data structure and is identified by a unique ID.
  // The ID is used to route the data to the correct channel on the receiving end.
  EspNowChannel<Rgb_uint8> *espNowChannel_01;
  WsChannel<ButtonData> *buttonChannel;
  WsChannel<Rgb_uint8> *rgbChannel;
  uint32_t lastPhoneDetectionTime;
  int offlineThreshold = 20000; // time in ms after which the phone is considered offline if not detected

public:
  Website(EspNowChannel<Rgb_uint8> *espNowChannel_01_, WsChannel<ButtonData> *buttonChannel_, WsChannel<Rgb_uint8> *rgbChannel_)
      : espNowChannel_01(espNowChannel_01_), buttonChannel(buttonChannel_), rgbChannel(rgbChannel_) {}
  ~Website() {}
  void update();

  void phoneDetection(bool phonePresent, uint32_t time) {
    if (phonePresent or (time - lastPhoneDetectionTime < offlineThreshold)) {
      Logger::verbose("Phone is present");
    } else {
      Logger::verbose("Phone is not present");
      Rgb_uint8 rgbData{.r = 0, .g = 0, .b = 0};
      espNowChannel_01->sendData(MAC_WHITE_CABLE, (uint8_t *)&rgbData, sizeof(rgbData));
      rgbChannel->sendBinaryToAllWsClients((uint8_t *)&rgbData, sizeof(rgbData), 1); // echo the received RGB data back to all clients
    }
    if (phonePresent and (time - lastPhoneDetectionTime > offlineThreshold)){
      Logger::verbose("Phone back online, last detection was " + String(time - lastPhoneDetectionTime) + "ms ago");
      auto lastData = rgbChannel->lastData;
      rgbChannel->sendBinaryToAllWsClients((uint8_t *)&lastData, sizeof(lastData), 1); // send the last sent RGB data to all clients to update their state according to the current light color when the phone comes back online
      espNowChannel_01->sendData(MAC_WHITE_CABLE, (uint8_t *)&lastData, sizeof(lastData)); // send the last sent RGB data to the espNow channel to update the light color according to the current state when the phone comes back online
    }
    if (phonePresent) {
      lastPhoneDetectionTime = time;
    }
  }
};