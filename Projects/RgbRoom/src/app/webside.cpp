#include <app/website.h>
#include <networkConfig.h>
#include <myConnector.h>

void Website::update() {
  // reading websocket test
  while (true) {
    auto wsDataOpt = buttonChannel->getData();
    if (!wsDataOpt) {
      break; // no more data
    }
    auto wsData = wsDataOpt.value();
    // sending websocket test
    int elementId = wsData.buttonId; // Assuming the element ID is stored in the first integer of the received data
    buttonChannel->sendBinaryToAllWsClients((uint8_t *)&wsData, sizeof(wsData), elementId);

    // example RGB data to send via ESP-NOW when a button is pressed
    // the element Id defines the action behind an web UI interaction
    Rgb_uint8 rgbData{.r = 255, .g = 0, .b = 0}; // default RGB data
    bool isColorButton = true;
    switch (elementId) {
    case 1:
      rgbData = {.r = 255, .g = 0, .b = 0}; // Red
      break;
    case 2:
      rgbData = {.r = 0, .g = 255, .b = 0}; // Green
      break;
    case 3:
      rgbData = {.r = 0, .g = 0, .b = 255}; // Blue
      break;
    case 7:
      rgbData = {.r = 0, .g = 0, .b = 1}; // Night (dim blue)
      break;
    case 4:
      rgbData = {.r = 0, .g = 0, .b = 0}; // Off
      break;
    case 5:
      isColorButton = false;
      MyConnector::instance().sendHttpGetRequest("http://tasmotaTestLinks/cm?cmnd=Power%20Toggle");
      // "http://tasmotaTestLinks.local/cm?cmnd=Power%20Toggle"
      break;
      case 6:
      isColorButton = false;
      MyConnector::instance().sendHttpGetRequest("http://tasmotaTestRechts/cm?cmnd=Power%20Toggle");
      break;
    default:
      isColorButton = false;
      break;
    }

    if (isColorButton) {
      rgbChannel->lastData = rgbData; // store the last sent RGB data
      rgbChannel->sendBinaryToAllWsClients((uint8_t *)&rgbData, sizeof(rgbData), 1); // echo the received RGB data to the color-selector
      espNowChannel_01->sendData(MAC_WHITE_CABLE, (uint8_t *)&rgbData, sizeof(rgbData));
    }
  }

  while (true) {
    auto wsDataOpt = rgbChannel->getData();
    if (!wsDataOpt) {
      break; // no more data
    }
    auto wsData = wsDataOpt.value();
    espNowChannel_01->sendData(MAC_WHITE_CABLE, (uint8_t *)&wsData, sizeof(wsData));
    rgbChannel->sendBinaryToAllWsClients((uint8_t *)&wsData, sizeof(wsData), 1); // echo the received RGB data back to all clients
  }
}