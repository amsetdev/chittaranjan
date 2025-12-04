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
#include "json.h"
#include "modbus.h"
#include "mqtt.h"

static const char *TAG = "uart_events";

#define EX_UART_NUM UART_NUM_0
#define UART_TX_PIN 1
#define UART_RX_PIN 3

// Increased buffer sizes for large JSON
#define BUF_SIZE (20480)
#define RD_BUF_SIZE (4096)
#define JSON_BUF_SIZE (24576)  // 24KB for large JSON

static QueueHandle_t uart0_queue;

// Global variables
typedef struct {
    char *buffer;
    size_t buffer_size;
    size_t data_received;
    bool reception_complete;
} json_receiver_t;

static json_receiver_t json_receiver = {0};

mb_parameter_descriptor_t *device_parameters = NULL;
own_mb_parameter_descriptor_t *own_device_parameters = NULL;
static uint8_t holding_counter = 0;
static uint8_t input_counter = 0;
static uint8_t coil_counter = 0;
static uint8_t mb_slave_addr = 1;
uint16_t num_device_parameters;

uint8_t holding_arr[3] = {0};
uint8_t input_arr[3] = {0};
uint8_t coils_num = 0;
uint8_t alert_count = 0;

// Function declarations
esp_err_t save_wifi_credentials(const char* ssid, const char* password);
esp_err_t store_device_parameters(const char *namespace, const char *key, own_mb_parameter_descriptor_t *params, size_t count);
esp_err_t load_device_parameters(const char *namespace, const char *key, own_mb_parameter_descriptor_t **params, uint16_t *num_device_parameters);
bool is_data_stored(void);
void modbus_call(uint64_t timestamp);
void uart_deinit(void);
static inline mb_param_type_t register_type_fun(const char *type);
static inline mb_descr_type_t param_type(const char *type);
static inline int param_size(const char *type);
static inline int register_size(const char *type);
static inline mb_param_perms_t access_perms(void);
static inline uint16_t params_offset(const char *type, uint8_t holding_counter, uint8_t input_counter, uint8_t coil_counter);
static void process_json_data(char *json_data, size_t json_len);
static void handle_uart_data(uint8_t *data, size_t len);
static void uart_event_task(void *pvParameters);
void uart_init(void);
void send_uart(char *data, int len);

// Save WiFi credentials to NVS
esp_err_t save_wifi_credentials(const char* ssid, const char* password) {
    nvs_handle_t my_handle;
    esp_err_t err;
    
    err = nvs_open("wifi_creds", NVS_READWRITE, &my_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS for WiFi credentials: %s", esp_err_to_name(err));
        return err;
    }
    
    err = nvs_set_str(my_handle, "ssid", ssid);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error saving SSID: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    err = nvs_set_str(my_handle, "password", password);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error saving password: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    err = nvs_commit(my_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error committing WiFi credentials: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    nvs_close(my_handle);
    ESP_LOGI(TAG, "WiFi credentials saved successfully");
    return ESP_OK;
}

// Store device parameters in NVS
esp_err_t store_device_parameters(const char *namespace, const char *key, 
                                 own_mb_parameter_descriptor_t *params, size_t count) {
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
    
    // Store counters and arrays
    err = nvs_set_u8(my_handle, "coils_num", coils_num);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error storing coils_num: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    err = nvs_set_u8(my_handle, "alerts_num", alert_count);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error storing alerts_num: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    err = nvs_set_blob(my_handle, "holding_arr", holding_arr, sizeof(holding_arr));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error storing holding_arr: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    err = nvs_set_blob(my_handle, "input_arr", input_arr, sizeof(input_arr));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error storing input_arr: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    err = nvs_set_u16(my_handle, "num_params", num_device_parameters);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error storing num_params: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
    // Set data stored flag
    uint8_t flag = 1;
    err = nvs_set_u8(my_handle, "data_stored", flag);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error storing flag: %s", esp_err_to_name(err));
        nvs_close(my_handle);
        return err;
    }
    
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

// Load device parameters from NVS
esp_err_t load_device_parameters(const char *namespace, const char *key, 
                                own_mb_parameter_descriptor_t **params, uint16_t *num_device_parameters) {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open(namespace, NVS_READWRITE, &my_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS namespace: %s", esp_err_to_name(err));
        return err;
    }
    
    // Check if data exists
    uint8_t flag;
    err = nvs_get_u8(my_handle, "data_stored", &flag);
    if (err != ESP_OK || flag != 1) {
        ESP_LOGI(TAG, "No valid data found in NVS");
        nvs_close(my_handle);
        return ESP_ERR_NVS_NOT_FOUND;
    }
    
    // Get device parameters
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
    
    err = nvs_get_blob(my_handle, key, *params, &required_size);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read device parameters: %s", esp_err_to_name(err));
        free(*params);
        *params = NULL;
        nvs_close(my_handle);
        return err;
    }
    
    // Load counters and arrays
    size_t arr_size = sizeof(holding_arr);
    err = nvs_get_blob(my_handle, "holding_arr", holding_arr, &arr_size);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read holding_arr: %s", esp_err_to_name(err));
        free(*params);
        *params = NULL;
        nvs_close(my_handle);
        return err;
    }
    
    arr_size = sizeof(input_arr);
    err = nvs_get_blob(my_handle, "input_arr", input_arr, &arr_size);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read input_arr: %s", esp_err_to_name(err));
        free(*params);
        *params = NULL;
        nvs_close(my_handle);
        return err;
    }
    
    err = nvs_get_u8(my_handle, "coils_num", &coils_num);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read coils_num: %s", esp_err_to_name(err));
        free(*params);
        *params = NULL;
        nvs_close(my_handle);
        return err;
    }
    err = nvs_get_u8(my_handle, "alerts_num", &alert_count);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read alerts_num: %s", esp_err_to_name(err));
        free(*params);
        *params = NULL;
        nvs_close(my_handle);
        return err;
    }
    
    nvs_close(my_handle);
    ESP_LOGI(TAG, "Device parameters loaded successfully from NVS");
    return ESP_OK;
}

// Check if data is stored in NVS
bool is_data_stored(void) {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open("storage", NVS_READWRITE, &my_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS: %s", esp_err_to_name(err));
        return false;
    }

    uint8_t flag;
    err = nvs_get_u8(my_handle, "data_stored", &flag);
    nvs_close(my_handle);
    
    return (err == ESP_OK && flag == 1);
}

// Modbus polling task
void modbus_call(uint64_t timestamp) {
    cJSON *values_object = cJSON_CreateObject();
    if (values_object == NULL) {
        ESP_LOGE(TAG, "Failed to create JSON object for modbus data");
        vTaskDelay(pdMS_TO_TICKS(1000));
        return;
    }
    
    // Read coils
    for (size_t i = 0; i < coils_num && i < num_device_parameters; i++) {
        float value = master_read_coil(device_parameters[i].cid);
        const char *param_name = device_parameters[i].param_key;
        cJSON_AddNumberToObject(values_object, param_name, value);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    
    // Read holding registers
    size_t holding_start = coils_num;
    size_t holding_end = coils_num + holding_arr[0] + holding_arr[1] + holding_arr[2];
    
    for (size_t i = holding_start; i < holding_end && i < num_device_parameters; i++) {
        float value;
        if (i < coils_num + holding_arr[0]) {
            value = master_read_holding_register(device_parameters[i].cid);
        } else if (i < coils_num + holding_arr[0] + holding_arr[1]) {
            value = master_read_holding_register_float(device_parameters[i].cid);
        } else {
            value = master_read_holding_register(device_parameters[i].cid);
        }
        
        const char *param_name = device_parameters[i].param_key;
        cJSON_AddNumberToObject(values_object, param_name, value);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    
    // Read input registers
    size_t input_start = holding_end;
    size_t input_end = input_start + input_arr[0] + input_arr[1] + input_arr[2];
    
    for (size_t i = input_start; i < input_end && i < num_device_parameters; i++) {
        float value;
        if (i < input_start + input_arr[0]) {
            value = master_read_holding_register(device_parameters[i].cid);
        } else if (i < input_start + input_arr[0] + input_arr[1]) {
            value = master_read_holding_register_float(device_parameters[i].cid);
        } else {
            value = master_read_holding_register(device_parameters[i].cid);
        }
        
        const char *param_name = device_parameters[i].param_key;
        cJSON_AddNumberToObject(values_object, param_name, value);
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    if (!values_object) {
        ESP_LOGE(TAG, "NULL values_object");
        return;
    }

    cJSON *root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }

    cJSON_AddNumberToObject(root, "ts", timestamp);
    cJSON_AddItemToObject(root, "values", values_object);

    char *json_str = cJSON_PrintUnformatted(root);
    if (!json_str) {
        ESP_LOGE(TAG, "Failed to print JSON");
        cJSON_Delete(root);
        return;
    }

    if (mqtt_connected && client != NULL) {
        int msg_id = esp_mqtt_client_publish(
            client, 
            "v1/devices/me/telemetry", 
            json_str, 
            0, 
            1, 
            0
        );
        
    } else {
        ESP_LOGW(TAG, "MQTT not connected, saving to SD card");
        save_data_to_sd(json_str, timestamp);
    }

    free(json_str);
    cJSON_Delete(root);
}

// UART deinitialization
void uart_deinit(void) {
    ESP_LOGI(TAG, "Deinitializing UART");
    
    // Free JSON receiver resources
    if (json_receiver.buffer != NULL) {
        free(json_receiver.buffer);
        json_receiver.buffer = NULL;
    }
    
    json_receiver.buffer_size = 0;
    json_receiver.data_received = 0;
    json_receiver.reception_complete = false;
    
    esp_err_t err = uart_driver_delete(EX_UART_NUM);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "UART deinitialized successfully");
    } else {
        ESP_LOGE(TAG, "Failed to deinitialize UART: %s", esp_err_to_name(err));
    }
}

// Helper functions for register type conversion
static inline mb_param_type_t register_type_fun(const char *type) {
    if (strcmp(type, "MB_PARAM_HOLDING") == 0) return MB_PARAM_HOLDING;
    if (strcmp(type, "MB_PARAM_INPUT") == 0) return MB_PARAM_INPUT;
    if (strcmp(type, "MB_PARAM_COIL") == 0) return MB_PARAM_COIL;
    if (strcmp(type, "MB_PARAM_DISCRETE") == 0) return MB_PARAM_DISCRETE;
    return MB_PARAM_UNKNOWN;
}

static inline mb_descr_type_t param_type(const char *type) {
    if (strcmp(type, "MB_PARAM_HOLDING") == 0) return PARAM_TYPE_FLOAT;
    if (strcmp(type, "MB_PARAM_INPUT") == 0) return PARAM_TYPE_FLOAT;
    if (strcmp(type, "MB_PARAM_COIL") == 0) return PARAM_TYPE_U8;
    if (strcmp(type, "MB_PARAM_DISCRETE") == 0) return PARAM_TYPE_U8;
    return PARAM_TYPE_U16;
}

static inline int param_size(const char *type) {
    if (strcmp(type, "MB_PARAM_HOLDING") == 0) return 4;
    if (strcmp(type, "MB_PARAM_INPUT") == 0) return 4;
    if (strcmp(type, "MB_PARAM_COIL") == 0) return 1;
    if (strcmp(type, "MB_PARAM_DISCRETE") == 0) return 1;
    return 2;
}

static inline int register_size(const char *type) {
    if (strcmp(type, "MB_PARAM_HOLDING") == 0) return 2;
    if (strcmp(type, "MB_PARAM_INPUT") == 0) return 2;
    if (strcmp(type, "MB_PARAM_COIL") == 0) return 1;
    if (strcmp(type, "MB_PARAM_DISCRETE") == 0) return 1;
    return 2;
}

static inline mb_param_perms_t access_perms(void) {
    return PAR_PERMS_READ_WRITE_TRIGGER;
}

static inline uint16_t params_offset(const char *type, uint8_t holding_counter, 
                                   uint8_t input_counter, uint8_t coil_counter) {
    if (strcmp(type, "MB_PARAM_HOLDING") == 0) {
        return offsetof(holding_reg_params_t1, holding_data0) + (holding_counter * sizeof(float));
    }
    if (strcmp(type, "MB_PARAM_INPUT") == 0) {
        return offsetof(input_reg_params_t, input_data0) + (input_counter * sizeof(float));
    }
    return 0;
}

// Process received JSON data
static void process_json_data(char *json_data, size_t json_len) {
    if (json_data == NULL || json_len == 0) {
        ESP_LOGE(TAG, "No JSON data to process");
        return;
    }
    
    ESP_LOGI(TAG, "Processing JSON data, size: %d bytes", json_len);
    
    cJSON *root = cJSON_Parse(json_data);
    if (root == NULL) {
        const char *error_ptr = cJSON_GetErrorPtr();
        if (error_ptr != NULL) {
            ESP_LOGE(TAG, "JSON parse error before: %s", error_ptr);
        }
        ESP_LOGE(TAG, "Failed to parse JSON");
        return;
    }
    
    // Extract basic configuration
    cJSON *slave_id = cJSON_GetObjectItem(root, "slave_id");
    cJSON *coils = cJSON_GetObjectItem(root, "coils");
    cJSON *alerts = cJSON_GetObjectItem(root, "alerts");
    
    if (slave_id && cJSON_IsNumber(slave_id)) {
        mb_slave_addr = slave_id->valueint;
    }
    if (coils && cJSON_IsNumber(coils)) {
        coils_num = coils->valueint;
    }
    if (alerts && cJSON_IsNumber(alerts)) {
        alert_count = alerts->valueint;
    }
    
    cJSON *holdings = cJSON_GetObjectItem(root, "holdings");
    cJSON *inputs = cJSON_GetObjectItem(root, "inputs");
    cJSON *data = cJSON_GetObjectItem(root, "data");
    cJSON *wifi = cJSON_GetObjectItem(root, "wifi");
    
    if (holdings && inputs && data && cJSON_IsArray(data)) {
        cJSON *ints = cJSON_GetObjectItem(holdings, "ints");
        cJSON *floats = cJSON_GetObjectItem(holdings, "floats");
        cJSON *double_ints = cJSON_GetObjectItem(holdings, "double_ints");
        
        if (ints && cJSON_IsNumber(ints)) holding_arr[0] = ints->valueint;
        if (floats && cJSON_IsNumber(floats)) holding_arr[1] = floats->valueint;
        if (double_ints && cJSON_IsNumber(double_ints)) holding_arr[2] = double_ints->valueint;
        
        ints = cJSON_GetObjectItem(inputs, "ints");
        floats = cJSON_GetObjectItem(inputs, "floats");
        double_ints = cJSON_GetObjectItem(inputs, "double_ints");
        
        if (ints && cJSON_IsNumber(ints)) input_arr[0] = ints->valueint;
        if (floats && cJSON_IsNumber(floats)) input_arr[1] = floats->valueint;
        if (double_ints && cJSON_IsNumber(double_ints)) input_arr[2] = double_ints->valueint;
        
        // Extract WiFi credentials
        if (wifi) {
            cJSON *ssid_json = cJSON_GetObjectItem(wifi, "ssid");
            cJSON *password_json = cJSON_GetObjectItem(wifi, "password");
            
            if (ssid_json && password_json && cJSON_IsString(ssid_json) && cJSON_IsString(password_json)) {
                save_wifi_credentials(ssid_json->valuestring, password_json->valuestring);
            }
        }
        
        // Process data array
        num_device_parameters = cJSON_GetArraySize(data);
        ESP_LOGI(TAG, "Number of parameters: %d", num_device_parameters);
        
        device_parameters = (mb_parameter_descriptor_t *)malloc(num_device_parameters * sizeof(mb_parameter_descriptor_t));
        own_device_parameters = (own_mb_parameter_descriptor_t *)malloc(num_device_parameters * sizeof(own_mb_parameter_descriptor_t));
        
        if (device_parameters && own_device_parameters) {
            holding_counter = 0;
            input_counter = 0;
            coil_counter = 0;
            
            for (size_t i = 0; i < num_device_parameters; i++) {
                cJSON *item = cJSON_GetArrayItem(data, i);
                if (item && cJSON_IsObject(item)) {
                    cJSON *label = cJSON_GetObjectItem(item, "Label");
                    cJSON *reg_type = cJSON_GetObjectItem(item, "Register Type");
                    cJSON *address = cJSON_GetObjectItem(item, "Address");
                    cJSON *unit = cJSON_GetObjectItem(item, "Unit");
                    
                    if (label && reg_type && address && unit && 
                        cJSON_IsString(label) && cJSON_IsString(reg_type) && 
                        cJSON_IsNumber(address) && cJSON_IsString(unit)) {
                        
                        // Update counters
                        if (strcmp(reg_type->valuestring, "MB_PARAM_HOLDING") == 0) holding_counter++;
                        if (strcmp(reg_type->valuestring, "MB_PARAM_INPUT") == 0) input_counter++;
                        if (strcmp(reg_type->valuestring, "MB_PARAM_COIL") == 0) coil_counter++;
                        
                        // Create parameter descriptors
                        device_parameters[i] = (mb_parameter_descriptor_t){
                            .cid = i,
                            .param_key = label->valuestring,
                            .param_units = unit->valuestring,
                            .mb_slave_addr = mb_slave_addr,
                            .mb_param_type = register_type_fun(reg_type->valuestring),
                            .mb_reg_start = address->valueint,
                            .mb_size = register_size(reg_type->valuestring),
                            .param_offset = params_offset(reg_type->valuestring, holding_counter, input_counter, coil_counter),
                            .param_type = param_type(reg_type->valuestring),
                            .param_size = param_size(reg_type->valuestring),
                            .param_opts = OPTS_NO_LIMIT,
                            .access = access_perms(),
                        };
                        
                        own_device_parameters[i] = (own_mb_parameter_descriptor_t){
                            .cid = i,
                            .mb_slave_addr = mb_slave_addr,
                            .mb_param_type = register_type_fun(reg_type->valuestring),
                            .mb_reg_start = address->valueint,
                            .mb_size = register_size(reg_type->valuestring),
                            .param_offset = params_offset(reg_type->valuestring, holding_counter, input_counter, coil_counter),
                            .param_type = param_type(reg_type->valuestring),
                            .param_size = param_size(reg_type->valuestring),
                            .param_opts = OPTS_NO_LIMIT,
                            .access = access_perms(),
                        };
                        strncpy(own_device_parameters[i].param_key, label->valuestring, 
                                sizeof(own_device_parameters[i].param_key) - 1);
                        own_device_parameters[i].param_key[sizeof(own_device_parameters[i].param_key) - 1] = '\0';
                        
                        strncpy(own_device_parameters[i].param_units, unit->valuestring,
                                sizeof(own_device_parameters[i].param_units) - 1);
                        own_device_parameters[i].param_units[sizeof(own_device_parameters[i].param_units) - 1] = '\0';
                    }
                }
            }
            
            // Initialize Modbus and start polling
            ESP_LOGI(TAG, "Initializing Modbus master");
            ESP_ERROR_CHECK(master_init());
            init_fault_buffers(alert_count);
            xTaskCreate(publish_data, "publish_data", 8192, NULL, 10, NULL);
            xTaskCreate(fault_task, "fault_task", 4096, NULL, 9, NULL);

            // Store parameters in NVS
            store_device_parameters("storage", "device_params", own_device_parameters, num_device_parameters);
            
            free(own_device_parameters);
            own_device_parameters = NULL;
            
            ESP_LOGI(TAG, "JSON processing completed successfully");
        } else {
            ESP_LOGE(TAG, "Failed to allocate memory for device parameters");
        }
    } else {
        ESP_LOGE(TAG, "Invalid JSON structure - missing required fields");
    }
    
    cJSON_Delete(root);
}

// Handle UART data reception
static void handle_uart_data(uint8_t *data, size_t len) {
    // Check for "END" terminator
    if (len >= 3 && memcmp(data + len - 3, "END", 3) == 0) {
        len -= 3; // Exclude terminator
        json_receiver.reception_complete = true;
        ESP_LOGI(TAG, "END terminator found");
    }
    
    // Initialize buffer if needed
    if (json_receiver.buffer == NULL) {
        json_receiver.buffer = (char *)malloc(JSON_BUF_SIZE);
        if (json_receiver.buffer == NULL) {
            ESP_LOGE(TAG, "Failed to allocate JSON buffer");
            return;
        }
        json_receiver.buffer_size = JSON_BUF_SIZE;
        json_receiver.data_received = 0;
        json_receiver.buffer[0] = '\0';
    }
    
    // Resize buffer if needed
    if (json_receiver.data_received + len + 1 > json_receiver.buffer_size) {
        size_t new_size = json_receiver.buffer_size + len + 1024;
        char *new_buffer = (char *)realloc(json_receiver.buffer, new_size);
        if (new_buffer == NULL) {
            ESP_LOGE(TAG, "Failed to realloc JSON buffer");
            return;
        }
        json_receiver.buffer = new_buffer;
        json_receiver.buffer_size = new_size;
    }
    
    // Append data to buffer
    memcpy(json_receiver.buffer + json_receiver.data_received, data, len);
    json_receiver.data_received += len;
    json_receiver.buffer[json_receiver.data_received] = '\0';
    
    ESP_LOGI(TAG, "Received %d bytes, total: %d bytes", len, json_receiver.data_received);
    
    if (json_receiver.reception_complete) {
        ESP_LOGI(TAG, "JSON reception complete, total size: %d bytes", json_receiver.data_received);
    }
}

// UART event task
static void uart_event_task(void *pvParameters) {
    uart_event_t event;
    uint8_t *data_temp = (uint8_t *)malloc(RD_BUF_SIZE);
    
    if (data_temp == NULL) {
        ESP_LOGE(TAG, "Failed to allocate UART data buffer");
        vTaskDelete(NULL);
        return;
    }
    
    for (;;) {
        if (xQueueReceive(uart0_queue, (void *)&event, portMAX_DELAY)) {
            switch (event.type) {
                case UART_DATA:
                    {
                        int len = uart_read_bytes(EX_UART_NUM, data_temp, event.size, portMAX_DELAY);
                        if (len > 0) {
                            handle_uart_data(data_temp, len);
                            
                            if (json_receiver.reception_complete) {
                                ESP_LOGI(TAG, "Processing complete JSON data");
                                
                                // Make a copy of the JSON data before cleaning up
                                char *json_copy = NULL;
                                size_t json_len = json_receiver.data_received;
                                
                                if (json_receiver.buffer != NULL && json_len > 0) {
                                    json_copy = (char *)malloc(json_len + 1);
                                    if (json_copy != NULL) {
                                        memcpy(json_copy, json_receiver.buffer, json_len);
                                        json_copy[json_len] = '\0';
                                    }
                                }
                                
                                // Free UART resources
                                free(data_temp);
                                uart_deinit();
                                
                                // Process the JSON data
                                if (json_copy != NULL) {
                                    process_json_data(json_copy, json_len);
                                    free(json_copy);
                                } else {
                                    ESP_LOGE(TAG, "Failed to copy JSON data for processing");
                                }
                                
                                vTaskDelete(NULL);
                                return;
                            }
                        }
                    }
                    break;
                    
                case UART_FIFO_OVF:
                    ESP_LOGW(TAG, "UART FIFO overflow");
                    uart_flush_input(EX_UART_NUM);
                    break;
                    
                case UART_BUFFER_FULL:
                    ESP_LOGW(TAG, "UART buffer full");
                    uart_flush_input(EX_UART_NUM);
                    break;
                    
                case UART_PARITY_ERR:
                    ESP_LOGW(TAG, "UART parity error");
                    break;
                    
                case UART_FRAME_ERR:
                    ESP_LOGW(TAG, "UART frame error");
                    break;
                    
                default:
                    ESP_LOGD(TAG, "UART event type: %d", event.type);
                    break;
            }
        }
    }
}

// UART initialization
void uart_init(void) {
    uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    
    // Initialize JSON receiver
    memset(&json_receiver, 0, sizeof(json_receiver));
    
    // Install UART driver
    ESP_ERROR_CHECK(uart_driver_install(EX_UART_NUM, BUF_SIZE, BUF_SIZE, 20, &uart0_queue, 0));
    ESP_ERROR_CHECK(uart_param_config(EX_UART_NUM, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(EX_UART_NUM, UART_TX_PIN, UART_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    
    // Create UART event task
    xTaskCreate(uart_event_task, "uart_event_task", 8192, NULL, 20, NULL);
    
    ESP_LOGI(TAG, "UART initialized successfully");
}

// Send data via UART
void send_uart(char *data, int len) {
    uart_write_bytes(EX_UART_NUM, data, len);
}