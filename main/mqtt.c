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


#define MAX_RETRIES 3
#define SYNC_TASK_STACK_SIZE 4096
#define UPLOAD_TIMEOUT_MS 5000
#define BATCH_UPLOAD_COUNT 10


static TaskHandle_t upload_task_handle = NULL;


void publish_sd_card_data(void *pvParameters);
static void handle_attributes_data(esp_mqtt_event_handle_t event); 
static void handle_attributes_response(esp_mqtt_event_handle_t event);
static bool process_coil_command(cJSON *root);
static bool process_holdcoil_command(cJSON *root);
static bool process_holdint_command(cJSON *root);
static bool process_holdint16_command(cJSON *root);
static bool process_holdfloat_command(cJSON *root);
void handle_ota_request(esp_mqtt_event_handle_t event);



// Forward declarations
//void perform_ota_update(void);  // Function declaration


esp_mqtt_client_handle_t client;
SemaphoreHandle_t fault_mutex;  // Add this line

int last_sent_minute;
static const uint8_t mqtt_eclipseprojects_io_pem_start[] = R"EOF(
-----BEGIN CERTIFICATE-----
MIIELzCCAxegAwIBAgIUOf/DU37zRr1vCaN38zIDI9moXhQwDQYJKoZIhvcNAQEL
BQAwgaYxCzAJBgNVBAYTAklOMRMwEQYDVQQIDApNYWhhcmFzdHJhMQ0wCwYDVQQH
DARQdW5lMQ4wDAYDVQQKDAVBbXNldDEjMCEGA1UECwwaIlJlc2VhcmNoIGFuZCBE
dWxpa3NoaXJzYWdhcnZrMThAZ21haWwuY29tMB4XDTI0MDcyNjA1MjM1MVoXDTI5
MDgwMjA1MjM1MVowgaYxCzAJBgNVBAYTAklOMRMwEQYDVQQIDApNYWhhcmFzdHJh
MQ0wCwYDVQQHDARQdW5lMQ4wDAYDVQQKDAVBbXNldDEjMCEGA1UECwwaIlJlc2Vh
cmNoIGFuZCBEZXZlbG9wbWVudCIxEDAOBgNVBAMMB1ZhaWJoYXYxLDAqBgkqhkiG
9w0BCQEWHW1hdWxpa3NoaXJzYWdhcnZrMThAZ21haWwuY29tMIIBIjANBgkqhkiG
9w0BAQEFAAOCAQ8AMIIBCgKCAQEA5S7ubEu8VVP6fGBIoV+ICood1RD+9Jp2IiW3
jDDJ7s3nGZL6muFnmtH25L4LVi2VmQnxmS0zwhiiRlJl0yH0Si11/bNBIGwstEOr
oXLie/jfMguH7at2SKUbNJu2xn7gSfB8BnUBetxfCNmR0tT/6ok0e7QsSUYcGdcU
QmU6u0wgtWt4r+ehr1FHdhN8GO8e4UsLXaahs5BH+sOUiPQvTGAWDf0SueRRglpS
y6pNUlZ2dhr0ZTOCX9xFs+DxEkTcp52AYV4RoZCpy7Ew4UigdT1NePLL2pZV/cup
uV3GjtFZDkIYO5YPLDAiEe+BIBiQ7X5vPX3OjVwWCJjTu5WUHwIDAQABo1MwUTAd
BgNVHQ4EFgQU6DZUpp0spihMDv9TZXnGxT3pmRMwHwYDVR0jBBgwFoAU6DZUpp0s
pihMDv9TZXnGxT3pmRMwDwYDVR0TAQH/BAUwAwEB/zANBgkqhkiG9w0BAQsFAAOC
AQEAMvtkeGnPTErUj71GZ2cCCX8Uj68DzggVoJmvDe2mDjaunsw35v6QVzRgjno8
iZv52X5Vi07MBwXkwwSo0G4DXbvV87h5XH214gBwnXhz+pG8J7yPt9B0DXnY+kp1
vtvgokEMNTS8xYlulsGHAgZdKu0IyxSKvQKzu2vxI1KbK0deMr6OGz6iB6Bi+LfZ
Fqsq1yenTz5ZUBAeb5Fbl6m3atEgX6aFpv5kMRWfgjvd1FNbl3bNv0N72YehOJl5
yRjEtxxVH1pKtyFDxP03ICsevCZ3cKajIedX9CulHyG4gc7JWP59D4ZkiBxX7Le5
0XbVWZ2rs3HQxPjks3HqWV1ehA==
-----END CERTIFICATE-----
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
-----END CERTIFICATE-----)EOF";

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

    msg_id = esp_mqtt_client_subscribe(client, "v1/devices/me/attributes", 0);
    ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

    msg_id = esp_mqtt_client_subscribe(client, "v1/devices/me/attributes/response/+", 0);
    ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);
    
    mqtt_connected = true;

    // if (upload_task_handle == NULL) {
        process_all_files("/sdcard");
        xTaskCreate(publish_sd_card_data, "publish_sd_card_data", 7168, "/sdcard", 7, &upload_task_handle);
    // }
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
    else if (strncmp(event->topic, "v1/devices/me/attributes", strlen("v1/devices/me/attributes")) == 0) {
        handle_attributes_data(event);
    }
    else if (strncmp(event->topic, "v1/devices/me/attributes/response", event->topic_len) == 0) {
        handle_attributes_response(event);
    }
    else if(strncmp(event->topic, "v1/devices/me/ota/", strlen("v1/devices/me/ota/")) == 0) {
        handle_ota_request(event);
    }
    else {
        printf("%s.\r\n", event->topic);
        printf("Data received from unknown topic.\r\n");
    }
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
    
    esp_err_t err = master_write_holding_register_int(cid_val, val);
    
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
    
    esp_err_t err = master_write_holding_register_int16(cid_val, val);
    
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
    
    esp_err_t err = master_write_holding_register_float(cid_val, val);
    
    if (err == ESP_OK) {
        write_response_float(cid_val);
        return true;
    } else {
        ESP_LOGE(TAG, "Write holding error: %s, %d", esp_err_to_name(err), err);
        return false;
    }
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

void mqtt_app_start(void)
{
    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address.uri = "mqtts://thingsboard.cloud:8883",
            .verification.certificate = (const char *)mqtt_eclipseprojects_io_pem_start
        },
        .credentials = {
            .username = "pwEGaReuoimuiZcKdz4h" 
        },
    };
    ESP_LOGI(TAG, "[APP] Free memory: %" PRIu32 " bytes", esp_get_free_heap_size());
    client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(client);
}
// void mqtt_app_start(void)
// {
//     const esp_mqtt_client_config_t mqtt_cfg = {
//         .broker = {
//             .address.uri = "mqtts://3c333a7049c6462bafb84074d95530fe.s1.eu.hivemq.cloud:8883",
//             .verification.certificate = (const char *)mqtt_eclipseprojects_io_pem_start
//         },
//         .credentials = {
//             .username = "prasad",
//             .authentication.password = "prasad#12$A"
//         },
//         .session = {
//             .last_will.topic = "/oneM2M/req/irn/willMessage/json",
//             .last_will.msg = "offline"
//         },
//         .network = {
//             .timeout_ms = 10000,  // 10 second timeout
//             .disable_auto_reconnect = false,  // Allow auto-reconnect
//             .reconnect_timeout_ms = 5000  // 5 second reconnect delay
//         }
//     };

//     ESP_LOGI(TAG, "[APP] Free memory: %" PRIu32 " bytes", esp_get_free_heap_size());

//     client = esp_mqtt_client_init(&mqtt_cfg);
    
//     if (client == NULL) {
//         ESP_LOGE(TAG, "Failed to initialize MQTT client");
//         return;
//     }
    
//     esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
//     esp_err_t err = esp_mqtt_client_start(client);
    
//     if (err != ESP_OK) {
//         ESP_LOGE(TAG, "Failed to start MQTT client: %s", esp_err_to_name(err));
//     }
// }


// Task to read Modbus addresses and update is_fault
void fault_task(void *pvParameters)
{
    while (1) {
        bool fault = fault_check();

        xSemaphoreTake(fault_mutex, portMAX_DELAY);
        is_fault = fault;
        xSemaphoreGive(fault_mutex);

        vTaskDelay(pdMS_TO_TICKS(1000));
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

        bool periodic = (timeinfo.tm_min % 5 == 0 && (last_sent_minute != timeinfo.tm_min));

        if (fault || periodic) {

            timeinfo.tm_sec = 0;
            uint64_t ts = (uint64_t)mktime(&timeinfo) * 1000ULL;

            modbus_call(ts);

            last_sent_minute = timeinfo.tm_min;
        }

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
void telemetry_publish(char *data, uint64_t timestamp)
{

    int msg = esp_mqtt_client_publish(client, "v1/devices/me/telemetry", data, 0, 1, 0);
    if (msg > 0) {
        ESP_LOGI(TAG, "Published to MQTT (msg_id=%d, ts=%llu)", msg, timestamp);
    } else {
        ESP_LOGW(TAG, "Failed to publish to MQTT, saving to SD");
        save_data_to_sd(data, timestamp);
    }
    free(data);
    data = NULL;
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

void handle_ota_request(esp_mqtt_event_handle_t event)
{
    cJSON *root = parse_and_validate_json(event->data, event->data_len);
    if (root == NULL) {
        return;
    }
    cJSON *version = cJSON_GetObjectItem(root, "version");
    if (version == NULL || !cJSON_IsString(version)) {
        ESP_LOGE("JSON", "No 'version' field or 'version' is not a string");
        cJSON_Delete(root);
        return;
    }
    cJSON *link = cJSON_GetObjectItem(root, "link");
    if (link == NULL || !cJSON_IsString(link)) {
        ESP_LOGE("JSON", "No 'link' field or 'link' is not a string");
        cJSON_Delete(root);
        return;
    }
    const char *ota_version = version->valuestring;
    const char *ota_link = link->valuestring;
    ESP_LOGI(TAG, "OTA request received: version=%s, link=%s", ota_version, ota_link);
    // ota_init(ota_link);
    // perform_ota_update();
    cJSON_Delete(root);
}
