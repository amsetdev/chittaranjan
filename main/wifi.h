/**
 * @file wifi.h
 * @brief WiFi management interface for STA/AP provisioning and credential storage.
 */

#ifndef __WIFI_H__
#define __WIFI_H__

#include <stdbool.h>
#include "esp_err.h"
#include "freertos/event_groups.h"

/** @brief Event bit set when WiFi STA connects and receives an IP. */
#define WIFI_CONNECTED_BIT BIT0
/** @brief Event bit set when WiFi STA connection fails after retries. */
#define WIFI_FAIL_BIT BIT1

#ifdef __cplusplus
extern "C" {
#endif

/** @brief FreeRTOS event group used to signal WiFi connection status. */
extern EventGroupHandle_t s_wifi_event_group;

/**
 * @brief Initialize the WiFi subsystem.
 *
 * If saved credentials exist in NVS, starts in STA mode and connects.
 * Otherwise, starts an open AP ("ESP32_Setup") with a captive portal
 * HTTP server for WiFi provisioning.
 */
void wifi_init(void);

/**
 * @brief Load WiFi credentials (SSID and password) from NVS.
 *
 * @param[out] ssid         Buffer to receive the SSID string.
 * @param[in]  ssid_len     Size of the SSID buffer.
 * @param[out] password     Buffer to receive the password string.
 * @param[in]  password_len Size of the password buffer.
 * @return ESP_OK on success, or an NVS error code on failure.
 */
esp_err_t load_wifi_credentials(char *ssid, size_t ssid_len, char *password, size_t password_len);

/**
 * @brief Check whether WiFi credentials are stored in NVS.
 * @return true if an SSID is found, false otherwise.
 */
bool has_wifi_credentials(void);

/**
 * @brief Store WiFi credentials into NVS manually.
 *
 * @param[in] ssid     Null-terminated SSID string.
 * @param[in] password Null-terminated password string.
 * @return ESP_OK on success, or an NVS error code on failure.
 */
esp_err_t set_wifi_credentials_manually(const char* ssid, const char* password);

/**
 * @brief Erase stored WiFi credentials from NVS.
 * @return ESP_OK on success, or an NVS error code on failure.
 */
esp_err_t clear_wifi_credentials(void);

/**
 * @brief Start the mDNS service advertising "esp32-device.local".
 *
 * Registers an HTTP service on port 80. Safe to call multiple times;
 * subsequent calls are ignored if already initialized.
 */
void start_mdns_service(void);

/**
 * @brief Check whether the WiFi STA is currently connected.
 * @return true if connected, false otherwise.
 */
bool is_wifi_connected(void);

#ifdef __cplusplus
}
#endif

#endif /* __WIFI_H__ */