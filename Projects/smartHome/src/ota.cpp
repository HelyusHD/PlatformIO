#include "ota.hpp"
#include <networkConfig.hpp>
#include <server_cert.h>

#define WIFI_SSID HOME_WIFI_SSID
#define WIFI_PASS HOME_WIFI_PASS


#define FW_VERSION "2.0"


static EventGroupHandle_t wifi_events;


void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data) {
  if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
    esp_wifi_connect();
  } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
    xEventGroupClearBits(wifi_events, BIT0);
    esp_wifi_connect();
  } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
    xEventGroupSetBits(wifi_events, BIT0);
  }
}

void wifi_init(void) {
  wifi_events = xEventGroupCreate();

  ESP_ERROR_CHECK(esp_netif_init());
  ESP_ERROR_CHECK(esp_event_loop_create_default());

  esp_netif_create_default_wifi_sta();

  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_wifi_init(&cfg));

  ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL));

  ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL));

  wifi_config_t wifi_config = {};

  strncpy(reinterpret_cast<char *>(wifi_config.sta.ssid), WIFI_SSID, sizeof(wifi_config.sta.ssid) - 1);

  strncpy(reinterpret_cast<char *>(wifi_config.sta.password), WIFI_PASS, sizeof(wifi_config.sta.password) - 1);

  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));

  ESP_ERROR_CHECK(esp_wifi_start());

  xEventGroupWaitBits(wifi_events, BIT0, pdFALSE, pdTRUE, portMAX_DELAY);

  ESP_LOGI(TAG, "WiFi connected");
}

void perform_ota(void) {
  esp_http_client_config_t http_config = {};

  http_config.url = OTA_URL;
  http_config.cert_pem = server_cert_pem;
  http_config.timeout_ms = 10000;
  http_config.keep_alive_enable = true;

  esp_https_ota_config_t ota_config = {};

  ota_config.http_config = &http_config;

  ESP_LOGI(TAG, "Starting OTA update");

  esp_err_t result = esp_https_ota(&ota_config);

  if (result == ESP_OK) {
    ESP_LOGI(TAG, "OTA successful. Restarting...");
    esp_restart();
  } else {
    ESP_LOGE(TAG, "OTA failed: %s", esp_err_to_name(result));
  }
}