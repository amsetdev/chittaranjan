#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "cJSON.h"
#include "json.h"
#include "mqtt.h"
#include "modbus.h"
#include <math.h>
#include "modbus_params.h"
#include "sd_card.h"
#include <i2cdev.h> // Include the header file for i2c_dev_t
#include <ds3231.h> // Ensure this file is available in your project
#include "rtc_ds3231.h"
#include "sd_card.h"
#include "wifi.h"
#include <stdbool.h>
#include <time.h>
#include <inttypes.h>
#include "uart.h"
static const char *TAG = "json";

char *coil_states = NULL;
char *previous_states = NULL;
volatile bool is_fault = true; // Flag to indicate a fault

#include "esp_heap_caps.h"

void log_heap_info(const char *context)
{
    multi_heap_info_t info;
    heap_caps_get_info(&info, MALLOC_CAP_8BIT); // Default heap for most allocations
    ESP_LOGI(TAG, "Heap info at %s:", context);
    ESP_LOGI(TAG, "  Total free bytes: %d", info.total_free_bytes);
    ESP_LOGI(TAG, "  Largest free block: %d", info.largest_free_block);
    ESP_LOGI(TAG, "  Total allocated bytes: %d", info.total_allocated_bytes);
    ESP_LOGI(TAG, "  Minimum free bytes ever: %d", info.minimum_free_bytes);
}

void init_fault_buffers(uint8_t alert_count)
{
    coil_states = calloc(alert_count + 1, 1);     // +1 for null
    previous_states = calloc(alert_count + 1, 1); // +1 for null

    assert(coil_states != NULL);
    assert(previous_states != NULL);

    memset(previous_states, '0', alert_count);
    previous_states[alert_count] = '\0';
}

void write_response_int(int cid)
{
    cJSON *root = cJSON_CreateObject();
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }
    cJSON *values = cJSON_CreateObject();
    if (!values)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        cJSON_Delete(root);
        return;
    }
    struct tm timeinfo = getClock();
    uint64_t timestamp = mktime(&timeinfo) * 1000;

    cJSON_AddNumberToObject(root, "ts", timestamp);
    cJSON_AddItemToObject(root, "values", values);
    float val = master_read_holding_register(cid);

    cJSON_AddNumberToObject(values, device_parameters[cid].param_key, val);

    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        printf("JSON_DATA in json file %s\n", json_string);
        telemetry_publish(json_string, timestamp);
        free(json_string);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");
    }
    cJSON_Delete(root);
}

void write_response_int16(int cid)
{
    cJSON *root = cJSON_CreateObject();
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }
    cJSON *values = cJSON_CreateObject();
    if (!values)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        cJSON_Delete(root);
        return;
    }
    struct tm timeinfo = getClock();
    uint64_t timestamp = mktime(&timeinfo) * 1000;

    cJSON_AddNumberToObject(root, "ts", timestamp);
    cJSON_AddItemToObject(root, "values", values);
    float val = master_read_holding_register(cid);

    cJSON_AddNumberToObject(values, device_parameters[cid].param_key, val);

    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        printf("JSON_DATA in json file %s\n", json_string);
        telemetry_publish(json_string , timestamp);
        free(json_string);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");
    }
    cJSON_Delete(root);
}

void write_response_float(int cid)
{   
    cJSON *root = cJSON_CreateObject();
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }
    cJSON *values = cJSON_CreateObject();
    if (!values)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        cJSON_Delete(root);
        return;
    }
    struct tm timeinfo = getClock();
    uint64_t timestamp = mktime(&timeinfo) * 1000;

    cJSON_AddNumberToObject(root, "ts", timestamp);
    cJSON_AddItemToObject(root, "values", values);
    float val = master_read_holding_register_float_test(cid);

    cJSON_AddNumberToObject(values, device_parameters[cid].param_key, val);

    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        printf("JSON_DATA in json file %s\n", json_string);
        telemetry_publish(json_string, timestamp);
        free(json_string);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");
    }
    cJSON_Delete(root);
}

void write_response_coil(uint8_t cid)
{
    cJSON *root = cJSON_CreateObject();
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }
    
    cJSON *values = cJSON_CreateObject();
    if (!values)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        cJSON_Delete(root);
        return;
    }
    struct tm timeinfo = getClock();
    uint64_t timestamp = mktime(&timeinfo) * 1000;

    cJSON_AddNumberToObject(root, "ts", timestamp);
    cJSON_AddItemToObject(root, "values", values);

    bool val = master_read_coil(cid);

    cJSON_AddBoolToObject(values, device_parameters[cid].param_key, val);

    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        printf("JSON_DATA in json file %s\n", json_string);
        telemetry_publish(json_string, timestamp);
        free(json_string);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");
    }
    cJSON_Delete(root);
}

bool fault_check()
{
    // Read coil states once
    for (uint8_t i = 0; i < alert_count; i++)
    {
        coil_states[i] = master_read_coil(i) ? '1' : '0';
    }

    ESP_LOGI(TAG, "Free heap after coil read: %ld bytes", esp_get_free_heap_size());

    
    if (strcmp((const char*)coil_states, (const char*)previous_states) != 0)
    { // Change detected
        cJSON *root = cJSON_CreateObject();
        if (!root)
        {
            ESP_LOGE(TAG, "Failed to create JSON object");
            return false;
        }

        cJSON *values = cJSON_CreateObject();
        if (!values)
        {
            ESP_LOGE(TAG, "Failed to create JSON object");
            cJSON_Delete(root);
            return false;
        }
        struct tm timeinfo = getClock();
        uint64_t timestamp = mktime(&timeinfo) * 1000;

        cJSON_AddNumberToObject(root, "ts", timestamp);
        cJSON_AddItemToObject(root, "values", values);

        bool valuesCoil[alert_count];

        // Read coils only once
        for (uint8_t i = 0; i < alert_count; i++)
        {
            valuesCoil[i] = (coil_states[i] == '1'); // Use stored values
        }

        // Add data to JSON object
        for (uint8_t i = 0; i < alert_count; ++i)
        {
            const char *param_name = device_parameters[i].param_key;
            cJSON_AddBoolToObject(values, param_name, valuesCoil[i]);
        }
        cJSON_AddBoolToObject(values, "isFault", is_fault);
        // Fixed: Cast volatile char* to const char*
        cJSON_AddStringToObject(values, "faultMessage", (const char*)coil_states);
        cJSON_AddStringToObject(values, "previousStates", (const char*)previous_states);
    
        // Generate JSON string
        char *json_str = cJSON_PrintUnformatted(root);
        if (json_str)
        {
            telemetry_publish(json_str, timestamp);
            free(json_str);
        }
        else
        {
            ESP_LOGE(TAG, "Failed to create JSON string");
        }

        cJSON_Delete(root); // Free JSON object

        ESP_LOGI(TAG, "Free heap after JSON publish: %ld bytes", esp_get_free_heap_size());
        // Store previous states safely
        strncpy((char*)previous_states, (const char*)coil_states, sizeof(previous_states) - 1);
        previous_states[sizeof(previous_states) - 1] = '\0';
        return true;
    }
    else
    {
        return false;
    }
}