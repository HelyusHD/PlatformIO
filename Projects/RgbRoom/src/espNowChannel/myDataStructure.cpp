#include <espNowChannel/espNowDataStructure.h>

String macToString(const MacAddress &mac) {
  char buf[18]; // "AA:BB:CC:DD:EE:FF" + null
  snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

  return String(buf);
}