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
static const char *TAG = "json";

// Add missing declarations
extern const mb_parameter_descriptor_t device_parameters[];
extern const uint16_t num_device_parameters;

// Define missing CID constants
#define CID_INPUT_0          0
#define CID_HOLD_DATA_0      100

// Volatile string to hold the current coil states
volatile char coil_states[] = "0000000"; // 6 coils + null terminator

volatile bool is_fault = true; // Flag to indicate a fault
// Previous string to compare coil states
static char previous_states[] = "0000000";

uint32_t preTemp = 0;
uint16_t ug = 0 , oh = 0, preUG = 0, preOH = 0;
static uint8_t telemetry_size = 0;
volatile int isP1On = 0;
volatile int isP2On = 0;
volatile int isP3On = 0;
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

void level_response()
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
    ug = master_read_input(30);
    oh = master_read_input(31);
    cJSON_AddNumberToObject(values,"DIP_UG_LVL", ug);
    cJSON_AddNumberToObject(values,"DIS_OH_LVL", oh);
    preUG = ug;
    preOH = oh;

    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        printf("JSON_DATA in json file %s\n", json_string);
        telemetry_publish(json_string);
        free(json_string);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");
    }
    cJSON_Delete(root);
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
        telemetry_publish(json_string);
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
        telemetry_publish(json_string);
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
        telemetry_publish(json_string);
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
        telemetry_publish(json_string);
        free(json_string);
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
    if (!values)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        cJSON_Delete(root);
        return;
    }
    cJSON_AddNumberToObject(root, "ts", timestamp);
    cJSON_AddItemToObject(root, "values", values);

    char *keysCoil[] = {
        "POWER_ON-OFF_INDI",
        "BOR_PUM_ON_OFF_INDI",
        "BOR_PUMP_TRIP_INDI",
        "UG_PUMP_INDI",
        "UG_PUMP_TRIP_INDI",
        "UG_SEN_FAU_INDI",
        "OH_SEN_FAU_INDI",
        "O_STR_CMD_PLS", 
        "O_STP_CMD_PLS",
        "BOR_PUMP_A_M_SWT",
        "UG_PUMP_A_M_SWT",
        "O_STR_CMD-PLS",
        "OFF_STP_CMD_PLS",
        "PLS_RTC_SET",
        "MOV_TME-1_SET_SWT",
        "CHK1",
        "MOV_TME-2_SET_SWT",
        "CHK_ON_OFF",
        "MOV_TME-3_SET_SWT",
        "MOV-3_CHK",
        "MOV_TME-4_SET_SWT",
        "MOV-4_CHK",
        "BOE_TME-1_SET_SWT",
        "BOR_TIM-1-CHK",
        "BOR_TIM-2_SET-SWT",
        "BOR_TME-2_CHK",
        "VALVE-STS_ON-OFF_INDI",
        "valve-am",
        "valve-open",
        "valve-close",

    };
    char *keysInput[] =
        {
            "DIP_UG_LVL",
            "DIS_OH_LVL",
            "TDS_SEN_DIS",
            "RTC_DATE",
            "RTC_TIME",
            "RTC_DD",
            "RTC_D_MM",
            "RTC_D_YY",
            "RTC_T_HH",
            "RTC_T_MM",
            "RTC_T_SS",

        };
    char *keysHoldings_16[] = {
        "FLW_SEN_DISP",
        "BOR_PUMP_SET_START",
        "BOR_PUMP_SET_STOP",
        "UG_PUMP_PNT_START",
        "UG_PUMP_PNT_STOP",
        "TME_D_STS_TDS-SEN",
        "sch_1_hr_start",
        "sch_1_min_start",
        "sch_1_sec_start",
        "sch_1_hr_end",
        "sch_1_min_end",
        "sch_1_sec_end",
        "sch_2_hr_start",
        "sch_2_min_start",
        "sch_2_sec_start",
        "sch_2_hr_end",
        "sch_2_min_end",
        "sch_2_sec_end",
        "sch_3_hr_start",
        "sch_3_min_start",
        "sch_3_sec_start",
        "sch_3_hr_end",
        "sch_3_min_end",
        "sch_3_sec_end",
        "sch_4_hr_start",
        "sch_4_min_start",
        "sch_4_sec_start",
        "sch_4_hr_end",
        "sch_4_min_end",
        "sch_4_sec_end",
        "sch_bp_1_hr_start",
        "sch_bp_1_min_start",
        "sch_bp_1_sec_start",
        "sch_bp_1_hr_end",
        "sch_bp_1_min_end",
        "sch_bp_1_sec_end",
        "sch_bp_2_hr_start",
        "sch_bp_2_min_start",
        "sch_bp_2_sec_start",
        "sch_bp_2_hr_end",
        "sch_bp_2_min_end",
        "sch_bp_2_sec_end",
        "SET_T_HH",
        "SET_T_MM",
        "SET_T_SS",
        "SET_D_DD",
        "SET_D_MM",
        "SET_D_YY",
        "CUMMULATIVE_HSB",
    };

    size_t sizeOfCoil = sizeof(keysCoil) / sizeof(keysCoil[0]);
    bool valuesCoil[sizeOfCoil];

    size_t sizepofinput = sizeof(keysInput) / sizeof(keysInput[0]);
    float valuepofinput[sizepofinput];

    size_t sizeOfHoldings_16 = sizeof(keysHoldings_16) / sizeof(keysHoldings_16[0]);
    float valuesHoldings_16[sizeOfHoldings_16];

    for (size_t i = 0; i < sizeOfCoil; i++)
    {
        valuesCoil[i] = master_read_coil(i);
    }

    for (size_t i = 0; i < sizepofinput; i++)
    {
        float val = master_read_input(CID_INPUT_0 + i);
        valuepofinput[i] = val;
    }

    for (size_t i = 0; i < sizeOfHoldings_16; i++)
    {
        float val = master_read_holding_register(CID_HOLD_DATA_0 + i);
        valuesHoldings_16[i] = val;
    }
    float flowRate = master_read_holding_register_float_test(42);
    valuesHoldings_16[0] = flowRate;

    uint32_t totalizer = master_read_holding_register_32U(90);

    valuesHoldings_16[sizeOfHoldings_16 - 1] = (float)totalizer;
    // Add key-value pairs to the "values" object
    for (size_t i = 0; i < sizeOfCoil; i++)
    {
        cJSON_AddBoolToObject(values, keysCoil[i], valuesCoil[i]);
    }
    for (size_t i = 0; i < sizeOfHoldings_16; i++)
    {
        cJSON_AddNumberToObject(values, keysHoldings_16[i], valuesHoldings_16[i]);
    }
    for(size_t i = 0; i < sizepofinput; i++){
        cJSON_AddNumberToObject(values, keysInput[i], valuepofinput[i]);
    }
    
    telemetry_size = sizeOfCoil + sizeOfHoldings_16;

    cJSON_AddBoolToObject(values, "isFault", is_fault);

    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        if (!mqtt_connected)
        {
            char filename[32]; // Increased size to accommodate full uint64_t
            snprintf(filename, sizeof(filename), "tel_%lld.json", timestamp);
            printf("filename %s\n", filename);
            create_file(filename, json_string);
        }
        else
        {
            printf("JSON_DATA in json file %s\n", json_string);
            telemetry_publish(json_string);
        }
        free(json_string);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");
    }
    ESP_LOGI(TAG, "After freeing, Free Heap: %" PRIu32 "\n", esp_get_free_heap_size());
    log_heap_info("after processing");
    cJSON_Delete(root);
}

bool fault_check()
{
    // Read coil states once
    for (int i = 0; i < 6; i++)
    {
        coil_states[i] = master_read_coil(i) ? '1' : '0';
    }
    coil_states[6] = master_read_coil(26) ? '1' : '0'; 

    ESP_LOGI(TAG, "Free heap after coil read: %ld bytes", esp_get_free_heap_size());

    ug = master_read_input(30);
    oh = master_read_input(31);
    if( ug != preUG || oh != preOH)
    {
        level_response();
    }

    if (strcmp((const char*)coil_states, (const char*)previous_states) != 0)
    { // Change detected
        cJSON *root = cJSON_CreateObject();
        if (!root)
        {
            ESP_LOGE(TAG, "Failed to create JSON object");
            return false;
        }

        // Define Modbus Coil Names
        const char *keysCoil[] = {
            "POWER_ON-OFF_INDI",
            "BOR_PUM_ON_OFF_INDI",
            "BOR_PUMP_TRIP_INDI",
            "UG_PUMP_INDI",
            "UG_PUMP_TRIP_INDI",
            "OH_SEN_FAU_INDI",
            "VALVE-STS_ON-OFF_INDI",
        };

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

        size_t sizeOfCoil = sizeof(keysCoil) / sizeof(keysCoil[0]);
        bool valuesCoil[sizeOfCoil];

        // Read coils only once
        for (size_t i = 0; i < sizeOfCoil; i++)
        {
            valuesCoil[i] = (coil_states[i] == '1'); // Use stored values
        }

        // Add data to JSON object
        for (size_t i = 0; i < sizeOfCoil; ++i)
        {
            cJSON_AddBoolToObject(values, keysCoil[i], valuesCoil[i]);
        }
        cJSON_AddBoolToObject(values, "isFault", is_fault);
        // Fixed: Cast volatile char* to const char*
        cJSON_AddStringToObject(values, "faultMessage", (const char*)coil_states);
        cJSON_AddStringToObject(values, "previousStates", (const char*)previous_states);
        ug = master_read_input(30);
        oh = master_read_input(31);
        cJSON_AddNumberToObject(values,"DIP_UG_LVL", ug);
        cJSON_AddNumberToObject(values,"DIS_OH_LVL", oh);
        preUG = ug;
        preOH = oh;
        
        // Generate JSON string
        char *json_str = cJSON_PrintUnformatted(root);
        if (json_str)
        {
            telemetry_publish(json_str);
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