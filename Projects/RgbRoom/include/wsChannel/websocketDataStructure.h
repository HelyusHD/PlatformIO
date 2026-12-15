#pragma once
#include <Arduino.h>

struct __attribute__((packed)) WsHeader {
  uint8_t channelId; // defines the channel this goes to. 0 is a connection event
   // defines the element this goes to.
  uint8_t elementId; // if 0 then it goes to all elements of the channel
};