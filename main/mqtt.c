#include <stdio.h>
#include <sys/param.h>
#include <string.h>
#include <stdbool.h>
#include "esp_log.h"
#include "mqtt_client.h"
#include "esp_tls.h"
#include "esp_err.h"
#include "esp_ota_ops.h"
#include "mqtt.h"
#include "modbus.h"
#include "wifi.h"
#include "cJSON.h"
#include "json.h"
#include <esp_heap_task_info.h>
#include <esp_heap_caps.h>
#include "sd_card.h"
#include "rtc_ds3231.h"
#include <i2cdev.h> // Include the header file for i2c_dev_t
#include <ds3231.h> // Ensure this file is available in your project
#include "modbus.h"
#include <inttypes.h> // for PRIu32
static const char *TAG = "mqtt";
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>
#include "uart.h"
//#include <inttypes.h>
#include <inttypes.h>
#include "ota.h"

#define MAX_RETRIES 3
#define SYNC_TASK_STACK_SIZE 4096
#define UPLOAD_TIMEOUT_MS 5000
#define BATCH_UPLOAD_COUNT 10
#define PUBLISH_TOPIC "telemetry/tank_1"
#define SUBSCRIBE_TOPIC "commands/tank_1"

static TaskHandle_t upload_task_handle = NULL;


void publish_sd_card_data(void *pvParameters);
static void handle_attributes_data(esp_mqtt_event_handle_t event); 
static void handle_attributes_response(esp_mqtt_event_handle_t event);
static bool process_coil_command(cJSON *root);
static bool process_holdcoil_command(cJSON *root);
static bool process_holdint_command(cJSON *root);
static bool process_holdint16_command(cJSON *root);
static bool process_holdfloat_command(cJSON *root);
static bool process_write_rpc_command(cJSON *root);
void handle_ota_request(esp_mqtt_event_handle_t event);


static const uint8_t mqtt_eclipseprojects_io_pem_start[] = R"EOF(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
)EOF";

// Forward declarations
//void perform_ota_update(void);  // Function declaration


esp_mqtt_client_handle_t client;
SemaphoreHandle_t fault_mutex;  // Add this line

extern const uint8_t client_cert_pem_start[] asm("_binary_certificate_pem_crt_start");
extern const uint8_t client_cert_pem_end[] asm("_binary_certificate_pem_crt_end");
extern const uint8_t private_key_pem_start[] asm("_binary_private_pem_key_start");
extern const uint8_t private_key_pem_end[] asm("_binary_private_pem_key_end");
extern const uint8_t ca_cert_pem_start[] asm("_binary_AmazonRootCA1_pem_start");
extern const uint8_t ca_cert_pem_end[] asm("_binary_AmazonRootCA1_pem_end");

int last_sent_minute;

volatile bool mqtt_connected = false;
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    ESP_LOGD(TAG, "Event dispatched from event loop base=%s, event_id=%" PRIi32, base, event_id);
    esp_mqtt_event_handle_t event = event_data;
    
    switch ((esp_mqtt_event_id_t)event_id)
    {
        case MQTT_EVENT_CONNECTED:
            handle_mqtt_connected();
            break;
        case MQTT_EVENT_DISCONNECTED:
            handle_mqtt_disconnected();
            break;
        case MQTT_EVENT_SUBSCRIBED:
            handle_mqtt_subscribed(event);
            break;
        case MQTT_EVENT_UNSUBSCRIBED:
            ESP_LOGI(TAG, "MQTT_EVENT_UNSUBSCRIBED, msg_id=%d", event->msg_id);
            break;
        case MQTT_EVENT_PUBLISHED:
            ESP_LOGI(TAG, "MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
            break;
        case MQTT_EVENT_DATA:
            handle_mqtt_data(event);
            break;
        case MQTT_EVENT_ERROR:
            handle_mqtt_error(event);
            break;
        default:
            ESP_LOGI(TAG, "Other event id:%d", event->event_id);
            break;
    }
}

// Utility functions
cJSON* parse_and_validate_json(const char* data, int data_len)
{
    cJSON *root = cJSON_ParseWithLength(data, data_len);
    if (root == NULL) {
        ESP_LOGE("JSON", "Failed to parse JSON data");
    }
    return root;
}

bool validate_json_params(cJSON *root, cJSON **params, cJSON **value, cJSON **cid)
{
    *params = cJSON_GetObjectItem(root, "params");
    if (*params == NULL || !cJSON_IsObject(*params)) {
        ESP_LOGE("JSON", "No 'params' field or 'params' is not an object");
        return false;
    }
    
    *value = cJSON_GetObjectItem(*params, "state");
    *cid = cJSON_GetObjectItem(*params, "cid");
    
    if (*value == NULL || !cJSON_IsNumber(*value) || *cid == NULL || !cJSON_IsNumber(*cid)) {
        ESP_LOGE("JSON", "No 'values/cid' field or they are not numbers");
        return false;
    }
    
    return true;
}

// Connection handler
 void handle_mqtt_connected(void)
{
    ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
    
    int msg_id = esp_mqtt_client_subscribe(client, "v1/devices/me/rpc/request/+", 0);
    ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

    // msg_id = esp_mqtt_client_subscribe(client, "v1/devices/me/attributes", 0);
    // ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

    msg_id = esp_mqtt_client_subscribe(client, "devices/Device_003/commands", 0);
    ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

    msg_id = esp_mqtt_client_subscribe(client, "command/tank_1", 0);
    ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d",msg_id);
    
    mqtt_connected = true;

    if (upload_task_handle == NULL) {
        xTaskCreate(publish_sd_card_data, "publish_sd_card_data", 7168, "/sdcard", 7, &upload_task_handle);
    }
}

// Disconnection handler
 void handle_mqtt_disconnected(void)
{
    ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
    ESP_LOGI(TAG, "Reconnecting to MQTT server...  %d", is_connected);
    mqtt_connected = false;
}

// Subscription handler
 void handle_mqtt_subscribed(esp_mqtt_event_handle_t event)
{
    ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
    int msg_id = esp_mqtt_client_publish(client, "/topic/qos0", "data", 0, 0, 0);
    ESP_LOGI(TAG, "sent publish successful, msg_id=%d", msg_id);
}

// Data handler - routes to appropriate topic handler
void handle_mqtt_data(esp_mqtt_event_handle_t event)
{
    ESP_LOGI(TAG, "MQTT_EVENT_DATA");
    printf("TOPIC=%.*s\r\n", event->topic_len, event->topic);
    printf("DATA=%.*s\r\n", event->data_len, event->data);
    
    if (strncmp(event->topic, "v1/devices/me/rpc/request/", strlen("v1/devices/me/rpc/request/")) == 0) {
        handle_rpc_request(event);
    }
    // else if (strncmp(event->topic, "v1/devices/me/attributes", strlen("v1/devices/me/attributes")) == 0) {
    //     handle_attributes_data(event);
    // }
    // else if (strncmp(event->topic, "v1/devices/me/attributes/response", event->topic_len) == 0) {
    //     handle_attributes_response(event);
    // }
    else if(strncmp(event->topic, "devices/Device_003/commands", strlen("devices/Device_003/commands")) == 0) {
        handle_ota_request(event);
    }
    else if(strncmp(event->topic, "command/tank_1", strlen("command/tank_1")) == 0) {
        handle_tank_1_rpc(event);
    }

    else {
        printf("%s.\r\n", event->topic);
        printf("Data received from unknown topic.\r\n");
    }
}
//   void handle_command(const char *topic, int topic_len,
//                       const uint8_t *payload, int payload_len)
//   {
//       // ── Extract tank index from topic ────────────────────────────────────────
//       // Expected: "command/tank_N"
//       const char prefix[] = "command/tank_";
//       int prefix_len = (int)sizeof(prefix) - 1;
//       if (topic_len <= prefix_len) return;
//       if (memcmp(topic, prefix, prefix_len) != 0) return;

//       char num_buf[4] = {0};
//       int num_len = topic_len - prefix_len;
//       if (num_len > 2) return;
//       memcpy(num_buf, topic + prefix_len, num_len);
//       int tank_id = atoi(num_buf);          // 1-based (tank_1 = 1)
//       if (tank_id < 1 || tank_id > 10) return;

//       // ── Parse binary header ──────────────────────────────────────────────────
//       if (payload_len < 4) {
//           ESP_LOGE(TAG, "Payload too short: %d bytes", payload_len);
//           return;
//       }

//       uint16_t field_offset = (payload[0] << 8) | payload[1];  // big-endian
//       uint16_t num_regs     = (payload[2] << 8) | payload[3];  // big-endian
//       const uint8_t *reg_data = &payload[4];
//       int data_len = payload_len - 4;

//       if (data_len < num_regs * 2) {
//           ESP_LOGE(TAG, "Data too short: %d bytes for %u registers", data_len, num_regs);
//           return;
//       }

//       ESP_LOGI(TAG, "CMD tank_%d: offset=%u num_regs=%u (%d bytes)",
//                tank_id, field_offset, num_regs, data_len);

//       // ── Map to OH Tank PLC Modbus address ────────────────────────────────────
//       // OH Tank PLCs use addresses 40001+, field_offset maps directly
//       uint16_t plc_addr = 1 + field_offset;   // adjust to your OH Tank PLC base address

//       // ── Write to OH Tank PLC via Modbus master ───────────────────────────────
//       // Example using esp-modbus master API:
//       //
//       // mb_param_request_t request = {
//       //     .slave_addr = tank_id,              // slave address = tank number
//       //     .command    = 0x10,                 // FC16: Write Multiple Registers
//       //     .reg_start  = plc_addr,
//       //     .reg_size   = num_regs,
//       // };
//       // esp_err_t err = mbc_master_send_request(&request, (void *)reg_data);
//       // if (err != ESP_OK) {
//       //     ESP_LOGE(TAG, "Modbus write failed: %s", esp_err_to_name(err));
//       // }

//       // ── Debug: print the register values ─────────────────────────────────────
//       for (int i = 0; i < num_regs && i < 8; i++) {
//           uint16_t val = reg_data[i*2] | (reg_data[i*2 + 1] << 8);  // little-endian
//           ESP_LOGI(TAG, "  reg[%u] = %u", field_offset + i, val);
//       }
//   }


void handle_ota_request(esp_mqtt_event_handle_t event)
{
    printf("Data received from OTA request topic.\r\n");
    // Add your OTA request processing logic here
    cJSON *root = parse_and_validate_json(event->data, event->data_len);
    if (root == NULL) {
        return;
    }
    cJSON *method = cJSON_GetObjectItem(root, "method");
    if (method == NULL || !cJSON_IsString(method)) {
        ESP_LOGE("JSON", "No 'method' field or 'method' is not a string");
        cJSON_Delete(root);
        return;
    }
    char *command_type = method->valuestring;
    if (strcmp(command_type, "firmware_version") == 0) {
        cJSON *params    = cJSON_GetObjectItem(root, "params");
        cJSON *version_j = params ? cJSON_GetObjectItem(params, "value") : NULL;
        if (cJSON_IsString(version_j)) {
            ota_start_https(version_j->valuestring);
        } else {
            ESP_LOGE(TAG, "firmware_version: params must contain 'value' string");
        }
    } else if (strcmp(command_type, "write_rpc") == 0) {
        process_write_rpc_command(root);
    } else {
        ESP_LOGW(TAG, "Unknown command type: %s", command_type);
    }
    cJSON_Delete(root);
}

// RPC request handler
void handle_rpc_request(esp_mqtt_event_handle_t event)
{
    printf("Data received from RPC request topic.\r\n");
    
    cJSON *root = parse_and_validate_json(event->data, event->data_len);
    if (root == NULL) {
        return;
    }
    
    cJSON *method = cJSON_GetObjectItem(root, "method");
    if (method == NULL || !cJSON_IsString(method)) {
        ESP_LOGE("JSON", "No 'method' field or 'method' is not a string");
        cJSON_Delete(root);
        return;
    }
    
    char *command_type = method->valuestring;
    bool success = false;
    
    if (strcmp(command_type, "COIL") == 0) {
        success = process_coil_command(root);
    }
    else if (strcmp(command_type, "HOLDCOIL") == 0) {
        success = process_holdcoil_command(root);
    }
    else if (strcmp(command_type, "HOLDINT") == 0) {
        success = process_holdint_command(root);
    }
    else if(strcmp(command_type, "HOLDINT16") == 0) {
        success = process_holdint16_command(root);
    }
    else if (strcmp(command_type, "HOLDFLOAT") == 0) {
        success = process_holdfloat_command(root);
    }
    else if (strcmp(command_type, "write_rpc") == 0) {
        success = process_write_rpc_command(root);
    }
    else {
        ESP_LOGW(TAG, "Unknown command type: %s", command_type);
    }
    
    cJSON_Delete(root);
}

// Attributes handlers
static void handle_attributes_data(esp_mqtt_event_handle_t event)
{
    printf("Data received from attributes topic.\r\n");
    // Add your attributes processing logic here
}

static void handle_attributes_response(esp_mqtt_event_handle_t event)
{
    printf("%s.\r\n", event->topic);
    // Add your attributes response processing logic here
}

// Command processors
static bool process_coil_command(cJSON *root)
{
    cJSON *params, *value, *cid;
    if (!validate_json_params(root, &params, &value, &cid)) {
        return false;
    }
    
    // Get state instead of values for COIL
    value = cJSON_GetObjectItem(params, "state");
    if (value == NULL || !cJSON_IsNumber(value)) {
        ESP_LOGE("JSON", "No 'state' field or 'state' is not a number");
        return false;
    }
    
    int val = value->valueint;
    int cid_val = cid->valueint;
    
    master_write_coil(cid_val, val);
    return true;
}

static bool process_holdcoil_command(cJSON *root)
{
    cJSON *params, *value, *cid;
    if (!validate_json_params(root, &params, &value, &cid)) {
        return false;
    }
    
    // Get state instead of values for HOLDCOIL
    value = cJSON_GetObjectItem(params, "state");
    if (value == NULL || !cJSON_IsNumber(value)) {
        ESP_LOGE("JSON", "No 'state' field or 'state' is not a number");
        return false;
    }
    
    cJSON *nameVal = cJSON_GetObjectItem(params, "name");
    
    int val = value->valueint;
    int cid_val = cid->valueint;
    char* name = nameVal ? nameVal->valuestring : NULL;
    
    master_write_holding_register_int(cid_val, val);
    write_response_int(cid_val);
    return true;
}

static bool process_holdint_command(cJSON *root)
{
    cJSON *params, *value, *cid;
    if (!validate_json_params(root, &params, &value, &cid)) {
        return false;
    }
    
    int val = value->valueint;
    int cid_val = cid->valueint;
    
    esp_err_t err = master_write_holding_register(cid_val, (uint32_t)val);

    if (err == ESP_OK) {
        write_response_int(cid_val);
        return true;
    } else {
        ESP_LOGE(TAG, "Write holding error: %s, %d", esp_err_to_name(err), err);
        return false;
    }
}

static bool process_holdint16_command(cJSON *root)
{
    cJSON *params, *value, *cid;
    if (!validate_json_params(root, &params, &value, &cid)) {
        return false;
    }
    
    int16_t val = (int16_t)value->valueint;
    int16_t cid_val = (int16_t)cid->valueint;

    esp_err_t err = master_write_holding_register(cid_val, (uint32_t)(uint16_t)val);
    
    if (err == ESP_OK) {
        write_response_int16(cid_val);
        return true;
    } else {
        ESP_LOGE(TAG, "Write holding error: %s, %d", esp_err_to_name(err), err);
        return false;
    }
}

static bool process_holdfloat_command(cJSON *root)
{
    cJSON *params, *value, *cid;
    if (!validate_json_params(root, &params, &value, &cid)) {
        return false;
    }
    
    float val = value->valuedouble;
    int cid_val = cid->valueint;
    
    esp_err_t err = master_write_holding_register_float_LE(cid_val, val);
    
    if (err == ESP_OK) {
        write_response_float(cid_val);
        return true;
    } else {
        ESP_LOGE(TAG, "Write holding error: %s, %d", esp_err_to_name(err), err);
        return false;
    }
}

// Unified OTA write command - auto-detects int/float/coil from CID position
static bool process_write_rpc_command(cJSON *root)
{
    cJSON *params = cJSON_GetObjectItem(root, "params");
    if (params == NULL || !cJSON_IsObject(params)) {
        ESP_LOGE(TAG, "OTA: No 'params' field");
        return false;
    }

    cJSON *cid_json = cJSON_GetObjectItem(params, "cid");
    cJSON *value_json = cJSON_GetObjectItem(params, "value");

    if (cid_json == NULL || !cJSON_IsNumber(cid_json)) {
        ESP_LOGE(TAG, "OTA: No 'cid' field or not a number");
        return false;
    }
    if (value_json == NULL) {
        ESP_LOGE(TAG, "OTA: No 'value' field");
        return false;
    }

    uint16_t cid_val = (uint16_t)cid_json->valueint;

    // Parse value as double to handle both int and float from JSON string or number
    double raw_value = 0;
    if (cJSON_IsNumber(value_json)) {
        raw_value = value_json->valuedouble;
    } else if (cJSON_IsString(value_json)) {
        raw_value = atof(value_json->valuestring);
    } else {
        ESP_LOGE(TAG, "OTA: 'value' must be a number or string");
        return false;
    }

    // Determine type from CID position using counts
    uint16_t holding_total = holding_arr[0] + holding_arr[1] + holding_arr[2];
    uint16_t holding_start = coils_num;
    uint16_t holding_int_end = holding_start + holding_arr[0];
    uint16_t holding_float_end = holding_int_end + holding_arr[1];
    uint16_t holding_dint_end = holding_float_end + holding_arr[2];
    uint16_t input_start = holding_dint_end;

    esp_err_t err = ESP_FAIL;

    if (cid_val < coils_num) {
        // COIL
        uint8_t coil_val = (raw_value != 0) ? 1 : 0;
        ESP_LOGI(TAG, "OTA: Writing COIL CID %u = %u", cid_val, coil_val);
        master_write_coil(cid_val, coil_val);
        write_response_coil(cid_val);
        return true;

    } else if (cid_val < holding_int_end) {
        // HOLDING INT
        int32_t int_val = (int32_t)raw_value;
        ESP_LOGI(TAG, "OTA: Writing HOLDING INT CID %u = %d", cid_val, (int)int_val);
        err = master_write_holding_register_int(cid_val, (uint32_t)int_val);
        if (err == ESP_OK) {
            write_response_int(cid_val);
            return true;
        }

    } else if (cid_val < holding_float_end) {
        // HOLDING FLOAT
        float float_val = (float)raw_value;
        ESP_LOGI(TAG, "OTA: Writing HOLDING FLOAT CID %u = %f", cid_val, float_val);
        err = master_write_holding_register_float(cid_val, float_val);
        if (err == ESP_OK) {
            write_response_float(cid_val);
            return true;
        }

    } else if (cid_val < holding_dint_end) {
        // HOLDING DINT (double int / 32-bit int)
        uint32_t dint_val = (uint32_t)raw_value;
        ESP_LOGI(TAG, "OTA: Writing HOLDING DINT CID %u = %" PRIu32, cid_val, dint_val);
        err = master_write_holding_register_int(cid_val, dint_val);
        if (err == ESP_OK) {
            write_response_int(cid_val);
            return true;
        }

    } else if (cid_val < input_start + input_arr[0] + input_arr[1] + input_arr[2]) {
        // INPUT registers are read-only
        ESP_LOGW(TAG, "OTA: CID %u is an INPUT register (read-only), cannot write", cid_val);
        return false;

    } else {
        ESP_LOGE(TAG, "OTA: CID %u is out of range (max %u)", cid_val, num_device_parameters);
        return false;
    }

    ESP_LOGE(TAG, "OTA: Write failed for CID %u, err = 0x%x (%s)", cid_val, (int)err, esp_err_to_name(err));
    return false;
}

// Handle binary command received on command/tank_1
// Binary payload: [start_addr(2B BE)][num_registers(2B BE)][register_data...]
// start_addr    = Modbus register address to start writing at
// num_registers = count of 16-bit Modbus registers in data section
void handle_tank_1_rpc(esp_mqtt_event_handle_t event)
{
    if (event->data_len < 4) {
        ESP_LOGE(TAG, "Tank command payload too short: %d bytes", event->data_len);
        return;
    }

    const uint8_t *pld = (const uint8_t *)event->data;

    // Hex dump for debugging
    printf("Tank cmd hex (%d bytes):", event->data_len);
    for (int i = 0; i < event->data_len && i < 32; i++) {
        printf(" %02X", pld[i]);
    }
    printf("\n");

    uint16_t start_addr = (pld[0] << 8) | pld[1];  // Modbus register address
    uint16_t num_regs   = (pld[2] << 8) | pld[3];

    int expected_len = 4 + (num_regs * 2);
    if (event->data_len < expected_len) {
        ESP_LOGE(TAG, "Tank command too short: got %d, need %d", event->data_len, expected_len);
        return;
    }

    const uint8_t *reg_data = &pld[4];
    ESP_LOGI(TAG, "Tank command: start_addr=%u, num_regs=%u", start_addr, num_regs);

    // CID type boundaries (used to determine register width per CID)
    uint16_t hi_start = coils_num;
    uint16_t hi_end   = hi_start + holding_arr[0];
    uint16_t hf_start = hi_end;
    uint16_t hf_end   = hf_start + holding_arr[1];
    uint16_t hd_start = hf_end;
    uint16_t hd_end   = hd_start + holding_arr[2];

    uint16_t pos  = 0;    // index into reg_data (in 16-bit register units)
    uint16_t addr = start_addr;  // current Modbus register address

    while (pos < num_regs) {
        // Map Modbus address → CID
        int cid = find_cid_by_address(addr);
        if (cid < 0) {
            ESP_LOGW(TAG, "No CID for address %u, skipping", addr);
            pos++;
            addr++;
            continue;
        }

        ESP_LOGI(TAG, "addr=%u -> CID=%d (%s)", addr, cid, device_parameters[cid].param_key);

        if ((uint16_t)cid < coils_num) {
            // Coil: 1 register
            uint16_t val = reg_data[pos * 2] | (reg_data[pos * 2 + 1] << 8);
            ESP_LOGI(TAG, "  Write COIL = %u", val ? 1 : 0);
            master_write_coil((uint16_t)cid, val ? 1 : 0);
            pos++;
            addr++;

        } else if ((uint16_t)cid >= hi_start && (uint16_t)cid < hi_end) {
            // Holding int16: 1 register
            uint16_t val = reg_data[pos * 2] | (reg_data[pos * 2 + 1] << 8);
            ESP_LOGI(TAG, "  Write HOLD_INT = %u (0x%04X)", val, val);
            master_write_holding_register((uint16_t)cid, (uint32_t)val);
            pos++;
            addr++;

        } else if ((uint16_t)cid >= hf_start && (uint16_t)cid < hf_end) {
            // Holding float: 2 registers
            if (pos + 2 > num_regs) {
                ESP_LOGW(TAG, "  Incomplete float at addr %u", addr);
                break;
            }
            float fval;
            memcpy(&fval, &reg_data[pos * 2], sizeof(float));
            ESP_LOGI(TAG, "  Write HOLD_FLOAT = %f", fval);
            master_write_holding_register_float_LE((uint16_t)cid, fval);
            pos  += 2;
            addr += 2;  // float occupies 2 consecutive Modbus addresses

        } else if ((uint16_t)cid >= hd_start && (uint16_t)cid < hd_end) {
            // Holding dint: 2 registers
            if (pos + 2 > num_regs) {
                ESP_LOGW(TAG, "  Incomplete dint at addr %u", addr);
                break;
            }
            uint32_t val;
            memcpy(&val, &reg_data[pos * 2], sizeof(uint32_t));
            ESP_LOGI(TAG, "  Write HOLD_DINT = %" PRIu32, val);
            master_write_holding_register((uint16_t)cid, val);
            pos  += 2;
            addr += 2;

        } else {
            ESP_LOGW(TAG, "  CID %d at addr %u is read-only, skipping", cid, addr);
            pos++;
            addr++;
        }
    }

    ESP_LOGI(TAG, "Tank command done: %u regs processed from addr %u", pos, start_addr);
}

// Error handler
void handle_mqtt_error(esp_mqtt_event_handle_t event)
{
    ESP_LOGI(TAG, "MQTT_EVENT_ERROR");
    
    if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
        ESP_LOGI(TAG, "Last error code reported from esp-tls: 0x%x", 
                event->error_handle->esp_tls_last_esp_err);
        ESP_LOGI(TAG, "Last tls stack error number: 0x%x", 
                event->error_handle->esp_tls_stack_err);
        ESP_LOGI(TAG, "Last captured errno: %d (%s)", 
                event->error_handle->esp_transport_sock_errno,
                strerror(event->error_handle->esp_transport_sock_errno));
    }
    else if (event->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
        ESP_LOGI(TAG, "Connection refused error: 0x%x", 
                event->error_handle->connect_return_code);
    }
    else {
        ESP_LOGW(TAG, "Unknown error type: 0x%x", event->error_handle->error_type);
    }
}

// void mqtt_app_start(void) {
//     const esp_mqtt_client_config_t mqtt_cfg = {
//         .broker = {
//             .address.uri = "mqtts://a38rhx6jdboq9n-ats.iot.ap-south-1.amazonaws.com:8883",
//             .verification.certificate = (const char *)ca_cert_pem_start,
//         },
//         .credentials = {
//             .client_id = "Device_002",
//             .authentication = {
//                 .certificate = (const char *)client_cert_pem_start,
//                 .key = (const char *)private_key_pem_start,
//             },
//         },
//         .session = {
//             .last_will.topic = "/oneM2M/req/irn/willMessage/json",
//             .last_will.msg = "offline",
//             .last_will.qos = 1,
//             .last_will.retain = 0
//         }
//     };

//     ESP_LOGI(TAG, "[APP] Free memory: %" PRIu32 " bytes", esp_get_free_heap_size());

//     client = esp_mqtt_client_init(&mqtt_cfg);
//     esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
//     esp_mqtt_client_start(client);
// }

void mqtt_app_start(void)
{
    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address.uri = "mqtts://cc69379b25af4909b22e3604d61ebd0b.s1.eu.hivemq.cloud:8883",
            .verification.certificate = (const char *)mqtt_eclipseprojects_io_pem_start
        },
        .credentials = {
            .username = "test1",
            .authentication.password = "Test1234"
        },
        .session = {
            .last_will.topic = "/oneM2M/req/irn/willMessage/json",
            .last_will.msg = "offline",
            .last_will.qos = 2,
            .last_will.retain = 0
        }
    };

    ESP_LOGI(TAG, "[APP] Free memory: %" PRIu32 " bytes", esp_get_free_heap_size());

    client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(client);
}


// Task to read Modbus addresses and update is_fault
void fault_task(void *pvParameters)
{
    while (1) {
        bool fault = fault_check();

        xSemaphoreTake(fault_mutex, portMAX_DELAY);
        is_fault = fault;
        xSemaphoreGive(fault_mutex);

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

void publish_data(void *pvParameters)
{
    for (;;) {
        struct tm timeinfo = getClock();

        bool fault = false;

        xSemaphoreTake(fault_mutex, portMAX_DELAY);
        fault = is_fault;
        if (fault) {
            is_fault = false;  // clear it
        }
        xSemaphoreGive(fault_mutex);
        bool periodic = (timeinfo.tm_min % 1 == 0 && (last_sent_minute != timeinfo.tm_min));

        if (fault || periodic) {
            timeinfo.tm_sec = 0;
            uint64_t ts = (uint64_t)mktime(&timeinfo) * 1000ULL;

            modbus_call_struct(ts);

            last_sent_minute = timeinfo.tm_min;
            ESP_LOGI(TAG,
                    "Free heap: %lu",
                    esp_get_free_heap_size());

            ESP_LOGI(TAG,
                    "Largest block: %lu",
                    heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        }

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
void telemetry_publish(char *data, uint64_t timestamp)
{
    int msg = esp_mqtt_client_publish(client, PUBLISH_TOPIC, data, 0, 1, 0);
    if (msg > 0) {
        ESP_LOGI(TAG, "Published to MQTT (msg_id=%d, ts=%llu), topic: %s", msg, timestamp, PUBLISH_TOPIC);
    } else {
        ESP_LOGW(TAG, "Failed to publish to MQTT, saving to SD");
        save_data_to_sd(data, timestamp);
    }
    free(data);
    data = NULL;
}

void telemetry_publish_binary(const void *data, size_t len, uint64_t timestamp)
{
    int msg = esp_mqtt_client_publish(client, PUBLISH_TOPIC, (const char *)data, len, 1, 0);
    if (msg > 0) {
        ESP_LOGI(TAG, "Published binary to MQTT (msg_id=%d, ts=%llu, len=%u), topic: %s", msg, timestamp, (unsigned)len, PUBLISH_TOPIC);
    } else {
        ESP_LOGW(TAG, "Failed to publish binary to MQTT");
    }
}

void attribute_publish(char *data)
{
    int msg = esp_mqtt_client_publish(client, "v1/devices/me/attributes", data, 0, 1, 0);
    if(msg == -1){
        ESP_LOGE(TAG, "Failed to publish attribute data");
    }
    else{
        ESP_LOGI(TAG, "Attribute data published successfully");
    }
    free(data);
    data = NULL;
}

void send_rpc_response(uint8_t cid, uint16_t request_id)
{
    cJSON *root = cJSON_CreateObject();
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }

    bool val = master_read_coil(cid);
    //cJSON_AddBoolToObject(root, device_parameters[cid].param_key, val);

    char *response_str = cJSON_PrintUnformatted(root);
    if (response_str)
    {
        char topic[64];
        snprintf(topic, sizeof(topic), "v1/devices/me/rpc/response/%d", request_id);

        int msg_id = esp_mqtt_client_publish(client, topic, response_str, 0, 1, 0);
        ESP_LOGI(TAG, "Sent RPC response, msg_id=%d, response: %s", msg_id, response_str);

        free(response_str);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to serialize JSON");
    }

    cJSON_Delete(root);
}

// void handle_ota_request(esp_mqtt_event_handle_t event)
// {
//     cJSON *root = parse_and_validate_json(event->data, event->data_len);
//     if (root == NULL) {
//         return;
//     }
//     cJSON *version = cJSON_GetObjectItem(root, "version");
//     if (version == NULL || !cJSON_IsString(version)) {
//         ESP_LOGE("JSON", "No 'version' field or 'version' is not a string");
//         cJSON_Delete(root);
//         return;
//     }
//     cJSON *link = cJSON_GetObjectItem(root, "link");
//     if (link == NULL || !cJSON_IsString(link)) {
//         ESP_LOGE("JSON", "No 'link' field or 'link' is not a string");
//         cJSON_Delete(root);
//         return;
//     }
//     const char *ota_version = version->valuestring;
//     const char *ota_link = link->valuestring;
//     ESP_LOGI(TAG, "OTA request received: version=%s, link=%s", ota_version, ota_link);
//     // ota_init(ota_link);
//     // perform_ota_update();
//     cJSON_Delete(root);
// }
