#include <ota.hpp>

extern "C" void app_main(void){
    esp_err_t ret = nvs_flash_init();

  if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    ret = nvs_flash_init();
  }

  ESP_ERROR_CHECK(ret);

  ESP_LOGI(TAG, "Firmware version: %s", FW_VERSION);

  wifi_init();

  printf("Enter 'u' to start OTA\n");

  while (1) {
    int c = getchar();

    if (c == 'u') {
      perform_ota();
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
};