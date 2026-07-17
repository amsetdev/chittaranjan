/**
 * @file app_main.c
 * @brief Application entry point for the Chittaranjan Modbus Slave Gateway.
 *
 * Initializes NVS, WiFi, the Modbus slave task, and dumps initial tank
 * register state for debugging.
 */

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "esp_system.h"
#include "esp_partition.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_sec_provider.h"


#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "esp_tls.h"
//#include "esp_ota_ops.h"
#include <sys/param.h>

#include "mqtt.h"
#include "wifi.h"
#include "slave.h"

static const char *TAG = "main";

/**
 * @brief Application entry point.
 *
 * Performs the following initialization sequence:
 * -# Configures ESP log levels for MQTT and transport modules.
 * -# Initializes NVS flash (erases and re-inits on corruption).
 * -# Starts WiFi (STA or AP provisioning mode).
 * -# Creates the Modbus slave FreeRTOS task.
 * -# Dumps the initial register state of tank 0 and tank 1.
 */
void app_main(void)
{
    ESP_LOGI(TAG, "[APP] Startup..");
    ESP_LOGI(TAG, "[APP] Free memory: %" PRIu32 " bytes", esp_get_free_heap_size());
    ESP_LOGI(TAG, "[APP] IDF version: %s", esp_get_idf_version());

    esp_log_level_set("*", ESP_LOG_INFO);
    esp_log_level_set("esp-tls", ESP_LOG_VERBOSE);
    esp_log_level_set("mqtt_client", ESP_LOG_VERBOSE);
    esp_log_level_set("mqtt_example", ESP_LOG_VERBOSE);
    esp_log_level_set("transport_base", ESP_LOG_VERBOSE);
    esp_log_level_set("transport", ESP_LOG_VERBOSE);
    esp_log_level_set("outbox", ESP_LOG_VERBOSE);

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    	ESP_ERROR_CHECK(nvs_flash_erase());
    	ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "ESP_WIFI_MODE_STA");


//    ESP_ERROR_CHECK(nvs_flash_erase());
    wifi_init();
    xTaskCreate(slave_task, "slave_task", 4096, NULL, 5, NULL);
    debug_dump_tank(0);
    debug_dump_tank(1);
}