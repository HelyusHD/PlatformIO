// defines how my esp-now payload looks like
#pragma once
#include <Arduino.h>
#include <array>

using MacAddress = std::array<uint8_t, 6>;
String macToString(const MacAddress &mac);

// used for recived data
// gets safed in a rxQueue so we can deal with it outside of the recieve function
struct EspNowStreamEvent {
  MacAddress mac;    // MAC of device that send this
  uint8_t data[250]; // the data stream
  int dataLen;       // lenght of uint8_t of data
};

// data header telling my code what to do with the data
struct __attribute__((packed)) EspNowHeader {
  int channelId; // 255 for ping the wifi channel, other numbers for channels that do specific things with the data, e.g. controlling the stairs light
};

struct PingPacket {
  uint8_t type;   // 1 = ping, 2 = pong
};
