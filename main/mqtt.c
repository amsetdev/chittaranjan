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
//#include <inttypes.h>
#include <inttypes.h>

#define SD_BASE_PATH "/sdcard"
#define MAX_RETRIES 3
#define SYNC_TASK_STACK_SIZE 4096
#define MAX_FILES_TO_PROCESS 50
#define UPLOAD_TIMEOUT_MS 5000
#define BATCH_UPLOAD_COUNT 10

static SemaphoreHandle_t sd_sync_semaphore = NULL;
static TaskHandle_t upload_task_handle = NULL;
static SemaphoreHandle_t file_access_mutex = NULL;

// Forward declarations
//void perform_ota_update(void);  // Function declaration
void sync_data_to_mqtt(void *pvParameters);
void mqtt_sd_upload_task(void *pvParameters);
bool read_next_line_from_sd(FILE *file, char *line_buffer, size_t buffer_size);
esp_err_t delete_data_file(const char *filepath);
char* generate_log_filename(uint64_t timestamp);
void get_all_log_files(char ***files, int *file_count);

// Generate timestamp-based filename
char* generate_log_filename(uint64_t timestamp)
{
    char *filename = (char *)malloc(256);
    if (filename == NULL) {
        ESP_LOGE(TAG, "Failed to allocate memory for filename");
        return NULL;
    }
    
    snprintf(filename, 256, "%s/%llu.json", SD_BASE_PATH, timestamp);
    return filename;
}

// Get all log files from SD card, sorted by timestamp (oldest first)
void get_all_log_files(char ***files, int *file_count)
{
    if (!files || !file_count) {
        return;
    }
    
    *file_count = 0;
    DIR *dir = opendir(SD_BASE_PATH);
    
    if (!dir) {
        ESP_LOGE(TAG, "Failed to open SD directory: %s", SD_BASE_PATH);
        *files = NULL;
        return;
    }

    // Allocate array for filenames
    char **file_array = (char **)malloc(sizeof(char *) * MAX_FILES_TO_PROCESS);
    if (!file_array) {
        ESP_LOGE(TAG, "Failed to allocate file array");
        closedir(dir);
        return;
    }

    struct dirent *entry;
    struct {
        char *name;
        uint64_t timestamp;
    } *temp_files = (void *)malloc(sizeof(struct {
        char *name;
        uint64_t timestamp;
    }) * MAX_FILES_TO_PROCESS);

    int temp_count = 0;

    // Read all .json files
    while ((entry = readdir(dir)) != NULL && temp_count < MAX_FILES_TO_PROCESS) {
        size_t len = strlen(entry->d_name);
        
        // Check if file ends with .json
        if (len > 5 && strcmp(&entry->d_name[len - 5], ".json") == 0) {
            uint64_t timestamp = 0;
            if (sscanf(entry->d_name, "%llu.json", &timestamp) == 1) {
                temp_files[temp_count].name = (char *)malloc(strlen(entry->d_name) + 1);
                if (temp_files[temp_count].name) {
                    strcpy(temp_files[temp_count].name, entry->d_name);
                    temp_files[temp_count].timestamp = timestamp;
                    temp_count++;
                }
            }
        }
    }
    closedir(dir);

    // Sort files by timestamp (oldest first)
    for (int i = 0; i < temp_count - 1; i++) {
        for (int j = 0; j < temp_count - i - 1; j++) {
            if (temp_files[j].timestamp > temp_files[j + 1].timestamp) {
                // Swap
                char *temp_name = temp_files[j].name;
                uint64_t temp_ts = temp_files[j].timestamp;
                
                temp_files[j].name = temp_files[j + 1].name;
                temp_files[j].timestamp = temp_files[j + 1].timestamp;
                
                temp_files[j + 1].name = temp_name;
                temp_files[j + 1].timestamp = temp_ts;
            }
        }
    }

    // Copy to output array
    for (int i = 0; i < temp_count; i++) {
        file_array[i] = (char *)malloc(256);
        if (file_array[i]) {
            snprintf(file_array[i], 256, "%s/%s", SD_BASE_PATH, temp_files[i].name);
        }
        free(temp_files[i].name);
    }
    free(temp_files);

    *files = file_array;
    *file_count = temp_count;
    
    ESP_LOGI(TAG, "Found %d log files to process", temp_count);
}

// Check if SD card has previous data on boot
void check_sd_card_on_boot(void)
{
    DIR *dir = opendir(SD_BASE_PATH);
    if (!dir) {
        ESP_LOGI(TAG, "SD card not available or empty");
        return;
    }

    int file_count = 0;
    struct dirent *entry;
    
    while ((entry = readdir(dir)) != NULL) {
        size_t len = strlen(entry->d_name);
        if (len > 5 && strcmp(&entry->d_name[len - 5], ".json") == 0) {
            file_count++;
        }
    }
    closedir(dir);
    
    if (file_count > 0) {
        ESP_LOGI(TAG, "Found %d previous log files on SD card", file_count);
        ESP_LOGI(TAG, "Will upload to MQTT when connection is established");
    }
}

void mqtt_sd_sync_init(void)
{
    // Create semaphores only once
    if (sd_sync_semaphore == NULL) {
        sd_sync_semaphore = xSemaphoreCreateBinary();
        if (sd_sync_semaphore == NULL) {
            ESP_LOGE(TAG, "CRITICAL: Failed to create semaphore for SD sync");
            return;
        }
        ESP_LOGI(TAG, "SD sync semaphore created");
    }

    if (file_access_mutex == NULL) {
        file_access_mutex = xSemaphoreCreateMutex();
        if (file_access_mutex == NULL) {
            ESP_LOGE(TAG, "CRITICAL: Failed to create file access mutex");
            return;
        }
        ESP_LOGI(TAG, "File access mutex created");
    }
    
    ESP_LOGI(TAG, "SD sync system initialized. Free heap: %u", esp_get_free_heap_size());
    check_sd_card_on_boot();
}

void save_data_to_sd(const char *json_str, uint64_t timestamp)
{
    if (!json_str) {
        ESP_LOGE(TAG, "NULL json_str passed to save_data_to_sd");
        return;
    }

    // If mutex not initialized, initialize it now
    if (file_access_mutex == NULL) {
        ESP_LOGW(TAG, "Mutex not initialized in save_data_to_sd, attempting to init");
        mqtt_sd_sync_init();
        
        if (file_access_mutex == NULL) {
            ESP_LOGE(TAG, "CRITICAL: Could not initialize mutex in save_data_to_sd");
            return;
        }
    }

    // Acquire mutex with timeout
    if (xSemaphoreTake(file_access_mutex, pdMS_TO_TICKS(2000)) != pdTRUE) {
        ESP_LOGW(TAG, "Failed to acquire file mutex within 2 seconds");
        return;
    }

    char *filepath = generate_log_filename(timestamp);
    if (!filepath) {
        xSemaphoreGive(file_access_mutex);
        return;
    }

    FILE *file = fopen(filepath, "a");
    if (!file) {
        ESP_LOGE(TAG, "Failed to open %s (errno: %d)", filepath, errno);
        free(filepath);
        xSemaphoreGive(file_access_mutex);
        return;
    }

    if (fprintf(file, "%s\n", json_str) < 0) {
        ESP_LOGE(TAG, "Failed to write to %s", filepath);
    } else {
        ESP_LOGD(TAG, "Data saved to %s", filepath);
    }
    
    fflush(file);
    fclose(file);
    free(filepath);
    xSemaphoreGive(file_access_mutex);
}
// Read next line from SD file
bool read_next_line_from_sd(FILE *file, char *line_buffer, size_t buffer_size)
{
    if (!file || !line_buffer) {
        return false;
    }

    while (1) {
        if (fgets(line_buffer, buffer_size, file) == NULL) {
            return false;
        }

        size_t len = strlen(line_buffer);
        if (len > 0 && line_buffer[len - 1] == '\n') {
            line_buffer[len - 1] = '\0';
        }

        if (strlen(line_buffer) > 0) {
            return true;
        }
    }
}

esp_err_t delete_data_file(const char *filepath)
{
    if (!filepath) {
        ESP_LOGE(TAG, "Invalid filepath passed to delete_data_file");
        return ESP_FAIL;
    }

    // Check if mutex is initialized
    if (file_access_mutex == NULL) {
        ESP_LOGE(TAG, "CRITICAL: File access mutex not initialized! Cannot safely delete %s", filepath);
        return ESP_FAIL;
    }

    // Try to acquire mutex with timeout
    if (xSemaphoreTake(file_access_mutex, pdMS_TO_TICKS(2000)) != pdTRUE) {
        ESP_LOGE(TAG, "TIMEOUT: Failed to acquire mutex for file deletion");
        return ESP_FAIL;
    }

    esp_err_t result = ESP_FAIL;
    if (remove(filepath) == 0) {
        ESP_LOGI(TAG, "File deleted successfully: %s", filepath);
        result = ESP_OK;
    } else {
        ESP_LOGE(TAG, "Failed to delete %s (errno: %d)", filepath, errno);
        result = ESP_FAIL;
    }
    
    xSemaphoreGive(file_access_mutex);
    return result;
}


// Enhanced MQTT upload with retry logic and batch processing
// Files upload one by one with 10-second gap between each file
void mqtt_sd_upload_task(void *pvParameters)
{
    ESP_LOGI(TAG, "SD card upload task started. Free heap: %u", esp_get_free_heap_size());
    
    char **files = NULL;
    int file_count = 0;
    
    get_all_log_files(&files, &file_count);
    
    if (file_count == 0) {
        ESP_LOGI(TAG, "No log files found to upload");
        upload_task_handle = NULL;
        vTaskDelete(NULL);
        return;
    }

    char *line_buffer = (char *)malloc(2048);
    if (!line_buffer) {
        ESP_LOGE(TAG, "Failed to allocate line buffer");
        for (int i = 0; i < file_count; i++) {
            free(files[i]);
        }
        free(files);
        upload_task_handle = NULL;
        vTaskDelete(NULL);
        return;
    }

    int total_success = 0;
    int total_failed = 0;
    int files_completed = 0;

    // Process each file
    for (int file_idx = 0; file_idx < file_count; file_idx++) {
        char *filepath = files[file_idx];
        
        ESP_LOGI(TAG, "Processing file %d/%d: %s", file_idx + 1, file_count, filepath);

        FILE *file = fopen(filepath, "r");
        if (!file) {
            ESP_LOGW(TAG, "Failed to open file: %s", filepath);
            total_failed++;
            continue;
        }

        int file_success = 0;
        int file_total = 0;
        int batch_count = 0;

        // Process file line by line
        while (read_next_line_from_sd(file, line_buffer, 2048)) {
            
            // Check MQTT connection
            if (!mqtt_connected) {
                ESP_LOGW(TAG, "MQTT disconnected, stopping upload");
                fclose(file);
                free(line_buffer);
                
                // Free file array
                for (int i = 0; i < file_count; i++) {
                    free(files[i]);
                }
                free(files);
                
                upload_task_handle = NULL;
                vTaskDelete(NULL);
                return;
            }

            file_total++;
            int retry_count = 0;
            bool published = false;

            // Retry logic for each record
            while (retry_count < MAX_RETRIES && !published) {
                int msg_id = esp_mqtt_client_publish(
                    client, 
                    "v1/devices/me/telemetry", 
                    line_buffer, 
                    0, 
                    1, 
                    0
                );

                if (msg_id > 0) {
                    file_success++;
                    total_success++;
                    published = true;
                    ESP_LOGD(TAG, "Uploaded record %d/%d (msg_id=%d)", 
                            file_success, file_total, msg_id);
                } else {
                    retry_count++;
                    if (retry_count < MAX_RETRIES) {
                        ESP_LOGW(TAG, "Publish failed, retrying (%d/%d)...", 
                                retry_count, MAX_RETRIES);
                        vTaskDelay(pdMS_TO_TICKS(500));
                    } else {
                        total_failed++;
                        ESP_LOGE(TAG, "Failed to upload record after %d retries", MAX_RETRIES);
                    }
                }
            }

            batch_count++;
            
            // Batch delay to prevent MQTT overload
            if (batch_count % BATCH_UPLOAD_COUNT == 0) {
                vTaskDelay(pdMS_TO_TICKS(1000));
            } else {
                vTaskDelay(pdMS_TO_TICKS(100));
            }

            // Feed watchdog
            vTaskDelay(pdMS_TO_TICKS(0));
        }

        fclose(file);

        // Delete file only if all records uploaded successfully
        if (file_success == file_total && file_total > 0) {
            if (delete_data_file(filepath) == ESP_OK) {
                files_completed++;
                ESP_LOGI(TAG, "File uploaded and deleted: %s (%d records)", 
                        filepath, file_total);
            }
        } else if (file_total > 0) {
            ESP_LOGW(TAG, "Partial upload for %s: %d/%d records. File kept for retry.", 
                    filepath, file_success, file_total);
        }

        // Wait 10 seconds before processing next file
        if (file_idx < file_count - 1) {
            ESP_LOGI(TAG, "Waiting 10 seconds before processing next file...");
            vTaskDelay(pdMS_TO_TICKS(10000));
        }
    }

    free(line_buffer);
    
    // Free file array
    for (int i = 0; i < file_count; i++) {
        free(files[i]);
    }
    free(files);

    ESP_LOGI(TAG, "Upload complete: %d files finished, %d records succeeded, %d failed", 
            files_completed, total_success, total_failed);
    
    upload_task_handle = NULL;
    vTaskDelete(NULL);
}
void start_sd_upload_task(void)
{
    if (upload_task_handle != NULL) {
        ESP_LOGW(TAG, "SD upload task already running");
        return;
    }
    
    // Ensure mutex is initialized before starting task
    if (file_access_mutex == NULL) {
        ESP_LOGE(TAG, "CRITICAL: Cannot start upload task - mutex not initialized!");
        mqtt_sd_sync_init();
    }
    
    ESP_LOGI(TAG, "Creating SD upload task. Free heap: %u", esp_get_free_heap_size());
    
    BaseType_t result = xTaskCreate(mqtt_sd_upload_task, "sd_upload_task", 
                                   SYNC_TASK_STACK_SIZE, NULL, 5, &upload_task_handle);
    if (result == pdPASS) {
        ESP_LOGI(TAG, "SD upload task created successfully");
    } else {
        ESP_LOGE(TAG, "CRITICAL: Failed to create SD upload task");
        upload_task_handle = NULL;
    }
}
void mqtt_sync_init(void)
{
    ESP_LOGI(TAG, "MQTT sync requested");
    start_sd_upload_task();

}

// Task parameters structure (add near the top with other static variables)
typedef struct {
    cJSON *root;
    char *json_str;
    uint64_t timestamp;
    bool data_ready;
} mqtt_publish_params_t;

// Global variable to hold current data
static mqtt_publish_params_t mqtt_data = {
    .root = NULL,
    .json_str = NULL,
    .timestamp = 0,
    .data_ready = false
};

void mqtt_publish_task(void *pvParameters)
{
    ESP_LOGI(TAG, "MQTT publish task started");
    
    while (1) {
        struct tm timeinfo = getClock();
        
        // Check if it's time to publish (every 5 minutes: 0, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55)
        if ((timeinfo.tm_min % 5 == 0) && (last_sent_minute != timeinfo.tm_min)) {
            
            if (mqtt_data.data_ready && mqtt_data.json_str != NULL) {
                
                if (mqtt_connected && client != NULL) {
                    int msg_id = esp_mqtt_client_publish(
                        client, 
                        "v1/devices/me/telemetry", 
                        mqtt_data.json_str, 
                        0, 
                        1, 
                        0
                    );
                    
                    if (msg_id > 0) {
                        ESP_LOGI(TAG, "Published to MQTT (msg_id=%d, ts=%llu)", 
                                msg_id, mqtt_data.timestamp);
                    } else {
                        ESP_LOGW(TAG, "Failed to publish to MQTT, saving to SD");
                        save_data_to_sd(mqtt_data.json_str, mqtt_data.timestamp);
                    }
                } else {
                    ESP_LOGW(TAG, "MQTT not connected, saving to SD card");
                    save_data_to_sd(mqtt_data.json_str, mqtt_data.timestamp);
                }
                
                // Trigger sync after publishing
                mqtt_sync_init();
                
            } else {
                ESP_LOGW(TAG, "No data ready to publish at minute %d", timeinfo.tm_min);
            }
            
            last_sent_minute = timeinfo.tm_min;
        }
        
        // Check every 30 seconds to catch the 5-minute mark
        vTaskDelay(pdMS_TO_TICKS(30000));
    }
}

void mqtt_prepare_data(cJSON *values_object)
{
    if (!values_object) {
        ESP_LOGE(TAG, "NULL values_object");
        return;
    }
    
    // Free old data if exists
    if (mqtt_data.json_str != NULL) {
        free(mqtt_data.json_str);
        mqtt_data.json_str = NULL;
    }
    
    if (mqtt_data.root != NULL) {
        cJSON_Delete(mqtt_data.root);
        mqtt_data.root = NULL;
    }
    
    // Create new JSON with current timestamp
    struct tm timeinfo = getClock();
    mqtt_data.timestamp = mktime(&timeinfo) * 1000;
    
    mqtt_data.root = cJSON_CreateObject();
    if (!mqtt_data.root) {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }
    
    cJSON_AddNumberToObject(mqtt_data.root, "ts", mqtt_data.timestamp);
    cJSON_AddItemToObject(mqtt_data.root, "values", values_object);
    
    mqtt_data.json_str = cJSON_PrintUnformatted(mqtt_data.root);
    if (!mqtt_data.json_str) {
        ESP_LOGE(TAG, "Failed to print JSON");
        cJSON_Delete(mqtt_data.root);
        mqtt_data.root = NULL;
        return;
    }
    
    mqtt_data.data_ready = true;
    ESP_LOGI(TAG, "Data prepared for next publish cycle (ts=%llu)", mqtt_data.timestamp);
}

void mqtt_publish_all_modbus_data(cJSON *values_object)
{
    mqtt_prepare_data(values_object);
}

//ONLY FOR SC_CARD TESTING
// // SD Card Testing Function - Saves file every 5 seconds in a loop
// void mqtt_publish_all_modbus_data(cJSON *values_object)
// {
//     struct tm timeinfo = getClock();
//     uint64_t timestamp = mktime(&timeinfo) * 1000;

//     if (timeinfo.tm_min % 1 == 0) {
//         if (!values_object) {
//             ESP_LOGE(TAG, "NULL values_object");
//             return;
//         }

//         cJSON *root = cJSON_CreateObject();
//         if (!root) {
//             ESP_LOGE(TAG, "Failed to create JSON object");
//             return;
//         }

//         cJSON_AddNumberToObject(root, "ts", timestamp);
//         cJSON_AddItemToObject(root, "values", values_object);

//         char *json_str = cJSON_PrintUnformatted(root);
//         if (!json_str) {
//             ESP_LOGE(TAG, "Failed to print JSON");
//             cJSON_Delete(root);
//             return;
//         }

//         if (mqtt_connected && client != NULL) {
//             int msg_id = esp_mqtt_client_publish(
//                 client, 
//                 "v1/devices/me/telemetry", 
//                 json_str, 
//                 0, 
//                 1, 
//                 0
//             );
            
//             if (msg_id > 0) {
//                 ESP_LOGI(TAG, "Published to MQTT (msg_id=%d, ts=%llu)", msg_id, timestamp);
//             } else {
//                 ESP_LOGW(TAG, "Failed to publish to MQTT, saving to SD");
//                 save_data_to_sd(json_str, timestamp);
//             }
//         } else {
//             ESP_LOGW(TAG, "MQTT not connected, saving to SD card");
//             save_data_to_sd(json_str, timestamp);
//         }

//         // **SD CARD TESTING LOOP - Saves new file every 5 seconds**
//         ESP_LOGI(TAG, "Starting SD card test - saving files every 5 seconds");
//         int file_count = 0;
//         while (1) {
//             vTaskDelay(pdMS_TO_TICKS(5000)); // Wait 5 seconds
            
//             // Update timestamp for new file
//             timeinfo = getClock();
//             uint64_t new_timestamp = mktime(&timeinfo) * 1000;
            
//             ESP_LOGI(TAG, "Saving file #%d to SD card (ts=%llu)", ++file_count, new_timestamp);
//             save_data_to_sd(json_str, new_timestamp);
            
//             // Optional: Break after certain number of files (for testing)
//             // if (file_count >= 10) break;
//         }

//         free(json_str);
//         cJSON_Delete(root);
//     } else {
//         // Trigger sync when appropriate
//         mqtt_sync_init();
//     }
// }
void mqtt_init_all(void)
{
    ESP_LOGI(TAG, "Starting MQTT initialization. Free heap: %u", esp_get_free_heap_size());
    
    // CRITICAL: Initialize SD sync FIRST, before anything else
    mqtt_sd_sync_init();
    
    // Wait to ensure semaphores are created
    vTaskDelay(pdMS_TO_TICKS(100));
    
    // Verify initialization
    if (file_access_mutex == NULL) {
        ESP_LOGE(TAG, "CRITICAL: Mutex still NULL after init!");
        return;
    }
    
    ESP_LOGI(TAG, "After SD init. Free heap: %u", esp_get_free_heap_size());
    
    vTaskDelay(pdMS_TO_TICKS(500));
    
    mqtt_app_start();
}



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
        //mqtt_sync_init();
        // process_all_files("/sdcard");
        // xTaskCreate(publish_sd_card_data, "publish_sd_card_data", 2168, "/sdcard", 7, NULL);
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
        
        // Handle RPC request topic
        if (strncmp(event->topic, "v1/devices/me/rpc/request/", strlen("v1/devices/me/rpc/request/")) == 0)
        {
            printf("Data received from RPC request topic.\r\n");
            cJSON *root = cJSON_ParseWithLength(event->data, event->data_len);
            ESP_LOGI(TAG,"Event length %d: ", event->topic_len);
            
            // Check if the JSON parsing succeeded
            if (root == NULL)
            {
                ESP_LOGE("JSON", "Failed to parse JSON data");
                return;
            }
            
            // First check if this is a standard RPC request with "method" field
            cJSON *method = cJSON_GetObjectItem(root, "method");
            if (method != NULL && cJSON_IsString(method))
            {
                char *typ = method->valuestring;
                
                // Handle COIL method
                if (strcmp(typ, "COIL") == 0)
                {
                    cJSON *params = cJSON_GetObjectItem(root, "params");
                    if (params == NULL || !cJSON_IsObject(params))
                    {
                        ESP_LOGE("JSON", "No 'params' field or 'params' is not an object");
                        cJSON_Delete(root);
                        return;
                    }
                    
                    cJSON *value = cJSON_GetObjectItem(params, "state");
                    cJSON *cidVal = cJSON_GetObjectItem(params, "cid");
                    
                    if (value == NULL || !cJSON_IsNumber(value) || cidVal == NULL || !cJSON_IsNumber(cidVal))
                    {
                        ESP_LOGE("JSON", "No 'value' or 'cid' field or they are not numbers");
                        cJSON_Delete(root);
                        return;
                    }
                    
                    uint8_t val = value->valueint;
                    uint8_t cid = cidVal->valueint;
                    
                    master_write_coil(cid, val);
                    write_response_coil(cid);
                }
                // Handle HOLDCOIL method
                else if (strcmp(typ, "HOLDCOIL") == 0)
                {
                    cJSON *params = cJSON_GetObjectItem(root, "params");
                    if (params == NULL || !cJSON_IsObject(params))
                    {
                        ESP_LOGE("JSON", "No 'params' field or 'params' is not an object");
                        cJSON_Delete(root);
                        return;
                    }
                    
                    cJSON *value = cJSON_GetObjectItem(params, "state");
                    cJSON *cidVal = cJSON_GetObjectItem(params, "cid");
                    cJSON *nameVal = cJSON_GetObjectItem(params, "name");
                    
                    if (value == NULL || !cJSON_IsNumber(value) || cidVal == NULL || !cJSON_IsNumber(cidVal))
                    {
                        ESP_LOGE("JSON", "No 'value' or 'cid' field or they are not numbers");
                        cJSON_Delete(root);
                        return;
                    }
                    
                    int val = value->valueint;
                    int cid = cidVal->valueint;
                    char* name = nameVal->valuestring;
                    
                    master_write_holding_register_int(cid, val);
                    write_response_int(cid);
                }
                // Handle HOLDINT method
                else if (strcmp(typ, "HOLDINT") == 0)
                {
                    cJSON *params = cJSON_GetObjectItem(root, "params");
                    if (params == NULL || !cJSON_IsObject(params))
                    {
                        ESP_LOGE("JSON", "No 'params' field or 'params' is not an object");
                        cJSON_Delete(root);
                        return;
                    }
                    
                    cJSON *value = cJSON_GetObjectItem(params, "values");
                    cJSON *cidVal = cJSON_GetObjectItem(params, "cid");
                    
                    if (value == NULL || !cJSON_IsNumber(value) || cidVal == NULL || !cJSON_IsNumber(cidVal))
                    {
                        ESP_LOGE("JSON", "No 'value' or 'cid' field or they are not numbers");
                        cJSON_Delete(root);
                        return;
                    }
                    
                    int val = value->valueint; 
                    int cid = cidVal->valueint;

                    esp_err_t err = master_write_holding_register_int(cid, val);

                    if (err == ESP_OK)
                    {
                        write_response_int(cid);
                    }
                    else
                    {
                        ESP_LOGE(TAG, "Write holding error: %s, %d", esp_err_to_name(err), err);
                    }
                }
                // Handle HOLDINT16 method
                else if (strcmp(typ, "HOLDINT16") == 0) 
                {
                    cJSON *params = cJSON_GetObjectItem(root, "params");
                    if (params == NULL || !cJSON_IsObject(params))
                    {
                        ESP_LOGE("JSON", "No 'params' field or 'params' is not an object");
                        cJSON_Delete(root);
                        return;
                    }

                    cJSON *value = cJSON_GetObjectItem(params, "values");
                    cJSON *cidVal = cJSON_GetObjectItem(params, "cid");

                    if (value == NULL || !cJSON_IsNumber(value) || cidVal == NULL || !cJSON_IsNumber(cidVal))
                    {
                        ESP_LOGE("JSON", "Missing or invalid 'value' or 'cid'");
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
                // Handle HOLDFLOAT method
                else if (strcmp(typ, "HOLDFLOAT") == 0)
                {
                    cJSON *params = cJSON_GetObjectItem(root, "params");
                    if (params == NULL || !cJSON_IsObject(params))
                    {
                        ESP_LOGE("JSON", "No 'params' field or 'params' is not an object");
                        cJSON_Delete(root);
                        return;
                    }
                    
                    cJSON *value = cJSON_GetObjectItem(params, "values");
                    cJSON *cidVal = cJSON_GetObjectItem(params, "cid");
                    
                    if (value == NULL || !cJSON_IsNumber(value) || cidVal == NULL || !cJSON_IsNumber(cidVal))
                    {
                        ESP_LOGE("JSON", "No 'value' or 'cid' field or they are not numbers");
                        cJSON_Delete(root);
                        return;
                    }
                    
                    float val = value->valuedouble; 
                    int cid = cidVal->valueint;

                    esp_err_t err = master_write_holding_register_float(cid, val);

                    if (err == ESP_OK)
                    {   
                        write_response_float(cid);
                    }
                    else
                    {
                        ESP_LOGE(TAG, "Write holding error: %s, %d", esp_err_to_name(err), err);
                    }
                }
                else
                {
                    ESP_LOGW(TAG, "Unknown RPC method: %s", typ);
                }
            }
            // Check if this is a oneM2M OTA message that was sent to RPC topic by mistake
            else
            {
                cJSON *op = cJSON_GetObjectItem(root, "op");
                cJSON *pc = cJSON_GetObjectItem(root, "pc");
                
                // Detect oneM2M message structure
                if (op != NULL && cJSON_IsNumber(op) && pc != NULL && cJSON_IsObject(pc))
                {
                    ESP_LOGI(TAG, "=== ONEMM MESSAGE DETECTED IN RPC TOPIC ===");
                    ESP_LOGI(TAG, "oneM2M message with op=%d", op->valueint);
                    
                    // ONLY trigger OTA update when op is exactly 5
                    if (op->valueint == 5)
                    {
                        ESP_LOGI(TAG, "=== OTA UPDATE TRIGGERED (op=5) ===");
                        
                        // Navigate: pc -> m2m:sgn -> nev -> rep -> mad:updFe -> url
                        cJSON *m2m_sgn = cJSON_GetObjectItem(pc, "m2m:sgn");
                        if (m2m_sgn == NULL)
                        {
                            ESP_LOGE(TAG, "m2m:sgn field not found");
                            cJSON_Delete(root);
                            return;
                        }
                        ESP_LOGI(TAG, "✓ m2m:sgn field found");
                        
                        cJSON *nev = cJSON_GetObjectItem(m2m_sgn, "nev");
                        if (nev == NULL)
                        {
                            ESP_LOGE(TAG, "nev field not found");
                            cJSON_Delete(root);
                            return;
                        }
                        ESP_LOGI(TAG, "✓ nev field found");
                        
                        cJSON *rep = cJSON_GetObjectItem(nev, "rep");
                        if (rep == NULL)
                        {
                            ESP_LOGE(TAG, "rep field not found");
                            cJSON_Delete(root);
                            return;
                        }
                        ESP_LOGI(TAG, "✓ rep field found");
                        
                        cJSON *mad_updFe = cJSON_GetObjectItem(rep, "mad:updFe");
                        if (mad_updFe == NULL)
                        {
                            ESP_LOGE(TAG, "mad:updFe field not found");
                            cJSON_Delete(root);
                            return;
                        }
                        ESP_LOGI(TAG, "✓ mad:updFe field found");
                        
                        cJSON *url = cJSON_GetObjectItem(mad_updFe, "url");
                        if (url == NULL)
                        {
                            ESP_LOGE(TAG, "URL field not found");
                            cJSON_Delete(root);
                            return;
                        }
                        
                        if (!cJSON_IsString(url) || url->valuestring == NULL)
                        {
                            ESP_LOGE(TAG, "URL field is not a valid string");
                            cJSON_Delete(root);
                            return;
                        }
                        
                        // Extract the firmware URL
                        char *Firmware_url = url->valuestring;
                        ESP_LOGI(TAG, "");
                        ESP_LOGI(TAG, "╔════════════════════════════════════════╗");
                        ESP_LOGI(TAG, "║     FIRMWARE URL EXTRACTED             ║");
                        ESP_LOGI(TAG, "╠════════════════════════════════════════╣");
                        ESP_LOGI(TAG, "║ URL: %s", Firmware_url);
                        ESP_LOGI(TAG, "╚════════════════════════════════════════╝");
                        ESP_LOGI(TAG, "");
                        
                        // Call OTA init function
                        ESP_LOGI(TAG, ">>> Initiating OTA Update from RPC topic...//////////////////////////////////////////////////////////////////////////////");
                        // ota_init(Firmware_url);
                        //perform_ota_update();
                        ESP_LOGI(TAG, ">>> ota_init() completed");
                    }
                    else
                    {
                        ESP_LOGW(TAG, "oneM2M message with op=%d (OTA update only triggered for op=5)", op->valueint);
                    }
                }
                else
                {
                    ESP_LOGE("JSON", "No 'method' field or 'method' is not a string, and not a oneM2M message");
                }
            }
            
            cJSON_Delete(root);
        }
        // Handle attributes topic
        else if (strncmp(event->topic, "v1/devices/me/attributes", strlen("v1/devices/me/attributes")) == 0)
        {
            printf("Data received from attributes topic.\r\n");
        }
        // Handle attributes response topic
        else if (strncmp(event->topic, "v1/devices/me/attributes/response", event->topic_len) == 0)
        {
            printf("%s.\r\n", event->topic);
        }
        // Handle oneM2M OTA update topic or unknown topics
        else
        {
            printf("=== UNKNOWN TOPIC DEBUG ===\r\n");
            printf("TOPIC: %.*s\r\n", event->topic_len, event->topic);
            printf("DATA LENGTH: %d\r\n", event->data_len);
            printf("DATA: %.*s\r\n", event->data_len, event->data);
            printf("========================\r\n");
            
            // Try parsing JSON
            cJSON *root = cJSON_ParseWithLength(event->data, event->data_len);
            if (root == NULL)
            {
                ESP_LOGE(TAG, "Failed to parse JSON in unknown topic");
                const char *error_ptr = cJSON_GetErrorPtr();
                if (error_ptr != NULL)
                {
                    ESP_LOGE(TAG, "JSON Error before: %s", error_ptr);
                }
                return;
            }
            
            ESP_LOGI(TAG, "JSON parsed successfully");
            
            // Check if this is an OTA update message by looking for "op" field with value 5
            cJSON *op = cJSON_GetObjectItem(root, "op");
            if (op != NULL && cJSON_IsNumber(op))
            {
                ESP_LOGI(TAG, "op field found, value: %d", op->valueint);
                
                // ONLY trigger OTA update when op is exactly 5
                if (op->valueint == 5)
                {
                    ESP_LOGI(TAG, "=== OTA UPDATE MESSAGE DETECTED (op=5) ===");
                    
                    // Navigate: pc -> m2m:sgn -> nev -> rep -> mad:updFe -> url
                    cJSON *pc = cJSON_GetObjectItem(root, "pc");
                    if (pc == NULL)
                    {
                        ESP_LOGE(TAG, "pc field not found");
                        cJSON_Delete(root);
                        return;
                    }
                    ESP_LOGI(TAG, "✓ pc field found");
                    
                    cJSON *m2m_sgn = cJSON_GetObjectItem(pc, "m2m:sgn");
                    if (m2m_sgn == NULL)
                    {
                        ESP_LOGE(TAG, "m2m:sgn field not found");
                        cJSON_Delete(root);
                        return;
                    }
                    ESP_LOGI(TAG, "✓ m2m:sgn field found");
                    
                    cJSON *nev = cJSON_GetObjectItem(m2m_sgn, "nev");
                    if (nev == NULL)
                    {
                        ESP_LOGE(TAG, "nev field not found");
                        cJSON_Delete(root);
                        return;
                    }
                    ESP_LOGI(TAG, "✓ nev field found");
                    
                    cJSON *rep = cJSON_GetObjectItem(nev, "rep");
                    if (rep == NULL)
                    {
                        ESP_LOGE(TAG, "rep field not found");
                        cJSON_Delete(root);
                        return;
                    }
                    ESP_LOGI(TAG, "✓ rep field found");
                    
                    cJSON *mad_updFe = cJSON_GetObjectItem(rep, "mad:updFe");
                    if (mad_updFe == NULL)
                    {
                        ESP_LOGE(TAG, "mad:updFe field not found");
                        cJSON_Delete(root);
                        return;
                    }
                    ESP_LOGI(TAG, "✓ mad:updFe field found");
                    
                    cJSON *url = cJSON_GetObjectItem(mad_updFe, "url");
                    if (url == NULL)
                    {
                        ESP_LOGE(TAG, "URL field not found");
                        cJSON_Delete(root);
                        return;
                    }
                    
                    if (!cJSON_IsString(url) || url->valuestring == NULL)
                    {
                        ESP_LOGE(TAG, "URL field is not a valid string");
                        cJSON_Delete(root);
                        return;
                    }
                    
                    // Extract the firmware URL
                    char *Firmware_url = url->valuestring;
                    ESP_LOGI(TAG, "");
                    ESP_LOGI(TAG, "╔════════════════════════════════════════╗");
                    ESP_LOGI(TAG, "║     FIRMWARE URL EXTRACTED             ║");
                    ESP_LOGI(TAG, "╠════════════════════════════════════════╣");
                    ESP_LOGI(TAG, "║ URL: %s", Firmware_url);
                    ESP_LOGI(TAG, "╚════════════════════════════════════════╝");
                    ESP_LOGI(TAG, "");
                    
                    // Call OTA init function
                    ESP_LOGI(TAG, ">>> Initiating OTA Update...///////////////////////////////////////////////////////////////////////////////////////////");
                    //ota_init(Firmware_url);
                    //perform_ota_update();
                    ESP_LOGI(TAG, ">>> ota_init() completed");
                }
                else
                {
                    ESP_LOGW(TAG, "Message received with op=%d (OTA update only triggered for op=5)", op->valueint);
                }
            }
            else
            {
                ESP_LOGW(TAG, "No 'op' field found or 'op' is not a number - ignoring message");
            }
            
            cJSON_Delete(root);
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

// void mqtt_app_start(void)
// {
//     const esp_mqtt_client_config_t mqtt_cfg = {
//         .broker = {
//             .address.uri = "mqtts://thingsboard.cloud:8883",
//             .verification.certificate = (const char *)mqtt_eclipseprojects_io_pem_start
//         },
//         .credentials = {
//             .username = "AnYBjBFCMAyNkDEeBHpp" 
//         },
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
            .address.uri = "mqtts://3c333a7049c6462bafb84074d95530fe.s1.eu.hivemq.cloud:8883",
            .verification.certificate = (const char *)mqtt_eclipseprojects_io_pem_start
        },
        .credentials = {
            .username = "prasad",
            .authentication.password = "prasad#12$A"
        },
        .session = {
            .last_will.topic = "/oneM2M/req/irn/willMessage/json",
            .last_will.msg = "offline"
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
