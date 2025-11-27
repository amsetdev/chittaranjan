#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "esp_system.h"
#include "esp_partition.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "protocol_examples_common.h"
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "esp_tls.h"
#include "esp_ota_ops.h"
#include <sys/param.h>
#include <i2cdev.h>
#include <ds3231.h>
#include "mqtt.h"
#include "modbus.h"
#include "wifi.h"
#include "cJSON.h"
#include "sd_card.h"
#include "parameters.h"
#include "rtc_ds3231.h"
#include <inttypes.h>

static const char *TAG = "main";

void memory_cleanup_task(void *pvParameters)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));  // Delay for 1 second
        
        uint32_t free_memory = esp_get_free_heap_size();
        uint32_t min_free = esp_get_minimum_free_heap_size();
        
        ESP_LOGD(TAG, "[MEMORY] Current free: %" PRIu32 " bytes | Min free: %" PRIu32 " bytes",
                 free_memory, min_free);
    }
}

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
    esp_log_level_set("wifi", ESP_LOG_ERROR);
    esp_log_level_set("MB_CONTROLLER_MASTER", ESP_LOG_DEBUG);
    esp_log_level_set("MB_PORT_COMM_MASTER", ESP_LOG_DEBUG);
    
    ESP_ERROR_CHECK(mount_sd_card(mount_point, card));
    //erase_nvs_flash();
    wifi_init();
    parameters_init();
    //setClock();

    xTaskCreate(memory_cleanup_task,"memory_cleanup",2048, NULL, 1,NULL);
    
    ESP_LOGI(TAG, "[APP] Memory cleanup task started");
    esp_log_level_set("heap_task_tracking", ESP_LOG_NONE);
}