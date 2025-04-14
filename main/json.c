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
static const char *TAG = "json";

// Volatile string to hold the current coil states
volatile char coil_states[20] = "0000000000000000000"; // 6 coils + null terminator

volatile bool is_fault = true;               // Flag to indicate a fault
// Previous string to compare coil states
static char previous_states[20] = "0000000000000000000";

uint32_t preTemp = 0;
static uint8_t telemetry_size = 0;
volatile int isP1On = 0;
volatile int isP2On = 0;
volatile int isP3On = 0;
#include "esp_heap_caps.h"

void log_heap_info(const char *context) {
    multi_heap_info_t info;
    heap_caps_get_info(&info, MALLOC_CAP_8BIT); // Default heap for most allocations
    ESP_LOGI(TAG, "Heap info at %s:", context);
    ESP_LOGI(TAG, "  Total free bytes: %d", info.total_free_bytes);
    ESP_LOGI(TAG, "  Largest free block: %d", info.largest_free_block);
    ESP_LOGI(TAG, "  Total allocated bytes: %d", info.total_allocated_bytes);
    ESP_LOGI(TAG, "  Minimum free bytes ever: %d", info.minimum_free_bytes);
}

void write_response_int(int cid){
    cJSON *root = cJSON_CreateObject();
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }
    float val = master_read_holding_register(cid);

    cJSON_AddNumberToObject(root, device_parameters[cid].param_key, val);

    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        printf("JSON_DATA in json file %s\n", json_string);
        telemetry_publish(json_string);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");
    }
    cJSON_Delete(root);
}

void write_response_float(int cid){
    cJSON *root = cJSON_CreateObject();
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }
    float val = master_read_holding_register_float_test(cid);

    cJSON_AddNumberToObject(root, device_parameters[cid].param_key, val);

    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        printf("JSON_DATA in json file %s\n", json_string);
        telemetry_publish(json_string);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");
    }
    cJSON_Delete(root);
}

void write_response_coil(int cid){
    cJSON *root = cJSON_CreateObject();
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }
    float val = master_read_coil(cid);

    cJSON_AddNumberToObject(root, device_parameters[cid].param_key, val);

    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        printf("JSON_DATA in json file %s\n", json_string);
        attribute_publish(json_string);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");
    }
    cJSON_Delete(root);
}

void telemetry_json(uint64_t timestamp)
{
    cJSON *root = cJSON_CreateObject(); 
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }

    cJSON *values = cJSON_CreateObject();
    if(!values){
        ESP_LOGE(TAG, "Failed to create JSON object");
        cJSON_Delete(root);
        return;
    }
    cJSON_AddNumberToObject(root, "ts", timestamp);
    cJSON_AddItemToObject(root, "values", values);

    char *keysCoil[] = {
        "S_TNK_1_FAULT",
        "S_TNK_2_FAULT",
        "S_TNK_3_FAULT",
        "S_TNK_4_FAULT",
        "S_TNK_5_FAULT",
        "S_TNK_6_FAULT",
        "S_TNK_7_FAULT",
        "S_TNK_8_FAULT",
        "S_VLV_1_OPN_CLS_STATUS",
        "S_VLV_2_OPN_CLS_STATUS",
        "M_TNK_1_FAULT",
        "M_TNK_2_FAULT",
        "M_TNK_3_FAULT",
        "M_TNK_4_FAULT",
        "M_TNK_5_FAULT",
        "M_TNK_6_FAULT",
        "M_TNK_7_FAULT",
        "M_TNK_8_FAULT",
        "M_VLV_1_OPN_CLS_STATUS",
        "M_VLV_2_OPN_CLS_STATUS",
        "UG_TNK_FAULT",
        "M1_HMI_START",  // pump start coil command    (added in testing)
        "M1_HMI_STOP",   // pump stop coil          (added in testing)
        "M2_HMI_START",  // pump start coil
        "M2_HMI_STOP",    // pump stop coil
        "PUMP_1_ON",      // pump indicator coil
        "PUMP_1_TRIP",
        "PUMP_2_ON",     // pump indicator coil
        "PUMP_2_TRIP",
        "S_M_MPR_FAULT",
        "UG_TNK_LOW",
        "OH_TNK_FULL",
        "OH_TNK_LOW",
        "UPS_POWER_FAULT",
    };
    char *keysHoldings_16[] = {
        "SINA_TNK_1_LVL",
        "SINA_TNK_2_LVL",
        "SINA_TNK_3_LVL",
        "SINA_TNK_4_LVL",
        "SINA_TNK_5_LVL",
        "SINA_TNK_6_LVL",
        "SINA_TNK_7_LVL",
        "SINA_TNK_8_LVL",
        "MANJRA_TNK_1_LVL",
        "MANJRA_TNK_2_LVL",
        "MANJRA_TNK_3_LVL",
        "MANJRA_TNK_4_LVL",
        "MANJRA_TNK_5_LVL",
        "MANJRA_TNK_6_LVL",
        "MANJRA_TNK_7_LVL",
        "MANJRA_TNK_8_LVL",
        "UG_TANK_SINA_MANJRA",
        "SINA_VLV_1_A_M",
        "SINA_VLV_1_OPN_CLS",
        "SINA_VLV_2_A_M",
        "SINA_VLV_2_OPN_CLS",
        "SINA_TIME_BASE",
        "MANJRA_VLV_1_A_M",
        "MANJRA_VLV_1_OPN_CLS",
        "MANJRA_VLV_2_A_M",
        "MANJRA_VLV_2_OPN_CLS",
        "MANJRA_TIME_BASE",
        "Pump_1",               // pump enable coil             (added in testing)
        "Pump_2",               // pump enable coil
        "Low_LVL_Bypass",
        "PUMP_TIMEBASE",
        "PUMP_1_A_M",
        "PUMP_2_A_M",
        "CT_1",
        "CT_2",
        "CT_3",
        "CT_4",
        "TIME_1_HR_START",
        "TIME_1_HR_STOP",
        "TIME_2_HR_START",
        "TIME_2_HR_STOP",
        "TIME_3_HR_START",
        "TIME_3_HR_STOP",
        "TIME_4_HR_START",
        "TIME_4_HR_STOP",
    };
    // char *keysHoldings_32[] = {

    // };
    size_t sizeOfCoil = sizeof(keysCoil) / sizeof(keysCoil[0]);
    bool valuesCoil[sizeOfCoil];

    size_t sizeOfHoldings_16 = sizeof(keysHoldings_16) / sizeof(keysHoldings_16[0]);
    float valuesHoldings_16[sizeOfHoldings_16];
    
    for (size_t i = 0; i < sizeOfCoil; i++)
    {   
        valuesCoil[i] = master_read_coil(i);
    }
    
    for (size_t i = 0; i < sizeOfHoldings_16; i++)
    {   
        float val = master_read_holding_register(sizeOfCoil + i); 
        valuesHoldings_16[i] = val;
    }    
      
    // Add key-value pairs to the "values" object
    for (size_t i = 0; i < sizeOfCoil; i++)
    {
        cJSON_AddBoolToObject(values, keysCoil[i], valuesCoil[i]);
    }
    for (size_t i = 0; i < sizeOfHoldings_16; i++)
    {
        cJSON_AddNumberToObject(values, keysHoldings_16[i], valuesHoldings_16[i]);
    } 

    telemetry_size = sizeOfCoil + sizeOfHoldings_16;

    cJSON_AddBoolToObject(values, "isFault", is_fault);

    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        // printf("JSON_DATA in json file %s\n", json_string);
        if(!wifi_connected || !mqtt_connected){
            char filename[32];  // Increased size to accommodate full uint64_t
            snprintf(filename, sizeof(filename), "tel_%lld.json", timestamp);
            printf("filename %s\n", filename);
            create_file(filename,json_string);
        }else{
            printf("JSON_DATA in json file %s\n", json_string);
            telemetry_publish(json_string);
        }
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");

    }
    ESP_LOGI(TAG, "After freeing, Free Heap: %" PRIu32 "\n", esp_get_free_heap_size());
    log_heap_info("after processing");
    cJSON_Delete(root);
}

bool fault_check() {
    // Read coil states once
    for (int i = 0; i < 8; i++) {
        coil_states[i] = master_read_coil(i) ? '1' : '0';
    }
    for (int i = 10; i < 18; i++) {
        coil_states[i-2] = master_read_coil(i) ? '1' : '0';  // Adjust index for coil_states
    }
    coil_states[16] = master_read_coil(20) ? '1' : '0';  // UG_TNK_FAULT
    coil_states[17] = master_read_coil(29) ? '1' : '0';  // UPS_POWER_FAULT
    coil_states[18] = master_read_coil(33) ? '1' : '0';  // UPS_POWER_FAULT
    coil_states[19] = '\0';  // Ensure null termination

    ESP_LOGI(TAG, "Free heap after coil read: %ld bytes", esp_get_free_heap_size());

    if (strcmp(coil_states, previous_states) != 0) {  // Change detected
        cJSON *root = cJSON_CreateObject();
        if (!root) {
            ESP_LOGE(TAG, "Failed to create JSON object");
            return true;
        }

        // Define Modbus Coil Names
        const char *keysCoil[] = {
            "S_TNK_1_FAULT",
            "S_TNK_2_FAULT",
            "S_TNK_3_FAULT",
            "S_TNK_4_FAULT",
            "S_TNK_5_FAULT",
            "S_TNK_6_FAULT",
            "S_TNK_7_FAULT",
            "S_TNK_8_FAULT",
            "M_TNK_1_FAULT",
            "M_TNK_2_FAULT",
            "M_TNK_3_FAULT",
            "M_TNK_4_FAULT",
            "M_TNK_5_FAULT",
            "M_TNK_6_FAULT",
            "M_TNK_7_FAULT",
            "M_TNK_8_FAULT",
            "UG_TNK_FAULT",
            "S_M_MPR_FAULT",
            "UPS_POWER_FAULT",
        };
        
        size_t sizeOfCoil = sizeof(keysCoil) / sizeof(keysCoil[0]);
        bool valuesCoil[sizeOfCoil];

        // Read coils only once
        for (size_t i = 0; i < sizeOfCoil; i++) {
            valuesCoil[i] = (coil_states[i] == '1');  // Use stored values
        }

        ESP_LOGI(TAG, "Free heap before JSON build: %ld bytes", esp_get_free_heap_size());

        // Add data to JSON object
        for (size_t i = 0; i < sizeOfCoil; ++i) {
            cJSON_AddBoolToObject(root, keysCoil[i], valuesCoil[i]);
        }
        cJSON_AddBoolToObject(root, "isFault", is_fault);
        cJSON_AddStringToObject(root, "faultMessage", coil_states);
        cJSON_AddStringToObject(root, "previousStates", previous_states);

        // Generate JSON string
        char *json_string = cJSON_PrintUnformatted(root);
        if (json_string) {
            telemetry_publish(json_string); 
        } else {
            ESP_LOGE(TAG, "Failed to create JSON string");
        }

        cJSON_Delete(root);  // Free JSON object

        ESP_LOGI(TAG, "Free heap after JSON publish: %ld bytes", esp_get_free_heap_size());
        // Store previous states safely
        strncpy(previous_states, coil_states, sizeof(previous_states) - 1);
        previous_states[sizeof(previous_states) - 1] = '\0';  
        return true;
    }else{
        return false;
    }
}
