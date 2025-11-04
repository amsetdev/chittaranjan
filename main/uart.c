#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "esp_task_wdt.h"
#include "esp_system.h"
#include "esp_partition.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "protocol_examples_common.h"
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include <sys/param.h>
#include "cJSON.h"
#include "esp_modbus_master.h"
#include "modbus_params.h"
#include "uart.h"
#include "modbus.h"
#include "mqtt.h"
static const char *TAG = "uart_events";

// Changed from UART_NUM_1 to UART_NUM_0
#define EX_UART_NUM UART_NUM_0
#define PATTERN_CHR_NUM (10) /*!< Set the number of consecutive and identical characters received by receiver which defines a UART pattern*/
// Changed pins from 16,17 to 1,3 for UART0
#define UART_TX_PIN 1
#define UART_RX_PIN 3

#define BUF_SIZE (10240)
#define RD_BUF_SIZE (BUF_SIZE)
#define JSON_BUF_SIZE 10240
static QueueHandle_t uart0_queue;

char *combined_data = NULL;
size_t combined_len = 0;
mb_parameter_descriptor_t *device_parameters = NULL;
own_mb_parameter_descriptor_t *device_parameters_copy = NULL;
own_mb_parameter_descriptor_t *own_device_parameters = NULL;
static uint8_t holding_counter = 0;
static uint8_t input_counter = 0;
static uint8_t coil_counter = 0;
static uint8_t mb_slave_addr = 1;
uint16_t num_device_parameters;
volatile bool exit_task = false;

cJSON *item, *label, *register_type, *address, *unit, *data, *slave_id, *holdings, *inputs;
uint8_t holding_arr[3] = {0}; // Initialize to zero
uint8_t input_arr[3] = {0};   // Initialize to zero
uint8_t coils_num = 0;        // Initialize to zero
// static MyParameters_t ucParameterToPass;  // Static ensures persistence

// Function to save WiFi credentials to NVS
esp_err_t save_wifi_credentials(const char* ssid, const char* password) {
    nvs_handle_t my_handle;
    esp_err_t err;
    
    // Open NVS namespace for WiFi credentials
    err = nvs_open("wifi_creds", NVS_READWRITE, &my_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS for WiFi credentials: %s", esp_err_to_name(err));
        return err;
    }
    
    // Save SSID
    err = nvs_set_str(my_handle, "ssid", ssid);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error saving SSID: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    // Save Password
    err = nvs_set_str(my_handle, "password", password);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error saving password: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    // Commit changes
    err = nvs_commit(my_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error committing WiFi credentials: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    nvs_close(my_handle);
    ESP_LOGI(TAG, "WiFi credentials saved successfully: SSID='%s', Password length: %d", ssid, strlen(password));
    return ESP_OK;
}

esp_err_t store_device_parameters(const char *namespace, const char *key, own_mb_parameter_descriptor_t *params, size_t count) {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open(namespace, NVS_READWRITE, &my_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS namespace: %s", esp_err_to_name(err));
        return err;
    }
    
    // Store device parameters
    err = nvs_set_blob(my_handle, key, params, count * sizeof(own_mb_parameter_descriptor_t));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error storing device parameters blob: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    // Store coils_num
    err = nvs_set_u8(my_handle, "coils_num", coils_num);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error storing coils_num: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    // Store holding_arr
    err = nvs_set_blob(my_handle, "holding", holding_arr, 3 * sizeof(uint8_t));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error storing holding_arr: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    // Store input_arr
    err = nvs_set_blob(my_handle, "input", input_arr, 3 * sizeof(uint8_t));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error storing input_arr: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    // Set the flag to indicate that data is stored
    uint8_t flag = 1;
    err = nvs_set_u8(my_handle, "flag", flag);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error storing flag: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    // Commit all changes
    err = nvs_commit(my_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error committing NVS: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    nvs_close(my_handle);
    ESP_LOGI(TAG, "Device parameters stored successfully in NVS");
    return ESP_OK;
}

esp_err_t load_device_parameters(const char *namespace, const char *key, own_mb_parameter_descriptor_t **params, uint16_t *num_device_parameters) {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open(namespace, NVS_READWRITE, &my_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS namespace: %s", esp_err_to_name(err));
        return err;
    }
    
    // Check if data exists
    uint8_t flag;
    err = nvs_get_u8(my_handle, "flag", &flag);
    if (err != ESP_OK || flag != 1) {
        ESP_LOGE(TAG, "No valid data found in NVS: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return ESP_ERR_NVS_NOT_FOUND;
    }
    
    // Get device parameters size
    size_t required_size = 0;
    err = nvs_get_blob(my_handle, key, NULL, &required_size);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error getting device parameters size: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    *num_device_parameters = required_size / sizeof(own_mb_parameter_descriptor_t);
    *params = (own_mb_parameter_descriptor_t *)malloc(required_size);
    if (*params == NULL) {
        ESP_LOGE(TAG, "Memory allocation failed for device parameters");
        nvs_close(my_handle);
        return ESP_ERR_NO_MEM;
    }
    
    // Read device parameters
    err = nvs_get_blob(my_handle, key, *params, &required_size);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read device parameters: %s", esp_err_to_name(err));
        free(*params);
        *params = NULL;
        nvs_close(my_handle);
        return err;
    }
    
    // Read holding_arr
    size_t holding_size = 3 * sizeof(uint8_t);
    err = nvs_get_blob(my_handle, "holding", holding_arr, &holding_size);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read holding_arr: %s", esp_err_to_name(err));
        free(*params);
        *params = NULL;
        nvs_close(my_handle);
        return err;
    }

    // Read input_arr
    size_t input_size = 3 * sizeof(uint8_t);
    err = nvs_get_blob(my_handle, "input", input_arr, &input_size);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read input_arr: %s", esp_err_to_name(err));
        free(*params);
        *params = NULL;
        nvs_close(my_handle);
        return err;
    }

    // Read coils_num
    err = nvs_get_u8(my_handle, "coils_num", &coils_num);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read coils_num: %s", esp_err_to_name(err));
        free(*params);
        *params = NULL;
        nvs_close(my_handle);
        return err;
    }
    
    // Debug prints
    ESP_LOGI(TAG, "holding_arr loaded: %d, %d, %d", holding_arr[0], holding_arr[1], holding_arr[2]);
    ESP_LOGI(TAG, "input_arr loaded: %d, %d, %d", input_arr[0], input_arr[1], input_arr[2]);
    ESP_LOGI(TAG, "coils_num loaded: %d", coils_num);
    ESP_LOGI(TAG, "num_device_parameters loaded: %d", *num_device_parameters);
    
    nvs_close(my_handle);
    return ESP_OK;
}

bool is_data_stored() {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open("storage", NVS_READWRITE, &my_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS in is_data_stored: %s", esp_err_to_name(err));
        return false;
    }

    uint8_t flag;
    err = nvs_get_u8(my_handle, "flag", &flag);
    if (err != ESP_OK) {
        ESP_LOGI(TAG, "Data not present in NVS: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return false;
    }
    
    nvs_close(my_handle);
    ESP_LOGI(TAG, "Data stored flag: %d", flag);
    return (flag > 0);
}

void modbus_call(void *pvParameters)
{   
    ESP_LOGI(TAG, "modbus_call() started");
    while (1)
    {
        cJSON *values_object = cJSON_CreateObject();
        
        // readings coils
        ESP_LOGI(TAG, "coils_num: %d", coils_num);
        for(size_t i = 0; i < coils_num; i++)
        {
            ESP_LOGI(TAG, "Reading data for CID: %d", device_parameters[i].cid);
            int cid = device_parameters[i].cid;
            float value = master_read_coil(cid);
            ESP_LOGI(TAG, "Value: %f", value);

            // Add to values object instead of publishing immediately
            const char *param_name = device_parameters[i].param_key;
            cJSON_AddNumberToObject(values_object, param_name, value);

            vTaskDelay(pdMS_TO_TICKS(1000)); // Delay for 1 second
        }
        
        ESP_LOGI(TAG, "holding_arr[0]: %d", holding_arr[0]);
        // readings holding registers ints
        for(size_t i = coils_num; i < coils_num + holding_arr[0]; i++)
        {
            ESP_LOGI(TAG, "Reading data for CID: %d", device_parameters[i].cid);
            int cid = device_parameters[i].cid;
            float value = master_read_holding_register(cid);
            ESP_LOGI(TAG, "Value: %f", value);

            const char *param_name = device_parameters[i].param_key;
            cJSON_AddNumberToObject(values_object, param_name, value);

            vTaskDelay(pdMS_TO_TICKS(1000)); // Delay for 1 second
        }
        
        // readings holding registers floats
        ESP_LOGI(TAG, "holding_arr[1]: %d", holding_arr[1]);
        for(size_t i = coils_num + holding_arr[0]; i < coils_num + holding_arr[0] + holding_arr[1]; i++)
        {
            ESP_LOGI(TAG, "Reading data for CID: %d", device_parameters[i].cid);
            int cid = device_parameters[i].cid;
            float value = master_read_holding_register_float(cid);
            ESP_LOGI(TAG, "Value: %f", value);

            const char *param_name = device_parameters[i].param_key;
            cJSON_AddNumberToObject(values_object, param_name, value);

            vTaskDelay(pdMS_TO_TICKS(1000)); // Delay for 1 second
        }
        
        // readings holding registers double ints
        ESP_LOGI(TAG, "holding_arr[2]: %d", holding_arr[2]);
        for(size_t i = coils_num + holding_arr[0] + holding_arr[1]; i < coils_num + holding_arr[0] + holding_arr[1] + holding_arr[2]; i++)
        {
            ESP_LOGI(TAG, "Reading data for CID: %d", device_parameters[i].cid);
            int cid = device_parameters[i].cid;
            float value = master_read_holding_register(cid);
            ESP_LOGI(TAG, "Value: %f", value);

            const char *param_name = device_parameters[i].param_key;
            cJSON_AddNumberToObject(values_object, param_name, value);

            vTaskDelay(pdMS_TO_TICKS(1000)); // Delay for 1 second
        }
        
        // readings input registers ints
        ESP_LOGI(TAG, "input_arr[0]: %d", input_arr[0]);
        for(size_t i = coils_num + holding_arr[0] + holding_arr[1] + holding_arr[2]; 
            i < coils_num + holding_arr[0] + holding_arr[1] + holding_arr[2] + input_arr[0]; i++)
        {
            ESP_LOGI(TAG, "Reading data for CID: %d", device_parameters[i].cid);
            int cid = device_parameters[i].cid;
            float value = master_read_holding_register(cid);
            ESP_LOGI(TAG, "Value: %f", value);

            const char *param_name = device_parameters[i].param_key;
            cJSON_AddNumberToObject(values_object, param_name, value);

            vTaskDelay(pdMS_TO_TICKS(1000)); // Delay for 1 second
        }
        
        // readings input registers floats
        ESP_LOGI(TAG, "input_arr[1]: %d", input_arr[1]);
        for(size_t i = coils_num + holding_arr[0] + holding_arr[1] + holding_arr[2] + input_arr[0]; 
            i < coils_num + holding_arr[0] + holding_arr[1] + holding_arr[2] + input_arr[0] + input_arr[1]; i++)
        {
            ESP_LOGI(TAG, "Reading data for CID: %d", device_parameters[i].cid);
            int cid = device_parameters[i].cid;
            float value = master_read_holding_register_float(cid);
            ESP_LOGI(TAG, "Value: %f", value);

            const char *param_name = device_parameters[i].param_key;
            cJSON_AddNumberToObject(values_object, param_name, value);

            vTaskDelay(pdMS_TO_TICKS(1000)); // Delay for 1 second
        }
        
        // readings input registers double ints
        ESP_LOGI(TAG, "input_arr[2]: %d", input_arr[2]);
        for(size_t i = coils_num + holding_arr[0] + holding_arr[1] + holding_arr[2] + input_arr[0] + input_arr[1]; 
            i < coils_num + holding_arr[0] + holding_arr[1] + holding_arr[2] + input_arr[0] + input_arr[1] + input_arr[2]; i++)
        {
            ESP_LOGI(TAG, "Reading data for CID: %d", device_parameters[i].cid);
            int cid = device_parameters[i].cid;
            float value = master_read_holding_register(cid);
            ESP_LOGI(TAG, "Value: %f", value);

            const char *param_name = device_parameters[i].param_key;
            cJSON_AddNumberToObject(values_object, param_name, value);

            vTaskDelay(pdMS_TO_TICKS(1000)); // Delay for 1 second
        }
        
        // Publish all collected data at once
        mqtt_publish_all_modbus_data(values_object);
        
        vTaskDelay(pdMS_TO_TICKS(1000)); // Delay before next full cycle
    } 
    ESP_LOGI(TAG, "modbus_call() exited");
}

void uart_deinit(void)
{
    ESP_LOGI(TAG, "uart_deinit() called");

    if (combined_data == NULL)
    {   
        ESP_LOGI(TAG, "combined_data is NULL");
    }

    // Delete UART driver
    esp_err_t err = uart_driver_delete(EX_UART_NUM);
    if (err == ESP_OK)
    {
        ESP_LOGI("Deinit", "UART%d deinitialized successfully", EX_UART_NUM);
    }
    else
    {
        ESP_LOGE("Deinit", "Failed to deinitialize UART%d, error: %d", EX_UART_NUM, err);
    } 
}

static inline mb_param_type_t register_type_fun(char *type)
{
    if (strcmp(type, "MB_PARAM_HOLDING") == 0)
    {
        return MB_PARAM_HOLDING;
    }
    else if (strcmp(type, "MB_PARAM_INPUT") == 0)
    {
        return MB_PARAM_INPUT;
    }
    else if (strcmp(type, "MB_PARAM_COIL") == 0)
    {
        return MB_PARAM_COIL;
    }
    else if (strcmp(type, "MB_PARAM_DISCRETE") == 0)
    {
        return MB_PARAM_DISCRETE;
    }
    else if (strcmp(type, "MB_PARAM_COUNT") == 0)
    {
        return MB_PARAM_COUNT;
    }
    else
    {
        return MB_PARAM_UNKNOWN;
    }
}

static inline const char *register_offset(const char *type, uint8_t holding_counter, uint8_t input_counter)
{
    static char result[32]; // Static buffer to hold the result (must be large enough)

    if (strcmp(type, "MB_PARAM_HOLDING") == 0)
    {
        snprintf(result, sizeof(result), "holding_data%d", holding_counter - 1);
        return result;
    }
    else if (strcmp(type, "MB_PARAM_INPUT") == 0)
    {
        snprintf(result, sizeof(result), "input_data%d", input_counter - 1);
        return result;
    }
    else
    {
        return NULL;
    }
}

static inline mb_descr_type_t param_type(const char *type){
    if (strcmp(type, "MB_PARAM_HOLDING") == 0)
    {
        return PARAM_TYPE_FLOAT;
    }
    else if (strcmp(type, "MB_PARAM_INPUT") == 0)
    {
        return PARAM_TYPE_FLOAT;
    }
    else if (strcmp(type, "MB_PARAM_COIL") == 0)
    {
        return PARAM_TYPE_U8;
    }
    else if (strcmp(type, "MB_PARAM_DISCRETE") == 0)
    {
        return PARAM_TYPE_U8;
    }
    return 0;
}

static inline int param_size(const char *type){
    if (strcmp(type, "MB_PARAM_HOLDING") == 0)
    {
        return 4;
    }
    else if (strcmp(type, "MB_PARAM_INPUT") == 0)
    {
        return 4;
    }
    else if (strcmp(type, "MB_PARAM_COIL") == 0)
    {
        return 1;
    }
    else if (strcmp(type, "MB_PARAM_DISCRETE") == 0)
    {
        return 1;
    }
    return 0;
}

static inline int register_size(char *type)
{
    if (strcmp(type, "MB_PARAM_HOLDING") == 0)
    {
        return 2;
    }
    else if (strcmp(type, "MB_PARAM_INPUT") == 0)
    {
        return 2;
    }
    else if (strcmp(type, "MB_PARAM_COIL") == 0)
    {
        return 1;
    }
    else if (strcmp(type, "MB_PARAM_DISCRETE") == 0)
    {
        return 1;
    }
    else if (strcmp(type, "MB_PARAM_COUNT") == 0)
    {
        return 1;
    }
    else if (strcmp(type, "MB_PARAM_UNKNOWN") == 0)
    {
        return 2;
    }
    else
    {
        return -1;
    }
} 

static inline mb_param_perms_t acces(){
    return PAR_PERMS_READ_WRITE_TRIGGER;
}

static inline uint16_t params_offset(char* type,uint8_t holding_counter,uint8_t input_counter,uint8_t coil_counter){
    ESP_LOGI("Params Offset", "Params Offset called.........................................................");
    if(strcmp(type, "MB_PARAM_HOLDING") == 0){
        ESP_LOGI(TAG, "Holding Counter: %d", holding_counter);
        uint16_t offset = offsetof(holding_reg_params_t1, holding_data0) + (holding_counter * sizeof(float));
        ESP_LOGI(TAG, "Offset: %d", offset);
        return offsetof(holding_reg_params_t1, holding_data0) + (holding_counter * sizeof(float));
    }
    if(strcmp(type, "MB_PARAM_INPUT") == 0){
        return offsetof(input_reg_params_t, input_data0) + (input_counter * sizeof(float));
    }
    if(strcmp(type, "MB_PARAM_COIL") == 0){
        ESP_LOGI(TAG, "Coil Counter: %d", coil_counter);
        return 0;
    }
    return 0;
}

static void store_nvs()
{
    ESP_LOGI(TAG, "store_nvs() called");
    
    if (combined_data == NULL) {
        ESP_LOGE(TAG, "No combined data to process");
        return;
    }
    
    // ESP_LOGI(TAG, "Combined Data: %s", combined_data);
    cJSON *root = cJSON_Parse(combined_data);
    free(combined_data);
    combined_data = NULL;
    
    if (root == NULL)
    {
        ESP_LOGE(TAG, "Error parsing JSON in root");
        return;
    } 
    
    mb_slave_addr = cJSON_GetObjectItem(root, "slave_id")->valueint;
    ESP_LOGI(TAG, "Slave address: %d", mb_slave_addr);
    
    data = cJSON_GetObjectItem(root, "data");
    holdings = cJSON_GetObjectItem(root, "holdings");
    inputs = cJSON_GetObjectItem(root, "inputs");
    coils_num = cJSON_GetObjectItem(root, "coils")->valueint;
    
    if (holdings == NULL || inputs == NULL)
    {
        ESP_LOGE(TAG, "Error parsing JSON in coils, holdings or inputs");
        cJSON_Delete(root);
        return;
    };

    holding_arr[0] = cJSON_GetObjectItem(holdings, "ints")->valueint;
    holding_arr[1] = cJSON_GetObjectItem(holdings, "floats")->valueint;
    holding_arr[2] = cJSON_GetObjectItem(holdings, "double_ints")->valueint;

    input_arr[0] = cJSON_GetObjectItem(inputs, "ints")->valueint;
    input_arr[1] = cJSON_GetObjectItem(inputs, "floats")->valueint;
    input_arr[2] = cJSON_GetObjectItem(inputs, "double_ints")->valueint;

    // Extract and save WiFi credentials
    cJSON *wifi = cJSON_GetObjectItem(root, "wifi");
    if (wifi != NULL) {
        cJSON *ssid_json = cJSON_GetObjectItem(wifi, "ssid");
        cJSON *password_json = cJSON_GetObjectItem(wifi, "password");
        
        if (ssid_json != NULL && password_json != NULL && 
            cJSON_IsString(ssid_json) && cJSON_IsString(password_json)) {
            
            const char *ssid = ssid_json->valuestring;
            const char *password = password_json->valuestring;
            
            ESP_LOGI(TAG, "Extracted WiFi credentials: SSID='%s', Password length: %d", 
                    ssid, strlen(password));
            
            // Save WiFi credentials to NVS
            esp_err_t wifi_save_err = save_wifi_credentials(ssid, password);
            if (wifi_save_err == ESP_OK) {
                ESP_LOGI(TAG, "WiFi credentials saved successfully to NVS");
            } else {
                ESP_LOGE(TAG, "Failed to save WiFi credentials: %s", esp_err_to_name(wifi_save_err));
            }
        } else {
            ESP_LOGE(TAG, "Invalid WiFi credentials in JSON");
        }
    } else {
        ESP_LOGW(TAG, "No WiFi credentials found in JSON");
    }

    if (data == NULL || !cJSON_IsArray(data))
    {
        ESP_LOGE(TAG, "Error parsing JSON in data");
        cJSON_Delete(root);
        return;
    }
    
    uint16_t n = cJSON_GetArraySize(data);
    device_parameters = (mb_parameter_descriptor_t *)malloc(n * sizeof(mb_parameter_descriptor_t));
    own_device_parameters = (own_mb_parameter_descriptor_t *)malloc(n * sizeof(own_mb_parameter_descriptor_t));
    
    if (device_parameters == NULL || own_device_parameters == NULL)
    {
        ESP_LOGE(TAG, "Memory allocation failed for device_parameters");
        cJSON_Delete(root);
        return;
    }
    
    // Reset counters
    holding_counter = 0;
    input_counter = 0;
    coil_counter = 0;
    
    for (size_t i = 0; i < n; i++)
    {
        item = cJSON_GetArrayItem(data, i);
        if (item == NULL || !cJSON_IsObject(item))
        {
            ESP_LOGE(TAG, "Error parsing JSON in item");
            cJSON_Delete(root);
            free(device_parameters);
            free(own_device_parameters);
            device_parameters = NULL;
            own_device_parameters = NULL;
            return;
        }
        
        label = cJSON_GetObjectItem(item, "Label");
        register_type = cJSON_GetObjectItem(item, "Register Type");
        address = cJSON_GetObjectItem(item, "Address");
        unit = cJSON_GetObjectItem(item, "Unit");
        
        if (label == NULL || !cJSON_IsString(label) ||
            register_type == NULL || !cJSON_IsString(register_type) ||
            address == NULL || !cJSON_IsNumber(address) ||
            unit == NULL || !cJSON_IsString(unit))
        {
            ESP_LOGE(TAG, "Error parsing JSON Check all fields are present in xlsx file");
            cJSON_Delete(root);
            free(device_parameters);
            free(own_device_parameters);
            device_parameters = NULL;
            own_device_parameters = NULL;
            return;
        }
        
        if (strcmp(register_type->valuestring, "MB_PARAM_HOLDING") == 0)
        {
            holding_counter++;           
        }
        if (strcmp(register_type->valuestring, "MB_PARAM_INPUT") == 0)
        {
            input_counter++;
        }
        if(strcmp(register_type->valuestring, "MB_PARAM_COIL") == 0){
            coil_counter++;
        }
        
        // Create an instance of the descriptor
        mb_parameter_descriptor_t param1 = {
            .cid = i,
            .param_key = label->valuestring,
            .param_units = unit->valuestring,
            .mb_slave_addr = mb_slave_addr,
            .mb_param_type = register_type_fun(register_type->valuestring),
            .mb_reg_start = address->valueint,
            .mb_size = register_size(register_type->valuestring), 
            .param_offset = params_offset(register_type->valuestring,holding_counter,input_counter,coil_counter),
            .param_type = param_type(register_type->valuestring),
            .param_size = param_size(register_type->valuestring),
            .param_opts = OPTS_NO_LIMIT,
            .access = acces(),
        };  
        device_parameters[i] = param1;
        
        own_mb_parameter_descriptor_t param2 = {
            .cid = i,
            .mb_slave_addr = mb_slave_addr,
            .mb_param_type = register_type_fun(register_type->valuestring),
            .mb_reg_start = address->valueint,
            .mb_size = register_size(register_type->valuestring), 
            .param_offset = params_offset(register_type->valuestring,holding_counter,input_counter,coil_counter),
            .param_type = param_type(register_type->valuestring),
            .param_size = param_size(register_type->valuestring),
            .param_opts = OPTS_NO_LIMIT,
            .access = acces(),
        };
        strncpy(param2.param_key, label->valuestring, sizeof(param2.param_key) - 1);
        param2.param_key[sizeof(param2.param_key) - 1] = '\0';
        strncpy(param2.param_units, unit->valuestring, sizeof(param2.param_units) - 1);
        param2.param_units[sizeof(param2.param_units) - 1] = '\0';
        own_device_parameters[i] = param2;
        
        vTaskDelay(pdMS_TO_TICKS(10)); // Delay for 10ms
        ESP_LOGI(TAG, "device_parameters[%d].cid: %d", i, device_parameters[i].cid);
    }
    
    cJSON_Delete(root);
    
    ESP_LOGI(TAG, "Coils: %d", coils_num);
    ESP_LOGI(TAG, "Holdings: %d, %d, %d", holding_arr[0], holding_arr[1], holding_arr[2]);
    ESP_LOGI(TAG, "Inputs: %d, %d, %d", input_arr[0], input_arr[1], input_arr[2]);
    
    num_device_parameters = n; 
    vTaskDelay(pdMS_TO_TICKS(30)); // Delay for 30ms
    
    ESP_LOGI(TAG, "Modbus initialization");
    ESP_ERROR_CHECK(master_init());
    vTaskDelay(pdMS_TO_TICKS(300)); // Delay for 300ms
    
    ESP_LOGI(TAG, "Number of parameters num_device_parameters: %d", num_device_parameters);
    xTaskCreate(modbus_call, "modbus_call", 4096, NULL, 10, NULL);
    vTaskDelay(pdMS_TO_TICKS(100)); // Delay for 100ms
    
    esp_err_t err = store_device_parameters("storage", "device_params", own_device_parameters, num_device_parameters);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error storing device parameters in NVS: %s", esp_err_to_name(err));
    } else {
        ESP_LOGI(TAG, "Device parameters stored successfully in NVS");
    }
    
    free(own_device_parameters);
    own_device_parameters = NULL;
    
    vTaskDelay(pdMS_TO_TICKS(1000)); // Delay for 1 second
    return;
}

inline static void handle_uart_data(uint8_t *data, size_t len)
{
    ESP_LOGI(TAG, "Free Heap Before: %" PRId32"", esp_get_free_heap_size());

    if (len > RD_BUF_SIZE) {
        ESP_LOGE(TAG, "UART buffer exceeded max limit!");
        return;
    }

    char *temp = (char *)realloc(combined_data, combined_len + len + 1);
    if (temp == NULL) {
        ESP_LOGE(TAG, "Memory allocation failed! Not enough heap.");
        return;
    }

    combined_data = temp;
    memcpy(combined_data + combined_len, data, len);
    combined_len += len;
    combined_data[combined_len] = '\0';  // Null-terminate

    ESP_LOGI(TAG, "Combined Data Length: %d", combined_len);
    vTaskDelay(pdMS_TO_TICKS(10));  // Small delay to allow other tasks to run
}

static void uart_event_task()
{
    uart_event_t event;
    size_t buffered_size;
    uint8_t *dtmp = (uint8_t *)malloc(RD_BUF_SIZE);
    for (;;)
    {
        // Waiting for UART event.
        if (xQueueReceive(uart0_queue, (void *)&event, (TickType_t)portMAX_DELAY))
        {
            memset(dtmp, 0, RD_BUF_SIZE);
            ESP_LOGI(TAG, "uart[%d] event:", EX_UART_NUM);
            switch (event.type)
            {
                case UART_DATA:
                ESP_LOGI(TAG, "[UART DATA]: %d", event.size);
            
                int len = uart_read_bytes(EX_UART_NUM, dtmp, event.size, portMAX_DELAY);
                // int len = uart_read_bytes(EX_UART_NUM, dtmp, event.size, 100 / portTICK_PERIOD_MS);
                
                if (len > 0)
                {
                    ESP_LOGI(TAG, "Received Data: %.*s", len, dtmp);
            
                    // Check for the presence of the terminator string "END"
                    const char *terminator = "END";
                    if (strstr((char *)dtmp, terminator) != NULL)
                    {
                        ESP_LOGI(TAG, "End of transmission detected.");
                        // Handle the complete data (excluding the terminator)
                        handle_uart_data(dtmp, len - strlen(terminator)); // Handle received data excluding "END"
                        exit_task = true;                                 // Set the flag to exit the loop
                    }
                    else
                    {
                        handle_uart_data(dtmp, len);
                    }
                }
                break;
            // Event of HW FIFO overflow detected
            case UART_FIFO_OVF:
                ESP_LOGI(TAG, "hw fifo overflow");
                // If fifo overflow happened, you should consider adding flow control for your application.
                // The ISR has already reset the rx FIFO,
                // As an example, we directly flush the rx buffer here in order to read more data.
                uart_flush_input(EX_UART_NUM);
                xQueueReset(uart0_queue);
                break;
            // Event of UART ring buffer full
            case UART_BUFFER_FULL:
                ESP_LOGI(TAG, "ring buffer full");
                // If buffer full happened, you should consider increasing your buffer size
                // As an example, we directly flush the rx buffer here in order to read more data.
                uart_flush_input(EX_UART_NUM);
                xQueueReset(uart0_queue);
                break;
            // Event of UART RX break detected
            case UART_BREAK:
                ESP_LOGI(TAG, "uart rx break");
                break;
            // Event of UART parity check error
            case UART_PARITY_ERR:
                ESP_LOGI(TAG, "uart parity error");
                break;
            // Event of UART frame error
            case UART_FRAME_ERR:
                ESP_LOGI(TAG, "uart frame error");
                break;
            // UART_PATTERN_DET
            case UART_PATTERN_DET:
                uart_get_buffered_data_len(EX_UART_NUM, &buffered_size);
                int pos = uart_pattern_pop_pos(EX_UART_NUM);
                ESP_LOGI(TAG, "[UART PATTERN DETECTED] pos: %d, buffered size: %d", pos, buffered_size);
                if (pos == -1)
                {
                    // There used to be a UART_PATTERN_DET event, but the pattern position queue is full so that it can not
                    // record the position. We should set a larger queue size.
                    // As an example, we directly flush the rx buffer here.
                    uart_flush_input(EX_UART_NUM);
                }
                else
                {
                    uart_read_bytes(EX_UART_NUM, dtmp, pos, 100 / portTICK_PERIOD_MS);
                    uint8_t pat[PATTERN_CHR_NUM + 1];
                    memset(pat, 0, sizeof(pat));
                    uart_read_bytes(EX_UART_NUM, pat, PATTERN_CHR_NUM, 100 / portTICK_PERIOD_MS);
                    ESP_LOGI(TAG, "read data: %s", dtmp);
                    ESP_LOGI(TAG, "read pat : %s", pat);
                }
                vTaskDelay(pdMS_TO_TICKS(100)); // Yield after processing each event
                break;
            // Others
            default:
                ESP_LOGI(TAG, "uart event type: %d", event.type);
                break;
            }
        }
        // Exit the loop if the flag is set
        if (exit_task)
        {
            ESP_LOGI(TAG, "Task exiting");
            free(dtmp);
            dtmp = NULL;
            uart_deinit();
            // save_device_parameters_to_nvs();
            // Call store_nvs and check the return status
            // Step 2: Wait before reinitializing
            vTaskDelay(pdMS_TO_TICKS(100)); 
            store_nvs();
            ESP_LOGI(TAG, "Task is about to be deleted");
            vTaskDelete(NULL);
            return;
        }
    }
    free(dtmp);
    dtmp = NULL;
    vTaskDelete(NULL);
    return;
}

void uart_init(void)
{
    /* Configure parameters of an UART driver,
     * communication pins and install the driver */
    uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    // Install UART driver, and get the queue.
    uart_driver_install(EX_UART_NUM, BUF_SIZE * 2, BUF_SIZE * 2, 20, &uart0_queue, 0);
    uart_param_config(EX_UART_NUM, &uart_config);

    // Set UART log level
    esp_log_level_set(TAG, ESP_LOG_INFO);
    // Set UART pins (using UART0 with pins 1 and 3)
    uart_set_pin(EX_UART_NUM, UART_TX_PIN, UART_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    combined_data = (char *)malloc(1); // Allocate memory at runtime
    if (combined_data == NULL)
    {
        // Handle allocation failure
        ESP_LOGE(TAG, "Memory allocation failed for combined_data");
        return;
    }
    combined_data[0] = '\0'; // Null-terminate the string

    // Create a task to handler UART event from ISR
    xTaskCreate(uart_event_task, "uart_event_task", 4096, NULL, 20, NULL);
    ESP_LOGI(TAG, "UART initialized");
}

void send_uart(char *data, int len)
{
    uart_write_bytes(EX_UART_NUM, data, len);
}