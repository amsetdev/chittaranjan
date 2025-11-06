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
#include "parameters.h"
static const char *TAG = "mqtt";


// ADD THIS SECTION AT THE TOP OF mqtt.c (after all #includes)

#define DATA_FILE_PATH "/sdcard/data.json"
#define MAX_RETRIES 3
#define SYNC_TASK_STACK_SIZE 3072

static SemaphoreHandle_t sd_sync_semaphore = NULL;
static TaskHandle_t sync_task_handle = NULL;
static TaskHandle_t upload_task_handle = NULL;
static bool sync_in_progress = false;

// Forward declarations
void sync_data_to_mqtt(void *pvParameters);
void mqtt_sd_upload_task(void *pvParameters);
bool read_next_line_from_sd(FILE *file, char *line_buffer, size_t buffer_size);
esp_err_t delete_data_file(void);

// Check if SD card has previous data on boot
void check_sd_card_on_boot(void)
{
    FILE *file = fopen(DATA_FILE_PATH, "r");
    if (file) {
        int line_count = 0;
        char dummy[256];  // Reduced buffer size
        while (fgets(dummy, sizeof(dummy), file) != NULL) {
            if (strlen(dummy) > 1) {
                line_count++;
            }
        }
        fclose(file);
        
        if (line_count > 0) {
            ESP_LOGI(TAG, "Found %d previous records on SD card", line_count);
            ESP_LOGI(TAG, "Will upload to MQTT when connection is established");
        }
    }
}

// Initialize the sync system (call this once during startup)
void mqtt_sd_sync_init(void)
{
    // Only create semaphore once
    if (sd_sync_semaphore != NULL) {
        return;  // Already initialized
    }
    
    sd_sync_semaphore = xSemaphoreCreateBinary();
    if (sd_sync_semaphore == NULL) {
        ESP_LOGE(TAG, "Failed to create semaphore for SD sync");
        return;
    }
    ESP_LOGI(TAG, "SD sync system initialized. Free heap: %u", esp_get_free_heap_size());
    
    // Check for previous data on boot
    check_sd_card_on_boot();
}

// Append data to data.json file (called when MQTT disconnected)
void save_data_to_sd(const char *json_str)
{
    if (!json_str) {
        ESP_LOGE(TAG, "NULL json_str passed to save_data_to_sd");
        return;
    }

    FILE *file = fopen(DATA_FILE_PATH, "a");
    if (!file) {
        ESP_LOGE(TAG, "Failed to open data.json for appending (errno: %d)", errno);
        return;
    }

    if (fprintf(file, "%s\n", json_str) < 0) {
        ESP_LOGE(TAG, "Failed to write to data.json");
    }
    
    fflush(file);
    fclose(file);
    
    ESP_LOGI(TAG, "Data saved to SD card");
}

// Read and return one line at a time to minimize memory usage
bool read_next_line_from_sd(FILE *file, char *line_buffer, size_t buffer_size)
{
    if (!file || !line_buffer) {
        return false;
    }

    while (1) {
        if (fgets(line_buffer, buffer_size, file) == NULL) {
            return false;
        }

        // Remove trailing newline
        size_t len = strlen(line_buffer);
        if (len > 0 && line_buffer[len-1] == '\n') {
            line_buffer[len-1] = '\0';
        }

        // Skip empty lines - use loop instead of recursion
        if (strlen(line_buffer) > 0) {
            return true;
        }
    }
}

// Delete the data.json file after successful sync
esp_err_t delete_data_file(void)
{
    if (remove(DATA_FILE_PATH) == 0) {
        ESP_LOGI(TAG, "data.json deleted successfully");
        return ESP_OK;
    } else {
        ESP_LOGE(TAG, "Failed to delete data.json (errno: %d)", errno);
        return ESP_FAIL;
    }
}

// Optimized sync task - process one line at a time
void sync_data_to_mqtt(void *pvParameters)
{
    ESP_LOGI(TAG, "Starting MQTT data sync task");
    char line_buffer[2048];
    
    while (1) {
        // Wait for signal to sync (triggered when MQTT connects)
        if (xSemaphoreTake(sd_sync_semaphore, pdMS_TO_TICKS(10000)) != pdTRUE) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        if (!mqtt_connected || client == NULL) {
            ESP_LOGW(TAG, "MQTT not connected, waiting...");
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }

        if (sync_in_progress) {
            ESP_LOGW(TAG, "Sync already in progress");
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        sync_in_progress = true;
        ESP_LOGI(TAG, "Starting data sync from SD card");

        FILE *file = fopen(DATA_FILE_PATH, "r");
        if (!file) {
            ESP_LOGW(TAG, "data.json not found, nothing to sync");
            sync_in_progress = false;
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }

        int success_count = 0;
        int total_count = 0;

        // Process file line by line to minimize memory usage
        while (read_next_line_from_sd(file, line_buffer, sizeof(line_buffer))) {
            if (!mqtt_connected) {
                ESP_LOGW(TAG, "MQTT disconnected during sync, pausing...");
                break;
            }

            total_count++;

            // Publish directly without parsing
            int msg_id = esp_mqtt_client_publish(client, "v1/devices/me/telemetry", 
                                                 line_buffer, 0, 1, 0);
            if (msg_id > 0) {
                success_count++;
                ESP_LOGI(TAG, "Synced record %d (msg_id=%d)", success_count, msg_id);
            } else {
                ESP_LOGW(TAG, "Failed to publish record %d", total_count);
            }

            // Delay between publishes
            vTaskDelay(pdMS_TO_TICKS(500));

            // Periodically yield to prevent watchdog issues
            if (total_count % 10 == 0) {
                vTaskDelay(pdMS_TO_TICKS(100));
            }
        }

        fclose(file);

        // Delete file only if all records were published successfully
        if (success_count == total_count && total_count > 0) {
            if (delete_data_file() == ESP_OK) {
                ESP_LOGI(TAG, "All data synced successfully and file deleted");
            }
        } else if (total_count > 0) {
            ESP_LOGW(TAG, "Sync incomplete: %d/%d records published", 
                    success_count, total_count);
        }

        sync_in_progress = false;
        vTaskDelay(pdMS_TO_TICKS(5000));
    }

    vTaskDelete(NULL);
}

// Dedicated FreeRTOS task for uploading SD card data
void mqtt_sd_upload_task(void *pvParameters)
{
    ESP_LOGI(TAG, "SD card upload task started");
    char line_buffer[2048];
    
    FILE *file = fopen(DATA_FILE_PATH, "r");
    if (!file) {
        ESP_LOGW(TAG, "data.json not found, nothing to upload");
        upload_task_handle = NULL;
        vTaskDelete(NULL);
        return;
    }

    int success_count = 0;
    int total_count = 0;

    // Process file line by line
    while (read_next_line_from_sd(file, line_buffer, sizeof(line_buffer))) {
        if (!mqtt_connected) {
            ESP_LOGW(TAG, "MQTT disconnected during upload, stopping...");
            break;
        }

        total_count++;

        // Publish each line
        int msg_id = esp_mqtt_client_publish(client, "v1/devices/me/telemetry", 
                                             line_buffer, 0, 1, 0);
        if (msg_id > 0) {
            success_count++;
            ESP_LOGI(TAG, "Uploaded record %d/%d (msg_id=%d)", success_count, total_count, msg_id);
        } else {
            ESP_LOGW(TAG, "Failed to upload record %d", total_count);
        }

        // Delay between publishes
        vTaskDelay(pdMS_TO_TICKS(500));

        // Periodically yield to prevent watchdog issues
        if (total_count % 10 == 0) {
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }

    fclose(file);

    // Delete file only if all records were uploaded successfully
    if (success_count == total_count && total_count > 0) {
        if (delete_data_file() == ESP_OK) {
            ESP_LOGI(TAG, "All SD data uploaded successfully! File deleted");
        }
    } else if (total_count > 0) {
        ESP_LOGW(TAG, "Partial upload: %d/%d records uploaded", success_count, total_count);
    }

    ESP_LOGI(TAG, "SD card upload task completed");
    upload_task_handle = NULL;
    vTaskDelete(NULL);
}

// Call this when MQTT connects to start sync
void trigger_mqtt_data_sync(void)
{
    if (sd_sync_semaphore != NULL) {
        BaseType_t result = xSemaphoreGive(sd_sync_semaphore);
        if (result == pdTRUE) {
            ESP_LOGI(TAG, "Triggered MQTT data sync");
        } else {
            ESP_LOGW(TAG, "Failed to trigger sync - semaphore give failed");
        }
    } else {
        ESP_LOGE(TAG, "Semaphore not initialized");
    }
}

// Create the sync task (call during initialization)
void start_mqtt_sync_task(void)
{
    if (sync_task_handle == NULL) {
        BaseType_t result = xTaskCreate(sync_data_to_mqtt, "mqtt_sync_task", 
                                       SYNC_TASK_STACK_SIZE, NULL, 4, &sync_task_handle);
        if (result == pdPASS) {
            ESP_LOGI(TAG, "Sync task created successfully");
        } else {
            ESP_LOGE(TAG, "Failed to create sync task");
            sync_task_handle = NULL;
        }
    }
}

// Start SD card upload task - only one at a time
void start_sd_upload_task(void)
{
    // Don't create if already running
    if (upload_task_handle != NULL) {
        ESP_LOGW(TAG, "SD upload task already running");
        return;
    }
    
    ESP_LOGI(TAG, "Creating SD upload task. Free heap: %u", esp_get_free_heap_size());
    
    BaseType_t result = xTaskCreate(mqtt_sd_upload_task, "sd_upload_task", 
                                   SYNC_TASK_STACK_SIZE, NULL, 5, &upload_task_handle);
    if (result == pdPASS) {
        ESP_LOGI(TAG, "SD upload task created successfully");
    } else {
        ESP_LOGE(TAG, "Failed to create SD upload task - not enough memory");
        upload_task_handle = NULL;
    }
}

// Modified MQTT publish function with SD fallback
void mqtt_publish_all_modbus_data(cJSON *values_object)
{
    if (!values_object) {
        ESP_LOGE(TAG, "NULL values_object");
        return;
    }

    // Get timestamp
    struct tm timeinfo = getClock();
    uint64_t timestamp = mktime(&timeinfo) * 1000;

    // Build JSON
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
        int msg_id = esp_mqtt_client_publish(client, "v1/devices/me/telemetry", 
                                            json_str, 0, 1, 0);
        if (msg_id > 0) {
            ESP_LOGI(TAG, "Published to MQTT (msg_id=%d)", msg_id);
        } else {
            ESP_LOGW(TAG, "Failed to publish to MQTT, saving to SD");
            save_data_to_sd(json_str);
        }
    } else {
        ESP_LOGW(TAG, "MQTT not connected, saving to SD card");
        save_data_to_sd(json_str);
    }

    // Free memory
    free(json_str);
    cJSON_Delete(root);
}

// ===== END OF SD SYNC CODE =====
// ===== NOW REPLACE YOUR mqtt_event_handler MQTT_EVENT_CONNECTED section =====

// REPLACE THIS SECTION in mqtt_event_handler:
/*
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
        msg_id = esp_mqtt_client_subscribe(client, "v1/devices/me/rpc/request/+", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "v1/devices/me/attributes", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "v1/devices/me/attributes/response/+", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);
        mqtt_connected = true;
        process_all_files("/sdcard");
        // xTaskCreate(publish_sd_card_data, "publish_sd_card_data", 7168, "/sdcard", 7, NULL);
        break;
*/

// WITH THIS:
/*
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
        msg_id = esp_mqtt_client_subscribe(client, "v1/devices/me/rpc/request/+", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "v1/devices/me/attributes", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "v1/devices/me/attributes/response/+", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);
        
        mqtt_connected = true;
        
        // Upload any queued data from SD card
        start_sd_upload_task();
        
        // Optional: keep your existing function if needed
        // process_all_files("/sdcard");
        break;
*/

// ===== IN YOUR app_main() or initialization function, ADD THIS =====

void mqtt_init_all(void)
{
    ESP_LOGI(TAG, "Starting MQTT initialization. Free heap: %u", esp_get_free_heap_size());
    
    // Initialize SD card sync system (checks for previous data)
    mqtt_sd_sync_init();
    
    ESP_LOGI(TAG, "After SD init. Free heap: %u", esp_get_free_heap_size());
    
    // Create background sync task (listens for semaphore signal)
    start_mqtt_sync_task();
    
    ESP_LOGI(TAG, "After sync task. Free heap: %u", esp_get_free_heap_size());
    
    // Small delay to let tasks initialize
    vTaskDelay(pdMS_TO_TICKS(500));
    
    // Start MQTT
    mqtt_app_start();
}

// ===== ADD TO YOUR sdkconfig file =====
/*
# Disable heap task tracking to save memory
CONFIG_HEAP_TASK_TRACKING=n

# Reduce MQTT buffer sizes if needed
CONFIG_MQTT_BUFFER_SIZE=1024

# Optimize FreeRTOS memory
CONFIG_FREERTOS_ENABLE_STATIC_ALLOCATION=n
*/

esp_mqtt_client_handle_t client;
SemaphoreHandle_t fault_mutex;  // Add this line

int last_sent_minute;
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

volatile bool mqtt_connected = false;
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
        mqtt_connected = true;
        process_all_files("/sdcard");
        // xTaskCreate(publish_sd_card_data, "publish_sd_card_data", 7168, "/sdcard", 7, NULL);
        break;
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
        ESP_LOGI(TAG, "Reconnecting to MQTT server...  %d", is_connected);
        mqtt_connected = false;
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
            ESP_LOGI(TAG,"Event length %d: ", event->topic_len);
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
                uint8_t val = value->valueint; // Now it's safe to access value->valueint
                uint8_t cid = cidVal->valueint;
                
                
                master_write_coil(cid, val);
                write_response_coil(cid);
                // uint16_t request_id = atoi(event->topic + 27); // extract ID
                // send_rpc_response(cid, request_id);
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
            else if (strcmp(typ, "HOLDINT16") == 0) 
            {
                cJSON *params = cJSON_GetObjectItem(root, "params");
                if (params == NULL || !cJSON_IsObject(params))
                {
                    ESP_LOGE("JSON", "No 'params' field or 'params' is not an object.");
                    cJSON_Delete(root);
                    return;
                }

                cJSON *value = cJSON_GetObjectItem(params, "values");
                cJSON *cidVal = cJSON_GetObjectItem(params, "cid");

                if (value == NULL || !cJSON_IsNumber(value) || cidVal == NULL || !cJSON_IsNumber(cidVal))
                {
                    ESP_LOGE("JSON", "Missing or invalid 'value' or 'cid'.");
                    cJSON_Delete(root);
                    return;
                }

                uint16_t val = (uint16_t)value->valueint;
                uint16_t cid = (uint16_t)cidVal->valueint;

                esp_err_t err = master_write_holding_register_int16(cid, val);

                if (err == ESP_OK)
                {
                    write_response_int(cid);
                }
                else
                {
                    ESP_LOGE(TAG, "Write holding error: %s (%d)", esp_err_to_name(err), err);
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
            .address.uri = "mqtts://3c333a7049c6462bafb84074d95530fe.s1.eu.hivemq.cloud:8883",
            .verification.certificate = (const char *)mqtt_eclipseprojects_io_pem_start
        },
        .credentials = {
            .username = "prasad",
            .authentication.password = "prasad#12$A"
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
void fault_task(void *pvParameters) {
    while (1) {
        bool fault_detected = fault_check();  // Function that checks 14 Modbus registers

        // Update only if the value changes (reduces unnecessary mutex locks)
        if (fault_detected != is_fault) {  
            xSemaphoreTake(fault_mutex, portMAX_DELAY);
            is_fault = fault_detected;
            xSemaphoreGive(fault_mutex);
        }
        vTaskDelay(pdMS_TO_TICKS(5000));  // Check faults every 1 second
    }
}

// Task to publish data every 10 seconds or when a fault occurs
void publish_data(void *pvParameters)
 {
    printf("Publish data task started.0......................................................\n");
    //  last_sent_minute = -1;  // Initialize to an invalid minute
    for (;;) {   
        struct tm timeinfo = getClock();
        printf("Time: %d:%d:%d\n", timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);

        bool fault_copy = false;
        // Check if fault_mutex is valid before using it
        xSemaphoreTake(fault_mutex, portMAX_DELAY);
        fault_copy = is_fault;
        xSemaphoreGive(fault_mutex);

        if (is_fault || (timeinfo.tm_min % 5 == 0 && timeinfo.tm_sec <= 2 && last_sent_minute != timeinfo.tm_min)) {   
            timeinfo.tm_sec = 0;  // Round down to start of the minute
            uint64_t timestamp = mktime(&timeinfo) * 1000;
            printf("Timestamp: %lld\n", timestamp);
            telemetry_json(timestamp);
            last_sent_minute = timeinfo.tm_min;
            if (is_fault) {
                xSemaphoreTake(fault_mutex, portMAX_DELAY);
                is_fault = false;
                xSemaphoreGive(fault_mutex);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(500));  // Main loop runs every 100ms
    }
}


// void mqtt_publish_all_modbus_data(cJSON *values_object)
// {
//     if (!mqtt_connected || client == NULL) {
//         ESP_LOGW(TAG, "MQTT not connected, skipping publish");
//         return;
//     }

//     // Get timestamp using struct timeval for better precision
//     // struct timeval tv;
//     // gettimeofday(&tv, NULL);
//     // uint64_t timestamp = ((uint64_t)tv.tv_sec) * 1000 + (tv.tv_usec / 1000);
//     struct tm timeinfo = getClock();
//     uint64_t timestamp = mktime(&timeinfo) * 1000;

//     // Build JSON
//     cJSON *root = cJSON_CreateObject();
//     cJSON_AddNumberToObject(root, "ts", timestamp);
//     cJSON_AddItemToObject(root, "values", values_object);

//     char *json_str = cJSON_PrintUnformatted(root);

//     // Publish
//     int msg_id = esp_mqtt_client_publish(client, "v1/devices/me/telemetry", json_str, 0, 1, 0);
//     ESP_LOGI(TAG, "Published: %s (msg_id=%d)", json_str, msg_id);

//     // Free memory
//     cJSON_Delete(root);
//     free(json_str);
// }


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

void send_rpc_response(uint8_t cid, uint16_t request_id)
{
    cJSON *root = cJSON_CreateObject();
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }

    bool val = master_read_coil(cid);
    cJSON_AddBoolToObject(root, device_parameters[cid].param_key, val);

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
