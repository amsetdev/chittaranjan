#ifndef WIFI_H
#define WIFI_H

#include <stdbool.h>
#include "esp_err.h"
#include "freertos/event_groups.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Event group bits */
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

/* Exported event group handle (defined in wifi.c) */
extern EventGroupHandle_t s_wifi_event_group;

/* Core init */
void wifi_init(void);

/* STA / AP modes */
void wifi_init_sta(char ssid[], char password[]);
void wifi_init_sta_poweroff(char ssid[], char password[]);
void wifi_init_softap(void);

/* NVS credential helpers */
esp_err_t load_wifi_credentials(char *ssid, size_t ssid_len,
                                 char *password, size_t password_len);
esp_err_t set_wifi_credentials_manually(const char *ssid, const char *password);
esp_err_t clear_wifi_credentials(void);
bool      has_wifi_credentials(void);

/* Services */
void start_webserver(void);
void start_mdns_service(void);
void erase_nvs_flash(void);

/* Status */
bool is_wifi_connected(void);

#ifdef __cplusplus
}
#endif

#endif /* WIFI_H */