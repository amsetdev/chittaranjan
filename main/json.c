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
#include <stdbool.h>
#include <time.h>
static const char *TAG = "json";

// Volatile string to hold the current coil states
volatile char coil_states[19] = "000000000000000000"; // 6 coils + null terminator

volatile bool is_fault = true;               // Flag to indicate a fault
// Previous string to compare coil states
static char previous_states[19] = "000000000000000000";

uint32_t preTemp = 0;
static uint8_t telemetry_size = 0;
volatile int isP1On = 0;
volatile int isP2On = 0;
volatile int isP3On = 0;

// void telemetry_json(struct tm rtcinfo)
// {
//     // modbus param and timestamp read here
//     // create arrays keys and values after reading the data
//     ESP_LOGI(TAG, "Time in json: %04d-%02d-%02d %02d:%02d:%02d",
//         rtcinfo.tm_year, rtcinfo.tm_mon + 1, rtcinfo.tm_mday,
//         rtcinfo.tm_hour, rtcinfo.tm_min, rtcinfo.tm_sec);
//     cJSON *root = cJSON_CreateObject();
//     if (!root)
//     {
//         ESP_LOGE(TAG, "Failed to create JSON object");
//         return;
//     }
//     // Convert the rtcinfo to time_t (seconds since epoch)
//     time_t seconds_since_epoch = mktime(&rtcinfo);
//     // Convert to milliseconds
//     int64_t timestamp = (int64_t)seconds_since_epoch * 1000;
//     ESP_LOGI(TAG, "Milliseconds since epoch: %lld", timestamp);
//     // Add the "ts" key with the timestamp value
//     cJSON_AddNumberToObject(root, "ts", timestamp);
//     // Create the "values" object
//     cJSON *values_object = cJSON_CreateObject();
//     if (!values_object)
//     {
//         cJSON_Delete(root);
//         return;
//     }
//     cJSON_AddItemToObject(root, "values", values_object);
//     char *keysCoil[] = {
//         "TRANSMITTER_ERROR",
//         "POWER_STATUS_SLAVE_PLC",
//         "Pump_1_ON",
//         "Pump_1_TRIP",
//         "Pump_2_ON",
//         "Pump_2_TRIP",
//         "Pump_3_ON",
//         "Pump_3_TRIP",
//         "AUTO_MANUAL",
//         "VALVE_1_OPN_CLS",
//         "VALVE_2_OPN_CLS",
//         "VALVE_3_OPN_CLS",
//         "LOW_PRESSURE",
//         "HIGH_PRESSURE",
//         "LORA_FAULT",
//         "currP1",
//         "currP2",
//         "currP3",
//     };
//     size_t sizeOfCoil = sizeof(keysCoil) / sizeof(keysCoil[0]);
//     bool valuesCoil[sizeOfCoil];
//     for (size_t i = 0; i < sizeOfCoil; i++)
//     {   
//         valuesCoil[i] = master_read_coil(i);
//     }
//     char *keysHoldings[] = {
//         "Filter_Plant_Tank",
//         "CUMMULATIVE_LSB",
//         "Hart_Bit_Lora_Communication",
//         "FLOW_RATE",
//         "CUMMULATIVE_HSB",
//         "EM_P1_WATT",
//         "EM_P1_PF",
//         "EM_P1_VLL",
//         "EM_P1_RY",
//         "EM_P1_YB",
//         "EM_P1_RB",
//         "EM_P1_VN",
//         "EM_P1_RN",
//         "EM_P1_YN",
//         "EM_P1_BN",
//         "EM_P1_AVG_I",
//         "EM_P1_R_I",
//         "EM_P1_Y_I",
//         "EM_P1_B_I",
//         "EM_P1_F",
//         "EM_P1_RH",
//         "EM_P2_WATT",
//         "EM_P2_PF",
//         "EM_P2_VLL",
//         "EM_P2_RY",
//         "EM_P2_YB",
//         "EM_P2_RB",
//         "EM_P2_VN",
//         "EM_P2_RN",
//         "EM_P2_YN",
//         "EM_P2_BN",
//         "EM_P2_AVG_I",
//         "EM_P2_R_I",
//         "EM_P2_Y_I",
//         "EM_P2_B_I",
//         "EM_P2_F",
//         "EM_P2_RH",
//         "EM_P3_WATT",
//         "EM_P3_PF",
//         "EM_P3_VLL",
//         "EM_P3_RY",
//         "EM_P3_YB",
//         "EM_P3_RB",
//         "EM_P3_VN",
//         "EM_P3_RN",
//         "EM_P3_YN",
//         "EM_P3_BN",
//         "EM_P3_AVG_I",
//         "EM_P3_R_I",
//         "EM_P3_Y_I",
//         "EM_P3_B_I",
//         "EM_P3_F",
//         "EM_P3_RH",
//         "PRESSURE",
//         "BATTERY_VOLTAGE",
//         "BATTERY_ACTUAL_VOLTAGE",
//         "BATTERY_DINT_SLV",
//         "BATTERY_REAL_SLV",
//         "BATTERY_VLG_SLV",
//         "PRSSURE_BAR_DINT",
//         "VOLTAGE_DINT",
//         "VALVE_1_TIME",
//         "VALVE_2_TIME",
//         "VALVE_3_TIME",
//         "PRESSURE_TRANSMITTER_TIME",
//         "COUNT_MOVE_HRT BIT",
//         "ADD_LORA",
//         "TIME_DELAY_OFF_P1",
//         "TIME_DELAY_OFF_P2",
//         "TIME_DELAY_OFF_P3",
//         "LORA_FAULT_TIME",
//         "VALVE_OPEN_DELAY",
//         "PRESSURE_TRASMITTER_DELAY",
//         "START_SET",
//         "STOP_SET",
//         "LORA_DELAY",
//         "LORA_FAULT_DELAY",
//         "PUMP_OFF_TIME_SET",
//         "LVL_SCL_HI",
//         "LVL_SCL_LOW",
//         "PER_SCL_HI",
//         "PER_SCL_LOW",
//         "SCAN_RATE_SLAVE",    
//         "LOW_PRESSURE_SET",
//         "HIGH_PRESSURE_SET",
//         "Pump_1",
//         "Pump_2",
//         "Pump_3",
//         "PRESURE_TRANSMITTER",
//         "RTC_WEEK",
//         "RTC_SEC",
//         "RTC_MIN",
//         "RTC_HOUR",
//         "RTC_DAY",
//         "RTC_MONTH",
//         "RTC_YEAR",
//         "RTC_CENTURY",
//     };
//     size_t sizeOfHoldings = sizeof(keysHoldings) / sizeof(keysHoldings[0]);
//     float valuesHoldings[sizeOfHoldings];
//     for (size_t i = 0; i < sizeOfHoldings; i++)
//     {   
//        if(i < 60){
//             float val = master_read_holding_register_float_test(sizeOfCoil + i); 
//             valuesHoldings[i] = val;
//             if( i == 0 || i == 2 || i == 20 || i == 36 || i == 52){
//                 val = master_read_holding_register(sizeOfCoil + i);
//                 valuesHoldings[i] = val;
//             }
//             if(i == 4){
//                 uint32_t temp = master_read_holding_register_32U(sizeOfCoil + i);
//                 // if (temp == 0){ temp = preTemp; }else { preTemp = temp; }
//                 valuesHoldings[i] = temp/100000.0;
//             }
//        }else{
//              float val = master_read_holding_register(sizeOfCoil + i); 
//              valuesHoldings[i] = val;
//        } 
//     }
//     // Add key-value pairs to the "values" object
//     for (size_t i = 0; i < sizeOfCoil; ++i)
//     {
//         cJSON_AddBoolToObject(values_object, keysCoil[i], valuesCoil[i]);
//     }
//     for (size_t i = sizeOfCoil; i < sizeOfHoldings + sizeOfCoil; ++i)
//     {
//         cJSON_AddNumberToObject(values_object, keysHoldings[i - sizeOfCoil], valuesHoldings[i - sizeOfCoil]);
//     } 
//     telemetry_size = sizeOfCoil + sizeOfHoldings;
//     cJSON_AddBoolToObject(values_object, "isFault", is_fault);
//     char *json_string = cJSON_Print(root);
//     if (json_string)
//     {
//         printf("JSON_DATA in json file %s\n", json_string);
//         telemetry_publish(json_string);
//         ESP_LOGI(TAG, "JSON string created successfully");
//         ESP_LOGI(TAG, "Memory freed");
//     }
//     else
//     {
//         ESP_LOGE(TAG, "Failed to create JSON string");
//     }
//     // Free the JSON object
//     cJSON_Delete(root);
//     free(json_string);
// }
// void attribute_json(struct tm rtcinfo)
// {
//     cJSON *root = cJSON_CreateObject();
//     if (!root)
//     {
//         ESP_LOGE(TAG, "Failed to create JSON object");
//         return;
//     }
//     // Convert the rtcinfo to time_t (seconds since epoch)
//     time_t seconds_since_epoch = mktime(&rtcinfo);
//     // // Convert to milliseconds
//     int64_t timestamp = (int64_t)seconds_since_epoch * 1000;
//     ESP_LOGI(TAG, "Milliseconds since epoch: %lld", timestamp);
//     // // Add the "ts" key with the timestamp value
//     cJSON_AddNumberToObject(root, "ts", timestamp);
//     char *settings_coils[] = {
//         "HMI_START_P1",
//         "HMI_STOP_P1",
//         "HMI_START_P2",
//         "HMI_STOP_P2",
//         "HMI_START_P3",
//         "HMI_STOP_P3",
//         "WRITE_PLC_SLAVE",
//         "LORA_RESET",
//     };
//     size_t sizeOfCoil = sizeof(settings_coils) / sizeof(settings_coils[0]);
//     bool valuesCoil[sizeOfCoil];  
//     for (size_t i = 0; i < sizeOfCoil; i++)
//     {
//         valuesCoil[i] = master_read_coil(telemetry_size + i);
//         // checking pump operating coils if on then off them....
//         if(valuesCoil[0] == 1) master_write_coil(telemetry_size + i, 0);
//         if(valuesCoil[1] == 1) master_write_coil(telemetry_size + i, 0);
//         if(valuesCoil[2] == 1) master_write_coil(telemetry_size + i, 0);
//         if(valuesCoil[3] == 1) master_write_coil(telemetry_size + i, 0);
//         if(valuesCoil[4] == 1) master_write_coil(telemetry_size + i, 0);
//         if(valuesCoil[5] == 1) master_write_coil(telemetry_size + i, 0);
//         if(valuesCoil[6] == 1) master_write_coil(telemetry_size + i, 0);
//         if(valuesCoil[7] == 1) master_write_coil(telemetry_size + i, 0);
//     }
//     for (size_t i = 0; i < sizeOfCoil; ++i)
//     {   
//         cJSON_AddBoolToObject(root, settings_coils[i], valuesCoil[i]);
//     }
//     char *json_string = cJSON_Print(root);
//     if (json_string)
//     {
//         printf("JSON_DATA attribute %s\n", json_string);
//         attribute_publish(json_string);
//         ESP_LOGI(TAG, "JSON string created successfully");
//     }
//     else
//     {
//         ESP_LOGE(TAG, "Failed to create JSON string");
//     }   
//     // Free the JSON object
//     cJSON_Delete(root);
//     free(json_string);
// }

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


// void fault_check(struct tm rtcinfo)
// {
//     for (int i = 0; i < 18; i++) {
//         coil_states[i] = master_read_coil(i) ? '1' : '0';
//         vTaskDelay(10 / portTICK_PERIOD_MS);
//     }
//     coil_states[18] = '\0';
//        // Compare current and previous states
//     if (strcmp(coil_states, previous_states) != 0) { // Strings are different
//         if (strcmp(coil_states, "000000000000000000") != 0) {    // Not all coils are low           
//             is_fault = true;
//             cJSON *root = cJSON_CreateObject();
//             if (!root)
//             {
//                 ESP_LOGE(TAG, "Failed to create JSON object");
//                 return;
//             }
//             // Convert the rtcinfo to time_t (seconds since epoch)
//             time_t seconds_since_epoch = mktime(&rtcinfo);
//             // // Convert to milliseconds
//             int64_t timestamp = (int64_t)seconds_since_epoch * 1000;
//             ESP_LOGI(TAG, "Milliseconds since epoch: %lld", timestamp);
//             // // Add the "ts" key with the timestamp value
//             cJSON_AddNumberToObject(root, "ts", timestamp);
//             // Create the "values" object
//             cJSON *values_object = cJSON_CreateObject();
//             if (!values_object)
//             {
//                 cJSON_Delete(root);
//                 return;
//             }
//             cJSON_AddItemToObject(root, "values", values_object);
//             char *keysCoil[] = {
//                 "TRANSMITTER_ERROR",
//                 "POWER_STATUS_SLAVE_PLC",
//                 "Pump_1_ON",
//                 "Pump_1_TRIP",
//                 "Pump_2_ON",
//                 "Pump_2_TRIP",
//                 "Pump_3_ON",
//                 "Pump_3_TRIP",
//                 "AUTO_MANUAL",
//                 "VALVE_1_OPN_CLS",
//                 "VALVE_2_OPN_CLS",
//                 "VALVE_3_OPN_CLS",
//                 "LOW_PRESSURE",
//                 "HIGH_PRESSURE",
//                 "LORA_FAULT",
//                 "currP1",
//                 "currP2",
//                 "currP3",
//             };
//             size_t sizeOfCoil = sizeof(keysCoil) / sizeof(keysCoil[0]);
//             bool valuesCoil[sizeOfCoil];
//             for (size_t i = 0; i < sizeOfCoil; i++)
//             {   
//                 valuesCoil[i] = master_read_coil(i);
//             }  
//             cJSON_AddNumberToObject(root, "ts", timestamp);
//             for (size_t i = 0; i < sizeOfCoil; ++i)
//             {
//                 cJSON_AddBoolToObject(values_object, keysCoil[i], valuesCoil[i]);
//             }
//             cJSON_AddBoolToObject(values_object, "isFault", is_fault);
//             cJSON_AddStringToObject(values_object, "faultMessage", coil_states);
//             cJSON_AddStringToObject(values_object, "previousStates", previous_states);
//             printf("is fault: %d\n", is_fault);
//             char *json_string = cJSON_Print(root);
//             if (json_string)
//             {
//                 // printf("JSON_DATA in json file %s\n", json_string);
//                 telemetry_publish(json_string);
//                 ESP_LOGI(TAG, "JSON string created successfully");
//                 free(json_string); // Free allocated memory here
//                 ESP_LOGI(TAG, "Memory freed");
//             }
//             else
//             {
//                 ESP_LOGE(TAG, "Failed to create JSON string");
//             }
//             cJSON_Delete(root);
//         } else {
//             is_fault = false;
//         }
//     }
//     // ESP_LOGI(TAG, "Before strcpy - previous_states: %s, coil_states: %s", previous_states, coil_states);
//     strcpy(previous_states, coil_states);
//     // ESP_LOGI(TAG, "After strcpy - previous_states: %s", previous_states);
//     printf("is fault: %d\n", is_fault);
// }


void telemetry_json()
{
    cJSON *root = cJSON_CreateObject();
    
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }
    
    char *keysCoil[] = {
        "TRANSMITTER_ERROR",
        "POWER_STATUS_SLAVE_PLC",
        "Pump_1_ON",
        "Pump_1_TRIP",
        "Pump_2_ON",
        "Pump_2_TRIP",
        "Pump_3_ON",
        "Pump_3_TRIP",
        "AUTO_MANUAL",
        "VALVE_1_OPN_CLS",
        "VALVE_2_OPN_CLS",
        "VALVE_3_OPN_CLS",
        "LOW_PRESSURE",
        "HIGH_PRESSURE",
        "LORA_FAULT",
        "currP1",
        "currP2",
        "currP3",
    };
    
    size_t sizeOfCoil = sizeof(keysCoil) / sizeof(keysCoil[0]);
    bool valuesCoil[sizeOfCoil];
    
    for (size_t i = 0; i < sizeOfCoil; i++)
    {   
        valuesCoil[i] = master_read_coil(i);
    }
   
    char *keysHoldings[] = {
        "Filter_Plant_Tank",          
        "CUMMULATIVE_LSB",
        "Hart_Bit_Lora_Communication",  
        "FLOW_RATE",
        "CUMMULATIVE_HSB",
        "EM_P1_WATT",
        "EM_P1_PF",
        "EM_P1_VLL",
        "EM_P1_RY",
        "EM_P1_YB",
        "EM_P1_RB",
        "EM_P1_VN",
        "EM_P1_RN",
        "EM_P1_YN",
        "EM_P1_BN",
        "EM_P1_AVG_I",
        "EM_P1_R_I",
        "EM_P1_Y_I",
        "EM_P1_B_I",
        "EM_P1_F",
        "EM_P1_RH",
        "EM_P2_WATT",
        "EM_P2_PF",
        "EM_P2_VLL",
        "EM_P2_RY",
        "EM_P2_YB",
        "EM_P2_RB",
        "EM_P2_VN",
        "EM_P2_RN",
        "EM_P2_YN",
        "EM_P2_BN",
        "EM_P2_AVG_I",
        "EM_P2_R_I",
        "EM_P2_Y_I",
        "EM_P2_B_I",
        "EM_P2_F",
        "EM_P2_RH",
        "EM_P3_WATT",
        "EM_P3_PF",
        "EM_P3_VLL",
        "EM_P3_RY",
        "EM_P3_YB",
        "EM_P3_RB",
        "EM_P3_VN",
        "EM_P3_RN",
        "EM_P3_YN",
        "EM_P3_BN",
        "EM_P3_AVG_I",
        "EM_P3_R_I",
        "EM_P3_Y_I",
        "EM_P3_B_I",
        "EM_P3_F",
        "EM_P3_RH",
        "PRESSURE",
        "BATTERY_VOLTAGE",
        "BATTERY_ACTUAL_VOLTAGE",
        "BATTERY_DINT_SLV",
        "BATTERY_REAL_SLV",
        "BATTERY_VLG_SLV",
        "PRSSURE_BAR_DINT",
        "VOLTAGE_DINT",
        "VALVE_1_TIME",
        "VALVE_2_TIME",
        "VALVE_3_TIME",
        "PRESSURE_TRANSMITTER_TIME",
        "COUNT_MOVE_HRT BIT",
        "ADD_LORA",
        "TIME_DELAY_OFF_P1",
        "TIME_DELAY_OFF_P2",
        "TIME_DELAY_OFF_P3",
        "LORA_FAULT_TIME",
        "VALVE_OPEN_DELAY",
        "PRESSURE_TRASMITTER_DELAY",
        "START_SET",
        "STOP_SET",
        "LORA_DELAY",
        "LORA_FAULT_DELAY",
        "PUMP_OFF_TIME_SET",
        "LVL_SCL_HI",
        "LVL_SCL_LOW",
        "PER_SCL_HI",
        "PER_SCL_LOW",
        "SCAN_RATE_SLAVE",    
        "LOW_PRESSURE_SET",  
        "HIGH_PRESSURE_SET",
        "PRESURE_TRANSMITTER",
        "RTC_WEEK",
        "RTC_SEC",
        "RTC_MIN",
        "RTC_HOUR",
        "RTC_DAY",
        "RTC_MONTH",
        "RTC_YEAR",
        "RTC_CENTURY",
    };
    
    size_t sizeOfHoldings = sizeof(keysHoldings) / sizeof(keysHoldings[0]);
    float valuesHoldings[sizeOfHoldings];
    
    for (size_t i = 0; i < sizeOfHoldings; i++)
    {   
       if(i < 60 || i == 83 || i == 84){
            float val = master_read_holding_register_float_test(sizeOfCoil + i); 
            valuesHoldings[i] = val;
            if( i == 0 || i == 2 || i == 20 || i == 36 || i == 52){
                val = master_read_holding_register(sizeOfCoil + i);
                valuesHoldings[i] = val;
            }
            if(i == 4){
                uint32_t temp = master_read_holding_register_32U(sizeOfCoil + i);
                valuesHoldings[i] = temp/100000.0;
            }
       }else{
             float val = master_read_holding_register(sizeOfCoil + i); 
             valuesHoldings[i] = val;
       }    
      
    }
    // Add key-value pairs to the "values" object
    for (size_t i = 0; i < sizeOfCoil; ++i)
    {
        cJSON_AddBoolToObject(root, keysCoil[i], valuesCoil[i]);
    }
    for (size_t i = sizeOfCoil; i < sizeOfHoldings + sizeOfCoil; ++i)
    {
        cJSON_AddNumberToObject(root, keysHoldings[i - sizeOfCoil], valuesHoldings[i - sizeOfCoil]);
    } 
    telemetry_size = sizeOfCoil + sizeOfHoldings;

    cJSON_AddBoolToObject(root, "isFault", is_fault);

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

void attribute_json()
{
    
    cJSON *root = cJSON_CreateObject();
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }

    char *settings_coils[] = {
        "HMI_START_P1",
        "HMI_STOP_P1",
        "HMI_START_P2",
        "HMI_STOP_P2",
        "HMI_START_P3",
        "HMI_STOP_P3",
        "WRITE_PLC_SLAVE",
        "LORA_RESET",
    };
    size_t sizeOfCoil = sizeof(settings_coils) / sizeof(settings_coils[0]);
    bool valuesCoil[sizeOfCoil];
   
    for (size_t i = 0; i < sizeOfCoil; i++)
    {
        valuesCoil[i] = master_read_coil(telemetry_size + i);
        // checking pump operating coils if on then off them....
        if(valuesCoil[0] == 1) master_write_coil(telemetry_size + i, 0);
        if(valuesCoil[1] == 1) master_write_coil(telemetry_size + i, 0);
        if(valuesCoil[2] == 1) master_write_coil(telemetry_size + i, 0);
        if(valuesCoil[3] == 1) master_write_coil(telemetry_size + i, 0);
        if(valuesCoil[4] == 1) master_write_coil(telemetry_size + i, 0);
        if(valuesCoil[5] == 1) master_write_coil(telemetry_size + i, 0);
        if(valuesCoil[6] == 1) master_write_coil(telemetry_size + i, 0);
        if(valuesCoil[7] == 1) master_write_coil(telemetry_size + i, 0);
    }
    for (size_t i = 0; i < sizeOfCoil; ++i)
    {   
        cJSON_AddBoolToObject(root, settings_coils[i], valuesCoil[i]);
    }
    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        printf("JSON_DATA attribute %s\n", json_string);
        attribute_publish(json_string);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");
    }   
    cJSON_Delete(root);
}

void fault_check()
{
    for (int i = 0; i < 18; i++) {
        coil_states[i] = master_read_coil(i) ? '1' : '0';
        vTaskDelay(10 / portTICK_PERIOD_MS);
    }
    coil_states[18] = '\0';

    ESP_LOGI(TAG, "Free heap after coil read: %ld bytes", esp_get_free_heap_size()); // After coil reads

    if (strcmp(coil_states, previous_states) != 0) { // Strings are different
        if (strcmp(coil_states, "000000000000000000") != 0) {    // Not all coils are low
            is_fault = true;
            cJSON *root = cJSON_CreateObject();
            if (!root) {
                ESP_LOGE(TAG, "Failed to create JSON object");
                return;
            }

            char *keysCoil[] = {
                "TRANSMITTER_ERROR", "POWER_STATUS_SLAVE_PLC", "Pump_1_ON", "Pump_1_TRIP",
                "Pump_2_ON", "Pump_2_TRIP", "Pump_3_ON", "Pump_3_TRIP", "AUTO_MANUAL",
                "VALVE_1_OPN_CLS", "VALVE_2_OPN_CLS", "VALVE_3_OPN_CLS", "LOW_PRESSURE",
                "HIGH_PRESSURE", "LORA_FAULT", "currP1", "currP2", "currP3"
            };
            
            size_t sizeOfCoil = sizeof(keysCoil) / sizeof(keysCoil[0]);
            bool valuesCoil[sizeOfCoil];
            for (size_t i = 0; i < sizeOfCoil; i++) {
                valuesCoil[i] = master_read_coil(i);
            }  

            ESP_LOGI(TAG, "Free heap before JSON build: %ld bytes", esp_get_free_heap_size()); // Before JSON

            for (size_t i = 0; i < sizeOfCoil; ++i) {
                cJSON_AddBoolToObject(root, keysCoil[i], valuesCoil[i]);
            }
            cJSON_AddBoolToObject(root, "isFault", is_fault);
            cJSON_AddStringToObject(root, "faultMessage", coil_states);
            cJSON_AddStringToObject(root, "previousStates", previous_states);

            char *json_string = cJSON_Print(root);
            if (json_string) {
                telemetry_publish(json_string); 
            } else {
                ESP_LOGE(TAG, "Failed to create JSON string");
            }
            cJSON_Delete(root);

            ESP_LOGI(TAG, "Free heap after JSON publish: %ld bytes", esp_get_free_heap_size()); // After publish
        } else {
            is_fault = false;
        }
    }
    strncpy(previous_states, coil_states, sizeof(previous_states) - 1);
    previous_states[sizeof(previous_states) - 1] = '\0'; 
}




