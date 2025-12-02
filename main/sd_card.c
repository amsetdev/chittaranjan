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

sdmmc_card_t *card = NULL;
const char mount_point[] = MOUNT_POINT;
sdmmc_host_t host = SDSPI_HOST_DEFAULT();
bool sd_card_mounted = false;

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

static char buffer[4096]; // Reusable buffer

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