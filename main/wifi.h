
#ifndef WIFI_H
#define WIFI_H

#include "esp_err.h"  // Include necessary ESP-IDF error handling
#include "freertos/event_groups.h"
#include "esp_event.h"

#ifdef __cplusplus
extern "C" {
#endif

// FreeRTOS event group bits
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT BIT1

// Prototypes for functions in wifi.c
void wifi_init_sta(char ssid[], char password[]);
void wifi_init_sta_poweroff(char ssid[], char password[]);
void wifi_init_softap(void);
void start_webserver(void);
void wifi_init();
//static esp_err_t save_wifi_credentials(const char *ssid, const char *password);
//static esp_err_t load_wifi_credentials(char *ssid, size_t ssid_len, char *password, size_t password_len);

// Event handler prototypes
void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data);
void got_ip_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data);
void erase_nvs_flash();
void start_mdns_service(void);


// Optional: You may also add external declarations for global variables used in the code
extern EventGroupHandle_t s_wifi_event_group;  // The Wi-Fi event group handle

#ifdef __cplusplus
}
#endif

#endif // WIFI_H