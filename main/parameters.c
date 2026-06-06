#include "parameters.h"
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
#include "modbus.h"
#include "uart.h"
#include "json.h"
#include "wifi.h"
#include "cJSON.h"
#include "mqtt.h"
#include <inttypes.h>
// Add the TAG definition here
static const char *TAG = "parameters";

void parameters_init(void){
    ESP_LOGI(TAG, "Initializing NVS...");
    esp_err_t ret = nvs_flash_init();
    // Check if modbus data is stored
    ESP_LOGI(TAG, "Checking if data is stored in NVS...");
    if (is_data_stored())
    {
        ESP_LOGI(TAG, "Data already stored. Loading from NVS...");
        nvs_param_entry_t *entries = NULL;
        esp_err_t err = load_device_parameters("storage", "device_params", &entries, &num_device_parameters);
        vTaskDelay(pdMS_TO_TICKS(10));
        if (err != ESP_OK)
        {
            ESP_LOGE(TAG, "Error loading device parameters: %s", esp_err_to_name(err));
            ESP_LOGI(TAG, "First-time run. Initializing UART and storing data...");
            uart_init();
        }
        else
        {
            ESP_LOGI(TAG, "Compact entries loaded: %d parameters", num_device_parameters);

            // Rebuild full device_parameters from compact entries + counts
            rebuild_params_from_nvs(entries, num_device_parameters);

            // entries data is referenced by device_parameters[].param_key pointers,
            // so do NOT free entries here - it must stay alive

            wifi_init();
            ESP_LOGI(TAG, "Initializing Modbus...");
            ESP_ERROR_CHECK(master_init());
            init_fault_buffers(alert_count);
            xTaskCreate(publish_data, "publish_data", 4096, NULL, 10, NULL);
            xTaskCreate(fault_task, "fault_task", 4096, NULL, 5, NULL);
            ESP_LOGI(TAG, "Modbus task started");
            ESP_LOGI(TAG, "[APP] Free memory: %" PRIu32 " bytes", esp_get_free_heap_size());
        }
    }
    else
    {
        ESP_LOGI(TAG, "No data found in NVS. First-time run. Initializing UART...");
        uart_init();
    }
}
