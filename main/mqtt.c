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
#include "esp_heap_task_info.h"
#include "sd_card.h"
#include "rtc_ds3231.h"
#include <i2cdev.h> // Include the header file for i2c_dev_t
#include <ds3231.h> // Ensure this file is available in your project
#include "modbus.h"
static const char *TAG = "mqtt";

esp_mqtt_client_handle_t client;

static const uint8_t mqtt_eclipseprojects_io_pem_start[] = R"EOF(
-----BEGIN CERTIFICATE-----
MIIELzCCAxegAwIBAgIUOf/DU37zRr1vCaN38zIDI9moXhQwDQYJKoZIhvcNAQEL
BQAwgaYxCzAJBgNVBAYTAklOMRMwEQYDVQQIDApNYWhhcmFzdHJhMQ0wCwYDVQQH
DARQdW5lMQ4wDAYDVQQKDAVBbXNldDEjMCEGA1UECwwaIlJlc2VhcmNoIGFuZCBE
ZXZlbG9wbWVudCIxEDAOBgNVBAMMB1ZhaWJoYXYxLDAqBgkqhkiG9w0BCQEWHW1h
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

int retry = 0;

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    ESP_LOGD(TAG, "Event dispatched from event loop base=%s, event_id=%" PRIi32, base, event_id);
    esp_mqtt_event_handle_t event = event_data;
    int msg_id;
    switch ((esp_mqtt_event_id_t)event_id)
    {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
        msg_id = esp_mqtt_client_subscribe(client, "v1/devices/me/rpc/request/+", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "v1/devices/me/attributes", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "v1/devices/me/attributes/response/+", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);
        break;
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
        ESP_LOGI(TAG, "Reconnecting to MQTT server...  %d", is_connected);
        retry++;
        if (retry == 9)
        {
            esp_restart(); // This is the built-in function to restart the ESP32
        }
        break;
    case MQTT_EVENT_SUBSCRIBED:
        ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
        msg_id = esp_mqtt_client_publish(client, "/topic/qos0", "data", 0, 0, 0);
        ESP_LOGI(TAG, "sent publish successful, msg_id=%d", msg_id);
        break;
    case MQTT_EVENT_UNSUBSCRIBED:
        ESP_LOGI(TAG, "MQTT_EVENT_UNSUBSCRIBED, msg_id=%d", event->msg_id);
        break;
    case MQTT_EVENT_PUBLISHED:
        ESP_LOGI(TAG, "MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
        break;
    case MQTT_EVENT_DATA:
        ESP_LOGI(TAG, "MQTT_EVENT_DATA");
        printf("TOPIC=%.*s\r\n", event->topic_len, event->topic);
        printf("DATA=%.*s\r\n", event->data_len, event->data);
        if (strncmp(event->topic, "v1/devices/me/rpc/request/", strlen("v1/devices/me/rpc/request/")) == 0)
        {
            printf("Data received from RPC request topic.\r\n");
            cJSON *root = cJSON_ParseWithLength(event->data, event->data_len);
            // Check if the JSON parsing succeeded
            if (root == NULL)
            {
                ESP_LOGE("JSON", "Failed to parse JSON data");
                return; // Return early if JSON parsing fails
            }
            cJSON *method = cJSON_GetObjectItem(root, "method");
            if (method == NULL || !cJSON_IsString(method))
            {
                ESP_LOGE("JSON", "No 'method' field or 'method' is not a string");
                cJSON_Delete(root); // Clean up the JSON object
                return;
            }
            char *typ = method->valuestring; // Now it's safe to access method->valuestring
            if (strcmp(typ, "COIL") == 0)
            {
                cJSON *params = cJSON_GetObjectItem(root, "params");
                if (params == NULL || !cJSON_IsObject(params))
                {
                    ESP_LOGE("JSON", "No 'value' field or 'value' is not a number");
                    cJSON_Delete(root); // Clean up the JSON object
                    return;
                }
                cJSON *value = cJSON_GetObjectItem(params, "state");
                cJSON *cidVal = cJSON_GetObjectItem(params, "cid");
                if (value == NULL || !cJSON_IsNumber(value) || cidVal == NULL || !cJSON_IsNumber(cidVal))
                {
                    ESP_LOGE("JSON", "No 'value' field or 'value' is not a number");
                    cJSON_Delete(root); // Clean up the JSON object
                    return;
                }
                int val = value->valueint; // Now it's safe to access value->valueint
                int cid = cidVal->valueint;
                master_write_coil(cid, val);
            }
             else if (strcmp(typ, "HOLDCOIL") == 0)
            {
                cJSON *params = cJSON_GetObjectItem(root, "params");
                if (params == NULL || !cJSON_IsObject(params))
                {
                    ESP_LOGE("JSON", "No 'value' field or 'value' is not a number");
                    cJSON_Delete(root); // Clean up the JSON object
                    return;
                }
                cJSON *value = cJSON_GetObjectItem(params, "state");
                cJSON *cidVal = cJSON_GetObjectItem(params, "cid");
                cJSON *nameVal = cJSON_GetObjectItem(params,"name");
                if (value == NULL || !cJSON_IsNumber(value) || cidVal == NULL || !cJSON_IsNumber(cidVal))
                {
                    ESP_LOGE("JSON", "No 'value' field or 'value' is not a number");
                    cJSON_Delete(root); // Clean up the JSON object
                    return;
                }
                int val = value->valueint; // Now it's safe to access value->valueint
                int cid = cidVal->valueint;
                char* name = nameVal->valuestring;
                master_write_holding_register_int(cid, val);
                write_response_int(cid);
            }
            else if (strcmp(typ, "HOLDINT") == 0)
            {
                 cJSON *params = cJSON_GetObjectItem(root, "params");
                if (params == NULL || !cJSON_IsObject(params))
                {
                    ESP_LOGE("JSON", "No 'value' field or 'value' is not a number 1");
                    cJSON_Delete(root); // Clean up the JSON object
                    return;
                }
                cJSON *value = cJSON_GetObjectItem(params, "values");
                cJSON *cidVal = cJSON_GetObjectItem(params, "cid");
                if (value == NULL || !cJSON_IsNumber(value) || cidVal == NULL || !cJSON_IsNumber(cidVal))
                {
                    ESP_LOGE("JSON", "No 'value' field or 'value' is not a number 2");
                    cJSON_Delete(root); // Clean up the JSON object
                    return;
                }
                int val = value->valueint; 
                int cid = cidVal->valueint;

                esp_err_t err  = master_write_holding_register_int(cid, val);

                if (err == ESP_OK)
                {
                    write_response_int(cid);
                }
                else
                {
                    ESP_LOGE(TAG,"Write holding error : %s , %d", esp_err_to_name(err), err);
                }
            } 
            else if(strcmp(typ, "HOLDFLOAT") == 0)
            {
                 cJSON *params = cJSON_GetObjectItem(root, "params");
                if (params == NULL || !cJSON_IsObject(params))
                {
                    ESP_LOGE("JSON", "No 'value' field or 'value' is not a number 1");
                    cJSON_Delete(root); // Clean up the JSON object
                    return;
                }
                cJSON *value = cJSON_GetObjectItem(params, "values");
                cJSON *cidVal = cJSON_GetObjectItem(params, "cid");
                if (value == NULL || !cJSON_IsNumber(value) || cidVal == NULL || !cJSON_IsNumber(cidVal))
                {
                    ESP_LOGE("JSON", "No 'value' field or 'value' is not a number 2");
                    cJSON_Delete(root); // Clean up the JSON object
                    return;
                }
                float val = value->valuedouble; 
                int cid = cidVal->valueint;

                esp_err_t err  = master_write_holding_register_float(cid, val);

                if (err == ESP_OK)
                {   

                    write_response_float(cid);
                }
                else
                {
                    ESP_LOGE(TAG,"Write holding error : %s , %d", esp_err_to_name(err), err);
                }
            }
            // write_data(typ, val); // Call your function
            cJSON_Delete(root); // Always free the JSON object when done
        }
        else if (strncmp(event->topic, "v1/devices/me/attributes", strlen("v1/devices/me/attributes")) == 0)
        {
            printf("Data received from attributes topic.\r\n");
        }
        else if (strncmp(event->topic, "v1/devices/me/attributes/response", event->topic_len) == 0)
        {
            printf("%s.\r\n", event->topic);
        }
        else
        {
            printf("%s.\r\n", event->topic);
            printf("Data received from unknown topic.\r\n");
        }
        break;
    case MQTT_EVENT_ERROR:
        ESP_LOGI(TAG, "MQTT_EVENT_ERROR");
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT)
        {
            ESP_LOGI(TAG, "Last error code reported from esp-tls: 0x%x", event->error_handle->esp_tls_last_esp_err);
            ESP_LOGI(TAG, "Last tls stack error number: 0x%x", event->error_handle->esp_tls_stack_err);
            ESP_LOGI(TAG, "Last captured errno : %d (%s)", event->error_handle->esp_transport_sock_errno,
                     strerror(event->error_handle->esp_transport_sock_errno));
        }
        else if (event->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED)
        {
            ESP_LOGI(TAG, "Connection refused error: 0x%x", event->error_handle->connect_return_code);
        }
        else
        {
            ESP_LOGW(TAG, "Unknown error type: 0x%x", event->error_handle->error_type);
        }
        break;
    default:
        ESP_LOGI(TAG, "Other event id:%d", event->event_id);
        break;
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
            .username = "gkb3vYDAwLHTG4UVYlTk"
        },
    };
    ESP_LOGI(TAG, "[APP] Free memory: %" PRIu32 " bytes", esp_get_free_heap_size());
    client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(client);
}

void publish_data_to_cloud(void *pvParameters) 
{
    for (;;) // Infinite loop
    {
        int min = master_read_holding_register(109);
        int sec = master_read_holding_register(108);

        if (is_fault || (min % time_interval == 0 && sec == 0))  
        {
            telemetry_json();
            attribute_json();
            if (is_fault) {
                is_fault = false;
            }
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
        fault_check(); 
        vTaskDelay(pdMS_TO_TICKS(1000)); 
    }
}

void telemetry_publish(char *data)
{
    int msg = esp_mqtt_client_publish(client, "v1/devices/me/telemetry", data, 0, 1, 0);
    if(msg == -1){
        ESP_LOGE(TAG, "Failed to publish telemetry data");
    }
    else{
        ESP_LOGI(TAG, "Telemetry data published successfully");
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
