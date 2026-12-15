#include "networkConfig.h"
#include <Logger.h>
#include <app/stairsClient.h>
#include <app/website.h>
#include <encoderTmp.h>
#include <espNowChannel/espNowChannel.h>
#include <myConnector.h>
#include <wsChannel/wsChannel.h>

MyConnector &esp32 = MyConnector::instance();
EspNowChannel<Rgb_uint8> *espNowRgb = nullptr;
#ifdef DEVICE_ROLE_SENDER

WsChannel<ButtonData> *buttonWsCon = nullptr;
WsChannel<Rgb_uint8> *rgbWsCon = nullptr;
Website *website = nullptr;
void setup() {
  Serial.begin(115200);
  delay(100);
  Logger::setLogLevel(Logger::NOTICE);

  esp32.begin();
  esp32.beginEspNow();

  enoderSetup();

  // creating channels for webside and creating website
  espNowRgb = new EspNowChannel<Rgb_uint8>(1,1);
  esp32.addEspNowChannel(espNowRgb);
  buttonWsCon = new WsChannel<ButtonData>(1, 10);
  esp32.addWsConnection(buttonWsCon);
  rgbWsCon = new WsChannelInitialClientUpdate<Rgb_uint8>(2, 1);
  esp32.addWsConnection(rgbWsCon);
  website = new Website(espNowRgb, buttonWsCon, rgbWsCon);

  esp32.addClient(MAC_WHITE_CABLE, 0);
  if (esp32.connectToNetwork(HOME_SSID, HOME_PASSWORD) == 1) {
    return;
  }
  // if (esp32.startAccessPoint(AP_SSID, AP_PASSWORD) == 1) {
  //   return;
  // }
  esp32.startMDNS(DNS_NAME);
  esp32.startWebServer();
}

static uint32_t lastPing = 0;
void loop() {
  encoderLoop();
  buttonLoop();
  website->update();
  // pings phone every x seconds to check if its present in the network and updates the website accordingly to turn off the light if the phone is not present (because then the user is probably not in the room)
  uint32_t now = millis();
  if (now - lastPing >= 5000) {
    lastPing = now;
    website->phoneDetection(esp32.pingTarget(PHONE_IP), now);
  }
}
#endif

#ifdef DEVICE_ROLE_STAIR_CONTROLLER
StairsClient *stairsClient = nullptr;
void setup() {
  Serial.begin(115200);
  delay(100);
  Logger::setLogLevel(Logger::NOTICE);
  esp32.begin();
  esp32.beginEspNow();
  // esp32.beginEspNowCore();
  espNowRgb = new EspNowChannel<Rgb_uint8>(1, 10);
  esp32.addEspNowChannel(espNowRgb);
  esp32.addClient(MAC_BLACK_CABLE, 0);
  while (esp32.findServerWifiChannel(MAC_BLACK_CABLE) != 0) {
    Logger::notice("Trying to find wifi channel of master...");
    delay(1000);
  }
  stairsClient = new StairsClient(espNowRgb);
}
void loop() { stairsClient->update(); }
#endif