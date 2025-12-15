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

// Buffer sizes
#define BUF_SIZE (20480)
#define RD_BUF_SIZE (4096)
#define PACKET_BUF_SIZE (8192)  // Buffer for single packet

static QueueHandle_t uart0_queue;

// Packet reception state
typedef struct {
    char *buffer;
    size_t buffer_size;
    size_t data_received;
    bool in_packet;
    bool packet_complete;
} packet_receiver_t;

static packet_receiver_t packet_receiver = {0};

// Configuration state tracking
typedef struct {
    bool config_received;
    uint8_t slave_id;
    uint8_t coils_num;
    uint8_t alert_count;
    uint8_t holding_arr[3];
    uint8_t input_arr[3];
    bool wifi_received;
    uint16_t total_records;
    uint16_t records_received;
    uint16_t expected_packets;
    uint16_t packets_received;
    uint16_t current_data_index;  // Track where to store next data record
} config_state_t;

static config_state_t config_state = {0};

// Global variables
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
static void process_config_packet(cJSON *packet);
static void process_data_packet(cJSON *packet);
static void process_end_packet(cJSON *packet);
static void handle_packet_data(char *packet_data, size_t packet_len);
static void handle_uart_data(uint8_t *data, size_t len);
static void uart_event_task(void *pvParameters);
void uart_init(void);
void send_uart(char *data, int len);
static void send_ack(const char *status);
static void finalize_configuration(void);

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
        telemetry_publish(json_str, timestamp);
    } else {
        ESP_LOGW(TAG, "MQTT not connected, saving to SD card");
       // save_data_to_sd(json_str, timestamp);
    }
    cJSON_Delete(root);
}

// UART deinitialization
void uart_deinit(void) {
    ESP_LOGI(TAG, "Deinitializing UART");
    
    // Free packet receiver resources
    if (packet_receiver.buffer != NULL) {
        free(packet_receiver.buffer);
        packet_receiver.buffer = NULL;
    }
    
    packet_receiver.buffer_size = 0;
    packet_receiver.data_received = 0;
    packet_receiver.in_packet = false;
    packet_receiver.packet_complete = false;
    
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

// Send acknowledgment
static void send_ack(const char *status) {
    char ack_msg[64];
    snprintf(ack_msg, sizeof(ack_msg), "ACK:%s\r\n", status);
    int len = strlen(ack_msg);
    uart_write_bytes(EX_UART_NUM, ack_msg, len);
    uart_wait_tx_done(EX_UART_NUM, pdMS_TO_TICKS(100));  // Wait for transmission to complete
    ESP_LOGI(TAG, "Sent ACK: %s", status);
}

// Process configuration packet
static void process_config_packet(cJSON *packet) {
    ESP_LOGI(TAG, "Processing CONFIG packet");
    
    // Extract basic configuration
    cJSON *slave_id = cJSON_GetObjectItem(packet, "slave_id");
    cJSON *coils = cJSON_GetObjectItem(packet, "coils");
    cJSON *alerts = cJSON_GetObjectItem(packet, "alerts");
    cJSON *total_records = cJSON_GetObjectItem(packet, "total_records");
    cJSON *total_packets = cJSON_GetObjectItem(packet, "total_packets");
    
    if (slave_id && cJSON_IsNumber(slave_id)) {
        config_state.slave_id = slave_id->valueint;
        mb_slave_addr = slave_id->valueint;
        ESP_LOGI(TAG, "Slave ID: %d", config_state.slave_id);
    }
    
    if (coils && cJSON_IsNumber(coils)) {
        config_state.coils_num = coils->valueint;
        coils_num = coils->valueint;
        ESP_LOGI(TAG, "Coils: %d", config_state.coils_num);
    }
    
    if (alerts && cJSON_IsNumber(alerts)) {
        config_state.alert_count = alerts->valueint;
        alert_count = alerts->valueint;
        ESP_LOGI(TAG, "Alerts: %d", config_state.alert_count);
    }
    
    if (total_records && cJSON_IsNumber(total_records)) {
        config_state.total_records = total_records->valueint;
        ESP_LOGI(TAG, "Total records: %d", config_state.total_records);
    }
    
    if (total_packets && cJSON_IsNumber(total_packets)) {
        config_state.expected_packets = total_packets->valueint;
        ESP_LOGI(TAG, "Expected packets: %d", config_state.expected_packets);
    }
    
    // Extract holding registers configuration
    cJSON *holdings = cJSON_GetObjectItem(packet, "holdings");
    if (holdings && cJSON_IsObject(holdings)) {
        cJSON *ints = cJSON_GetObjectItem(holdings, "ints");
        cJSON *floats = cJSON_GetObjectItem(holdings, "floats");
        cJSON *double_ints = cJSON_GetObjectItem(holdings, "double_ints");
        
        if (ints && cJSON_IsNumber(ints)) {
            config_state.holding_arr[0] = ints->valueint;
            holding_arr[0] = ints->valueint;
        }
        if (floats && cJSON_IsNumber(floats)) {
            config_state.holding_arr[1] = floats->valueint;
            holding_arr[1] = floats->valueint;
        }
        if (double_ints && cJSON_IsNumber(double_ints)) {
            config_state.holding_arr[2] = double_ints->valueint;
            holding_arr[2] = double_ints->valueint;
        }
        
        ESP_LOGI(TAG, "Holdings - ints:%d, floats:%d, double_ints:%d", 
                 holding_arr[0], holding_arr[1], holding_arr[2]);
    }
    
    // Extract input registers configuration
    cJSON *inputs = cJSON_GetObjectItem(packet, "inputs");
    if (inputs && cJSON_IsObject(inputs)) {
        cJSON *ints = cJSON_GetObjectItem(inputs, "ints");
        cJSON *floats = cJSON_GetObjectItem(inputs, "floats");
        cJSON *double_ints = cJSON_GetObjectItem(inputs, "double_ints");
        
        if (ints && cJSON_IsNumber(ints)) {
            config_state.input_arr[0] = ints->valueint;
            input_arr[0] = ints->valueint;
        }
        if (floats && cJSON_IsNumber(floats)) {
            config_state.input_arr[1] = floats->valueint;
            input_arr[1] = floats->valueint;
        }
        if (double_ints && cJSON_IsNumber(double_ints)) {
            config_state.input_arr[2] = double_ints->valueint;
            input_arr[2] = double_ints->valueint;
        }
        
        ESP_LOGI(TAG, "Inputs - ints:%d, floats:%d, double_ints:%d", 
                 input_arr[0], input_arr[1], input_arr[2]);
    }
    
    // Extract WiFi credentials
    cJSON *wifi = cJSON_GetObjectItem(packet, "wifi");
    if (wifi && cJSON_IsObject(wifi)) {
        cJSON *ssid_json = cJSON_GetObjectItem(wifi, "ssid");
        cJSON *password_json = cJSON_GetObjectItem(wifi, "password");
        
        if (ssid_json && password_json && cJSON_IsString(ssid_json) && cJSON_IsString(password_json)) {
            save_wifi_credentials(ssid_json->valuestring, password_json->valuestring);
            config_state.wifi_received = true;
            ESP_LOGI(TAG, "WiFi credentials saved");
        }
    }
    
    // Allocate memory for device parameters
    if (config_state.total_records > 0) {
        num_device_parameters = config_state.total_records;
        
        device_parameters = (mb_parameter_descriptor_t *)malloc(
            num_device_parameters * sizeof(mb_parameter_descriptor_t));
        own_device_parameters = (own_mb_parameter_descriptor_t *)malloc(
            num_device_parameters * sizeof(own_mb_parameter_descriptor_t));
        
        if (device_parameters == NULL || own_device_parameters == NULL) {
            ESP_LOGE(TAG, "Failed to allocate memory for device parameters");
            send_ack("ERROR_MEMORY");
            return;
        }
        
        ESP_LOGI(TAG, "Allocated memory for %d parameters", num_device_parameters);
        
        // Initialize counters
        holding_counter = 0;
        input_counter = 0;
        coil_counter = 0;
        config_state.current_data_index = 0;
    }
    
    config_state.config_received = true;
    config_state.packets_received++;
    send_ack("CONFIG_OK");
}

// Process data packet
static void process_data_packet(cJSON *packet) {
    ESP_LOGI(TAG, "Processing DATA packet");
    
    if (!config_state.config_received) {
        ESP_LOGE(TAG, "Config not received, cannot process data packet");
        send_ack("ERROR_NO_CONFIG");
        return;
    }
    
    cJSON *data_array = cJSON_GetObjectItem(packet, "data");
    if (!data_array || !cJSON_IsArray(data_array)) {
        ESP_LOGE(TAG, "Invalid data array in packet");
        send_ack("ERROR_INVALID_DATA");
        return;
    }
    
    int array_size = cJSON_GetArraySize(data_array);
    ESP_LOGI(TAG, "Processing %d data records", array_size);
    
    // Process each data record
    for (int i = 0; i < array_size; i++) {
        if (config_state.current_data_index >= num_device_parameters) {
            ESP_LOGW(TAG, "Reached maximum parameters, ignoring extra data");
            break;
        }
        
        cJSON *item = cJSON_GetArrayItem(data_array, i);
        if (!item || !cJSON_IsObject(item)) {
            ESP_LOGW(TAG, "Invalid data item at index %d", i);
            continue;
        }
        
        cJSON *label = cJSON_GetObjectItem(item, "Label");
        cJSON *reg_type = cJSON_GetObjectItem(item, "Register Type");
        cJSON *address = cJSON_GetObjectItem(item, "Address");
        cJSON *unit = cJSON_GetObjectItem(item, "Unit");
        
        if (!label || !reg_type || !address || !unit ||
            !cJSON_IsString(label) || !cJSON_IsString(reg_type) ||
            !cJSON_IsNumber(address) || !cJSON_IsString(unit)) {
            ESP_LOGW(TAG, "Missing required fields in data item %d", i);
            continue;
        }
        
        // Update counters based on register type
        if (strcmp(reg_type->valuestring, "MB_PARAM_HOLDING") == 0) {
            holding_counter++;
        } else if (strcmp(reg_type->valuestring, "MB_PARAM_INPUT") == 0) {
            input_counter++;
        } else if (strcmp(reg_type->valuestring, "MB_PARAM_COIL") == 0) {
            coil_counter++;
        }
        
        // Create parameter descriptor
        size_t idx = config_state.current_data_index;
        
        device_parameters[idx] = (mb_parameter_descriptor_t){
            .cid = idx,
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
        
        own_device_parameters[idx] = (own_mb_parameter_descriptor_t){
            .cid = idx,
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
        
        strncpy(own_device_parameters[idx].param_key, label->valuestring,
                sizeof(own_device_parameters[idx].param_key) - 1);
        own_device_parameters[idx].param_key[sizeof(own_device_parameters[idx].param_key) - 1] = '\0';
        
        strncpy(own_device_parameters[idx].param_units, unit->valuestring,
                sizeof(own_device_parameters[idx].param_units) - 1);
        own_device_parameters[idx].param_units[sizeof(own_device_parameters[idx].param_units) - 1] = '\0';
        
        config_state.current_data_index++;
        config_state.records_received++;
    }
    
    ESP_LOGI(TAG, "Processed %d records in memory, total: %d/%d", 
             array_size, config_state.records_received, config_state.total_records);
    
    config_state.packets_received++;
    
    // Send ACK first, then store to NVS (non-blocking for sender)
    //  vTaskDelay(pdMS_TO_TICKS(1000));
    // send_ack("DATA_OK");
    
    // Now store to NVS
    ESP_LOGI(TAG, "Storing to NVS...");
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open("storage", NVS_READWRITE, &my_handle);
    if (err == ESP_OK) {
        err = nvs_set_blob(my_handle, "device_params", own_device_parameters, 
                          config_state.current_data_index * sizeof(own_mb_parameter_descriptor_t));
        if (err == ESP_OK) {
            err = nvs_set_u16(my_handle, "num_params", config_state.current_data_index);
            if (err == ESP_OK) {
                err = nvs_commit(my_handle);
                if (err == ESP_OK) {
                    ESP_LOGI(TAG, "NVS updated: %d parameters stored", config_state.current_data_index);
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    send_ack("DATA_OK");
                } else {
                    ESP_LOGE(TAG, "NVS commit failed: %s", esp_err_to_name(err));
                }
            }
        } else {
            ESP_LOGE(TAG, "NVS set blob failed: %s", esp_err_to_name(err));
        }
        nvs_close(my_handle);
    } else {
        ESP_LOGE(TAG, "NVS open failed: %s", esp_err_to_name(err));
    }
}

// Process end packet and finalize configuration
static void process_end_packet(cJSON *packet) {
    ESP_LOGI(TAG, "Processing END packet");
    
    if (!config_state.config_received) {
        ESP_LOGE(TAG, "Config not received, cannot finalize");
        send_ack("ERROR_NO_CONFIG");
        return;
    }
    
    ESP_LOGI(TAG, "All packets received: %d/%d", 
             config_state.packets_received, config_state.expected_packets);
    ESP_LOGI(TAG, "All records received: %d/%d", 
             config_state.records_received, config_state.total_records);
    
    config_state.packets_received++;
    
    // Finalize and store configuration
    finalize_configuration();
    
    send_ack("END_OK");
}

// Finalize configuration and start Modbus
static void finalize_configuration(void) {
    ESP_LOGI(TAG, "Finalizing configuration...");
    
    // Store parameters in NVS
    if (own_device_parameters != NULL && num_device_parameters > 0) {
        esp_err_t err = store_device_parameters("storage", "device_params", 
                                                own_device_parameters, num_device_parameters);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Failed to store parameters in NVS");
            return;
        }
    }
    
    // Initialize Modbus master
    ESP_LOGI(TAG, "Initializing Modbus master");
    ESP_ERROR_CHECK(master_init());
    init_fault_buffers(alert_count);
    
    // Create tasks
    xTaskCreate(publish_data, "publish_data", 8192, NULL, 10, NULL);
    xTaskCreate(fault_task, "fault_task", 4096, NULL, 9, NULL);
    
    // Free temporary memory
    if (own_device_parameters != NULL) {
        free(own_device_parameters);
        own_device_parameters = NULL;
    }
    
    ESP_LOGI(TAG, "Configuration finalized successfully");
}

// Handle received packet
static void handle_packet_data(char *packet_data, size_t packet_len) {
    if (packet_data == NULL || packet_len == 0) {
        ESP_LOGE(TAG, "No packet data to process");
        return;
    }
    
    ESP_LOGI(TAG, "Processing packet, size: %d bytes", packet_len);
    
    // Parse JSON packet
    cJSON *root = cJSON_Parse(packet_data);
    if (root == NULL) {
        const char *error_ptr = cJSON_GetErrorPtr();
        if (error_ptr != NULL) {
            ESP_LOGE(TAG, "JSON parse error before: %s", error_ptr);
        }
        ESP_LOGE(TAG, "Failed to parse JSON packet");
        send_ack("ERROR_JSON");
        return;
    }
    
    // Get packet type
    cJSON *packet_type = cJSON_GetObjectItem(root, "packet_type");
    if (!packet_type || !cJSON_IsString(packet_type)) {
        ESP_LOGE(TAG, "Missing or invalid packet_type");
        cJSON_Delete(root);
        send_ack("ERROR_NO_TYPE");
        return;
    }
    
    // Get packet number for logging
    cJSON *packet_num = cJSON_GetObjectItem(root, "packet_number");
    if (packet_num && cJSON_IsNumber(packet_num)) {
        ESP_LOGI(TAG, "Packet type: %s, number: %d", packet_type->valuestring, packet_num->valueint);
    }
    
    // Process based on packet type
    if (strcmp(packet_type->valuestring, "config") == 0) {
        process_config_packet(root);
    } else if (strcmp(packet_type->valuestring, "data") == 0) {
        process_data_packet(root);
    } else if (strcmp(packet_type->valuestring, "end") == 0) {
        process_end_packet(root);
    } else {
        ESP_LOGW(TAG, "Unknown packet type: %s", packet_type->valuestring);
        send_ack("ERROR_UNKNOWN_TYPE");
    }
    
    cJSON_Delete(root);
}

// Handle UART data reception
static void handle_uart_data(uint8_t *data, size_t len) {
    const char *packet_delimiter = "<PACKET>";
    size_t delimiter_len = strlen(packet_delimiter);
    
    for (size_t i = 0; i < len; i++) {
        char c = data[i];
        
        // Skip control characters except newline
        if (c < ' ' && c != '\n' && c != '\r') {
            continue;
        }
        
        // Initialize buffer if needed
        if (packet_receiver.buffer == NULL) {
            packet_receiver.buffer = (char *)malloc(PACKET_BUF_SIZE);
            if (packet_receiver.buffer == NULL) {
                ESP_LOGE(TAG, "Failed to allocate packet buffer");
                return;
            }
            packet_receiver.buffer_size = PACKET_BUF_SIZE;
            packet_receiver.data_received = 0;
            packet_receiver.in_packet = false;
            packet_receiver.packet_complete = false;
        }
        
        // Add character to buffer
        if (packet_receiver.data_received < packet_receiver.buffer_size - 1) {
            packet_receiver.buffer[packet_receiver.data_received++] = c;
            packet_receiver.buffer[packet_receiver.data_received] = '\0';
        } else {
            // Buffer overflow - resize if needed
            size_t new_size = packet_receiver.buffer_size + PACKET_BUF_SIZE;
            char *new_buffer = (char *)realloc(packet_receiver.buffer, new_size);
            if (new_buffer == NULL) {
                ESP_LOGE(TAG, "Failed to realloc packet buffer");
                // Reset receiver
                free(packet_receiver.buffer);
                packet_receiver.buffer = NULL;
                packet_receiver.data_received = 0;
                packet_receiver.in_packet = false;
                return;
            }
            packet_receiver.buffer = new_buffer;
            packet_receiver.buffer_size = new_size;
            packet_receiver.buffer[packet_receiver.data_received++] = c;
            packet_receiver.buffer[packet_receiver.data_received] = '\0';
        }
        
        // Check for packet delimiter
        if (packet_receiver.data_received >= delimiter_len) {
            char *last_chars = packet_receiver.buffer + packet_receiver.data_received - delimiter_len;
            if (strcmp(last_chars, packet_delimiter) == 0) {
                if (!packet_receiver.in_packet) {
                    // Start of packet
                    packet_receiver.in_packet = true;
                    packet_receiver.data_received = 0;
                    packet_receiver.buffer[0] = '\0';
                    ESP_LOGI(TAG, "Packet start detected");
                } else {
                    // End of packet
                    packet_receiver.packet_complete = true;
                    // Remove delimiter from end
                    packet_receiver.data_received -= delimiter_len;
                    packet_receiver.buffer[packet_receiver.data_received] = '\0';
                    ESP_LOGI(TAG, "Packet end detected, size: %d bytes", packet_receiver.data_received);
                    break;
                }
            }
        }
    }
    
    // Process complete packet immediately
    if (packet_receiver.packet_complete) {
        handle_packet_data(packet_receiver.buffer, packet_receiver.data_received);
        
        // Reset receiver for next packet
        packet_receiver.data_received = 0;
        packet_receiver.in_packet = false;
        packet_receiver.packet_complete = false;
        packet_receiver.buffer[0] = '\0';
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
    
    ESP_LOGI(TAG, "UART event task started");
    
    for (;;) {
        if (xQueueReceive(uart0_queue, (void *)&event, portMAX_DELAY)) {
            switch (event.type) {
                case UART_DATA:
                    {
                        int len = uart_read_bytes(EX_UART_NUM, data_temp, event.size, portMAX_DELAY);
                        if (len > 0) {
                            handle_uart_data(data_temp, len);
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
    
    free(data_temp);
    vTaskDelete(NULL);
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
    
    // Initialize packet receiver
    memset(&packet_receiver, 0, sizeof(packet_receiver));
    memset(&config_state, 0, sizeof(config_state));
    
    // Install UART driver with large buffers
    ESP_ERROR_CHECK(uart_driver_install(EX_UART_NUM, BUF_SIZE * 2, BUF_SIZE * 2, 20, &uart0_queue, 0));
    ESP_ERROR_CHECK(uart_param_config(EX_UART_NUM, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(EX_UART_NUM, UART_TX_PIN, UART_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    
    // Set TX timeout to ensure data is sent
    ESP_ERROR_CHECK(uart_set_tx_idle_num(EX_UART_NUM, 10));
    
    // Create UART event task
    xTaskCreate(uart_event_task, "uart_event_task", 8192, NULL, 20, NULL);
    
    ESP_LOGI(TAG, "UART initialized successfully");
    
    // Send ready message to confirm UART TX is working
    vTaskDelay(pdMS_TO_TICKS(500));  // Wait for system to stabilize
    const char *ready_msg = "ACK:READY\r\n";
    uart_write_bytes(EX_UART_NUM, ready_msg, strlen(ready_msg));
    uart_wait_tx_done(EX_UART_NUM, pdMS_TO_TICKS(100));
    ESP_LOGI(TAG, "Sent READY message");
}

// Send data via UART
void send_uart(char *data, int len) {
    uart_write_bytes(EX_UART_NUM, data, len);
}