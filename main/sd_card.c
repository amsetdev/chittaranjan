#include <string.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "sd_test_io.h"
#include "cJSON.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include "protocol_examples_common.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "esp_tls.h"
#include <sys/param.h>
#include <dirent.h>
#include <sys/dirent.h>
#include <sys/unistd.h>
#include "json.h"
#include "mqtt.h"
#include "sd_card.h"
#include <i2cdev.h>
#include <ds3231.h>
#include "rtc_ds3231.h"
#include <errno.h>
#ifdef CONFIG_HEAP_TRACING
#include "esp_heap_trace.h"
#endif

#if SOC_SDMMC_IO_POWER_EXTERNAL
#include "sd_pwr_ctrl_by_on_chip_ldo.h"
#endif

#define EXAMPLE_MAX_CHAR_SIZE 2565

static const char *TAG = "sd_card";

#define MOUNT_POINT "/sdcard"
#define SD_BASE_PATH "/sdcard"
#define MAX_FILES_TO_PROCESS 50

sdmmc_card_t *card = NULL;
const char mount_point[] = MOUNT_POINT;
sdmmc_host_t host = SDSPI_HOST_DEFAULT();
bool sd_card_mounted = false;
static SemaphoreHandle_t file_access_mutex = NULL;
static SemaphoreHandle_t sd_sync_semaphore = NULL;
#ifdef CONFIG_EXAMPLE_DEBUG_PIN_CONNECTIONS
const char *names[] = {"CLK ", "MOSI", "MISO", "CS  "};
const int pins[] = {CONFIG_EXAMPLE_PIN_CLK,
                    CONFIG_EXAMPLE_PIN_MOSI,
                    CONFIG_EXAMPLE_PIN_MISO,
                    CONFIG_EXAMPLE_PIN_CS};

const int pin_count = sizeof(pins) / sizeof(pins[0]);
#if CONFIG_EXAMPLE_ENABLE_ADC_FEATURE
const int adc_channels[] = {CONFIG_EXAMPLE_ADC_PIN_CLK,
                            CONFIG_EXAMPLE_ADC_PIN_MOSI,
                            CONFIG_EXAMPLE_ADC_PIN_MISO,
                            CONFIG_EXAMPLE_ADC_PIN_CS};
#endif

pin_configuration_t config = {
    .names = names,
    .pins = pins,
#if CONFIG_EXAMPLE_ENABLE_ADC_FEATURE
    .adc_channels = adc_channels,
#endif
};
#endif

// Pin assignments
#define PIN_NUM_MISO 19
#define PIN_NUM_MOSI 23
#define PIN_NUM_CLK 18
#define PIN_NUM_CS 5

static char buffer[8096];

bool read_next_line_from_sd(FILE *file, char *line_buffer, size_t buffer_size);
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

bool sd_load_file(const char *file_path, size_t *out_len)
{
    FILE *file = fopen(file_path, "r");
    if (!file) return false;

    // Read size
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);

    if (size <= 0 || size >= sizeof(buffer)) {
        fclose(file);
        return false;
    }

    size_t read = fread(buffer, 1, size, file);
    fclose(file);

    if (read != size) return false;

    buffer[size] = '\0';
    *out_len = size;

    // Delete file WHILE still holding SD lock
    if (remove(file_path) != 0) {
        ESP_LOGW(TAG, "Failed to delete %s", file_path);
    }

    return true;
}

void process_file(const char *file_path) {
    FILE *file = fopen(file_path, "r");
    if (!file) {
        printf("Failed to open file: %s\n", file_path);
        return;
    }

    // Determine file size
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    rewind(file);

    // Check if file fits in the static buffer
    if (file_size >= sizeof(buffer)) {
        ESP_LOGE(TAG, "File %s too large (%ld bytes) for buffer (%d bytes)", 
                 file_path, file_size, sizeof(buffer));
        fclose(file);
        return;
    }
    
    ESP_LOGI(TAG, "Available heap before processing: %" PRIu32, esp_get_free_heap_size());

    // Read file into the static buffer
    size_t bytes_read = fread(buffer, 1, file_size, file);
    if (bytes_read != file_size) {
        ESP_LOGE(TAG, "Failed to read full file %s: expected %ld, read %d", 
                 file_path, file_size, bytes_read);
        fclose(file);
        return;
    }
    buffer[file_size] = '\0'; // Null-terminate the string

    // Process the JSON data
    ESP_LOGI(TAG, "Processing file: %s, Size: %ld, Heap: %" PRIu32, 
             file_path, file_size, esp_get_free_heap_size());

    // Publish telemetry data (since all files are now just timestamp.json)
    int msg = esp_mqtt_client_publish(client, "v1/devices/me/telemetry", buffer, strlen(buffer), 0, 0);
    if (msg == -1) {
        ESP_LOGE(TAG, "Failed to publish telemetry data");
        fclose(file);
    } else {
        ESP_LOGI(TAG, "Telemetry data published successfully");
        //vTaskDelay(pdMS_TO_TICKS(5000));
        fclose(file);

        // Delete the file after processing
        if (remove(file_path) == 0) {
            printf("File deleted successfully: %s\n", file_path);

        } else {
            printf("Failed to delete file: %s\n", file_path);
        }
    }

    ESP_LOGI(TAG, "After processing, Free Heap: %" PRIu32, esp_get_free_heap_size());
    vTaskDelay(pdMS_TO_TICKS(5000));
}

void process_all_files(const char *directory_path) {
    DIR *dir = opendir(directory_path);
    if (!dir) {
        printf("Failed to open directory: %s\n", directory_path);
        return;
    }

    struct dirent *entry;
    while (mqtt_connected && (entry = readdir(dir)) != NULL) {
        // Skip `.` and `..`
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        // Dynamically allocate buffer for file path
        size_t required_size = strlen(directory_path) + strlen(entry->d_name) + 2;
        char *file_path = malloc(required_size);
        
        if (file_path) {
            // Construct the full path to the file
            snprintf(file_path, required_size, "%s/%s", directory_path, entry->d_name);

            // Process only .json files (e.g., 946685641000.json)
            if (strstr(entry->d_name, ".json")) {
                process_file(file_path);
            }

            free(file_path);
        } else {
            printf("Memory allocation failed for file path\n");
        } 

        vTaskDelay(pdMS_TO_TICKS(1000));
    }

    closedir(dir);
}



// Function to list and process files in a directory
void publish_sd_card_data(void *pvParameters) {
    const char* directory_path = (const char*)pvParameters;
    DIR *dir = opendir(directory_path);
    if (!dir) {
        printf("Failed to open directory: %s\n", directory_path);
        vTaskDelete(NULL);
        return;
    }

    struct dirent *entry;
    while (mqtt_connected && (entry = readdir(dir)) != NULL) {
        // Skip `.` and `..`
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        // Dynamically allocate buffer for file path
        size_t required_size = strlen(directory_path) + strlen(entry->d_name) + 2;
        char *file_path = malloc(required_size);
        
        if (file_path) {
            // Construct the full path to the file
            snprintf(file_path, required_size, "%s/%s", directory_path, entry->d_name);

            // Process only .json files (e.g., 946685641000.json)
            if (strstr(entry->d_name, ".json")) {
                process_file(file_path);
            }

            free(file_path);
        } else {
            printf("Memory allocation failed for file path\n");
        } 
        vTaskDelay(pdMS_TO_TICKS(1000));
    }

    closedir(dir);
    vTaskDelete(NULL);
}


void create_file(const char *file_path, const char *data) {
    char full_path[256];
    snprintf(full_path, sizeof(full_path), "%s/%s", MOUNT_POINT, file_path);

    FILE *file = fopen(full_path, "w");
    if (!file) {
        printf("Failed to create file: %s (errno: %d, %s)\n", 
               full_path, errno, strerror(errno));
        return;
    }
    fprintf(file, "%s", data);
    
    fclose(file);
    free((void*)data);
    printf("File created successfully: %s\n", full_path);
}

esp_err_t mount_sd_card(const char *mount_point, sdmmc_card_t *card)
{
    esp_err_t ret;
    int retry_count = 0;
    const int MAX_RETRIES = 3;

    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = 5,
        .allocation_unit_size = 16 * 1024};

#if CONFIG_EXAMPLE_SD_PWR_CTRL_LDO_INTERNAL_IO
    sd_pwr_ctrl_ldo_config_t ldo_config = {
        .ldo_chan_id = CONFIG_EXAMPLE_SD_PWR_CTRL_LDO_IO_ID,
    };
    sd_pwr_ctrl_handle_t pwr_ctrl_handle = NULL;

    ret = sd_pwr_ctrl_new_on_chip_ldo(&ldo_config, &pwr_ctrl_handle);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to create a new on-chip LDO power control driver");
        return ret;
    }
    host.pwr_ctrl_handle = pwr_ctrl_handle;
#endif

    spi_bus_config_t bus_cfg = {
        .mosi_io_num = PIN_NUM_MOSI,
        .miso_io_num = PIN_NUM_MISO,
        .sclk_io_num = PIN_NUM_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4000,
    };

    ret = spi_bus_initialize(host.slot, &bus_cfg, SDSPI_DEFAULT_DMA);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to initialize SPI bus.");
        return ret;
    }

    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs = PIN_NUM_CS;
    slot_config.host_id = host.slot;

    // Retry mounting up to 3 times
    for (retry_count = 0; retry_count < MAX_RETRIES; retry_count++)
    {
        ESP_LOGI(TAG, "Mounting filesystem (Attempt %d/%d)", retry_count + 1, MAX_RETRIES);
        ret = esp_vfs_fat_sdspi_mount(mount_point, &host, &slot_config, &mount_config, &card);

        if (ret == ESP_OK)
        {
            sd_card_mounted = true;
            ESP_LOGI(TAG, "Filesystem mounted successfully on %s", mount_point);
            return ESP_OK;
        }

        // Log error details for each attempt
        if (ret == ESP_FAIL)
        {
            ESP_LOGW(TAG, "Attempt %d: Failed to mount filesystem. SD card might not be inserted.", retry_count + 1);
        }
        else
        {
            ESP_LOGW(TAG, "Attempt %d: Failed to initialize the card (%s). Check SD card connections.", retry_count + 1, esp_err_to_name(ret));
        }

        // Wait before next retry (except after last attempt)
        if (retry_count < MAX_RETRIES - 1)
        {
            ESP_LOGI(TAG, "Retrying in 1 second...");
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    // All retries failed
    ESP_LOGE(TAG, "Mount not successful after %d attempts", MAX_RETRIES);
    ESP_LOGE(TAG, "HINT: Please verify if there is an SD card inserted into the SD slot. Then, try rebooting the board.");
    sd_card_mounted = false;
    
    return ret;
}

bool is_sd_card_mounted(void)
{
    return sd_card_mounted;
}

esp_err_t remount_sd_card(const char *mount_point, sdmmc_card_t *card)
{
    ESP_LOGW(TAG, "Attempting to remount SD card...");
    return mount_sd_card(mount_point, card);
}