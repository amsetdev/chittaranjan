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
#include "wifi.h"
#include "cJSON.h"
#include "mqtt.h"
// Add the TAG definition here
static const char *TAG = "parameters";

void parameters_init(void){
    // Check if modbus data is stored
    ESP_LOGI(TAG, "Checking if data is stored in NVS...");
    if (is_data_stored())
    {
        ESP_LOGI(TAG, "Data already stored. Loading from NVS...");
        esp_err_t err = load_device_parameters("storage", "device_params", &own_device_parameters, &num_device_parameters);
        vTaskDelay(pdMS_TO_TICKS(10));
        if (err != ESP_OK)
        {
            ESP_LOGE(TAG, "Error loading device parameters: %s", esp_err_to_name(err));
            ESP_LOGI(TAG, "First-time run. Initializing UART and storing data...");
            uart_init();
        }
        else
        {
            ESP_LOGI(TAG, "Device parameters loaded successfully, num_device_parameters: %d", num_device_parameters);
            device_parameters = (mb_parameter_descriptor_t *)malloc(num_device_parameters * sizeof(mb_parameter_descriptor_t));
            if (device_parameters == NULL) {
                ESP_LOGE(TAG, "Memory allocation failed for device_parameters");
            } else {
                printf("num_device_parameters: %d\n", num_device_parameters);
                for (size_t i = 0; i < num_device_parameters; i++)
                {
                    device_parameters[i].cid = own_device_parameters[i].cid;
                    device_parameters[i].param_key = own_device_parameters[i].param_key;
                    device_parameters[i].param_units = own_device_parameters[i].param_units;
                    device_parameters[i].mb_slave_addr = own_device_parameters[i].mb_slave_addr;
                    device_parameters[i].mb_param_type = own_device_parameters[i].mb_param_type;
                    device_parameters[i].mb_reg_start = own_device_parameters[i].mb_reg_start;
                    device_parameters[i].mb_size = own_device_parameters[i].mb_size;
                    device_parameters[i].param_offset = own_device_parameters[i].param_offset;
                    device_parameters[i].param_type = own_device_parameters[i].param_type;
                    device_parameters[i].param_size = own_device_parameters[i].param_size;
                    device_parameters[i].param_opts.opt1 = own_device_parameters[i].param_opts.opt1;
                    device_parameters[i].param_opts.opt2 = own_device_parameters[i].param_opts.opt2;
                    device_parameters[i].param_opts.opt3 = own_device_parameters[i].param_opts.opt3;
                    device_parameters[i].access = own_device_parameters[i].access;

                    ESP_LOGI(TAG, "device_parameters[%d].cid: %d", i, device_parameters[i].cid);
                    ESP_LOGI(TAG, "device_parameters[%d].param_key: %s", i, device_parameters[i].param_key);
                    ESP_LOGI(TAG, "device_parameters[%d].param_units: %s", i, device_parameters[i].param_units);
                    ESP_LOGI(TAG, "device_parameters[%d].mb_slave_addr: %d", i, device_parameters[i].mb_slave_addr);
                    ESP_LOGI(TAG, "device_parameters[%d].mb_param_type: %d", i, device_parameters[i].mb_param_type);
                    ESP_LOGI(TAG, "device_parameters[%d].mb_reg_start: %d", i, device_parameters[i].mb_reg_start);
                    ESP_LOGI(TAG, "device_parameters[%d].mb_size: %d", i, device_parameters[i].mb_size);
                    ESP_LOGI(TAG, "device_parameters[%d].param_offset: %d", i, device_parameters[i].param_offset);
                    ESP_LOGI(TAG, "device_parameters[%d].param_type: %d", i, device_parameters[i].param_type);
                    ESP_LOGI(TAG, "device_parameters[%d].param_size: %d", i, device_parameters[i].param_size);
                    ESP_LOGI(TAG, "device_parameters[%d].param_opts.opt1: %d", i, device_parameters[i].param_opts.opt1);
                    ESP_LOGI(TAG, "device_parameters[%d].param_opts.opt2: %d", i, device_parameters[i].param_opts.opt2);
                    ESP_LOGI(TAG, "device_parameters[%d].param_opts.opt3: %d", i, device_parameters[i].param_opts.opt3);
                    ESP_LOGI(TAG, "device_parameters[%d].access: %d", i, device_parameters[i].access);
                    vTaskDelay(pdMS_TO_TICKS(10)); // Delay for 10ms
                }
                
                // Initialize modbus only if parameters were loaded successfully
                ESP_LOGI(TAG, "Initializing Modbus...");
                ESP_ERROR_CHECK(master_init());
                xTaskCreate(modbus_call, "modbus_call", 4096, NULL, 10, NULL);
                ESP_LOGI(TAG, "Modbus task started");
                ESP_LOGI(TAG, "[APP] Free memory: %" PRIu32 " bytes", esp_get_free_heap_size()); 
                
            }
        }
    }
    else
    {
        ESP_LOGI(TAG, "No data found in NVS. First-time run. Initializing UART...");
        uart_init();
    }
}