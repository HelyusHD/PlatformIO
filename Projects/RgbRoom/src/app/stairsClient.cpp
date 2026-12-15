#include "app/stairsClient.h"

void StairsClient::update() {
  auto dataOpt = espNowRgb->getData();
  if (dataOpt.has_value()) {
    lastColor = dataOpt.value();
  }
  topStair.setCollor(lastColor);
  middleTopStair.setCollor(lastColor);
  middleBottomStair.setCollor(lastColor);
  bottomStair.setCollor(lastColor);
}