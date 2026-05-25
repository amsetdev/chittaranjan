#ifndef __WIFI_H__
#define __WIFI_H__

#include <stdbool.h>
#include "esp_err.h"
#include "freertos/event_groups.h"

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT BIT1
#ifdef __cplusplus
extern "C" {
#endif
extern EventGroupHandle_t s_wifi_event_group;
// Function declarations
void wifi_init(void);
esp_err_t load_wifi_credentials(char *ssid, size_t ssid_len, char *password, size_t password_len);
bool has_wifi_credentials(void);
esp_err_t set_wifi_credentials_manually(const char* ssid, const char* password);
esp_err_t clear_wifi_credentials(void);
void start_mdns_service(void);
bool is_wifi_connected(void);

// REMOVE this line: extern EventGroupHandle_t s_wifi_event_group;
// REMOVE this line: void wifi_init_sta(void);

#ifdef __cplusplus
}
#endif

#endif /* __WIFI_H__ */