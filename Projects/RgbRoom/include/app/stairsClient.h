#pragma once
#include <espNowChannel/espNowChannel.h>
#include <app/ledController.h>
#include <communication/espNow_channel.h>



class StairsClient {
private:
espNow_channel<Rgb_uint8> *espNowRgb;
LedController<19, 72> topStair;
LedController<18, 72> middleTopStair;
LedController<5, 72> middleBottomStair;
LedController<17, 72> bottomStair;
Rgb_uint8 lastColor = {0,0,0};
public:
  StairsClient(espNow_channel<Rgb_uint8>* espNowChannel) : espNowRgb(espNowChannel) {};
  ~StairsClient(){};
  void update();
};