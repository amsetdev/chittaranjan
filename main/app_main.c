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
#include <i2cdev.h> // Include the header file for i2c_dev_t
#include <ds3231.h>  // Ensure this file is available in your project
#include "mqtt.h"
#include "modbus.h"
#include "wifi.h"
#include "cJSON.h"
//#include "json.h"
//#include "sd_card.h"
#include "parameters.h"
#include "rtc_ds3231.h"
static const char *TAG = "main";

// void free(void *pvParameters)
// {
//     while (1)
//     {
//         ESP_LOGI(TAG, "Free Heap Size: %" PRIu32 " bytes", esp_get_free_heap_size());
//         vTaskDelay(pdMS_TO_TICKS(10000)); // Log every 10 seconds
//     }
// }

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
     // Add these two lines RIGHT BEFORE Modbus initialization
    esp_log_level_set("MB_CONTROLLER_MASTER", ESP_LOG_DEBUG);
    esp_log_level_set("MB_PORT_COMM_MASTER", ESP_LOG_DEBUG);
    //ESP_ERROR_CHECK(mount_sd_card(mount_point,card));
    //ESP_ERROR_CHECK(master_init());
    // erase_nvs_flash();
     //ESP_ERROR_CHECK(initialize_sd_card());
    wifi_init();
    //  setClock();
    parameters_init();

    // xTaskCreate(free, "free_heap", 4096, NULL, 1, NULL);
     //publish_data(NULL);
    // xTaskCreate(publish_data, "publish_data", 7168, NULL, 7, NULL);
    // xTaskCreate(fault_task, "FaultCheckTask", 4096 , NULL, 1, NULL);
   
}




    






         



