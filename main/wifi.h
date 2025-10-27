#ifndef WIFI_H
#define WIFI_H

#include "esp_err.h"
#include "freertos/event_groups.h"
#include "esp_http_server.h"

#ifdef __cplusplus
extern "C" {
#endif

// FreeRTOS event group bits
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT BIT1

// Prototypes for functions in wifi.c
void wifi_init_sta(void);
void wifi_init_softap(void);
void wifi_init(void);
void start_webserver(void);
void erase_nvs_flash(void);
void start_mdns_service(void);

// Credential management functions
esp_err_t save_wifi_credentials(const char *ssid, const char *password);
esp_err_t load_wifi_credentials(char *ssid, size_t ssid_len, char *password, size_t password_len);
bool has_wifi_credentials(void);

// Event handler prototype
void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data);

// HTTP handler prototypes
esp_err_t form_get_handler(httpd_req_t *req);
esp_err_t form_post_handler(httpd_req_t *req);

// External declarations for global variables
extern EventGroupHandle_t s_wifi_event_group;
//tern const char *TAG;
extern unsigned visitor_count;

#ifdef __cplusplus
}
#endif

#endif // WIFI_H